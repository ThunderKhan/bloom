#pragma once
#include "media.h"
#include <atomic>
#include <optional>
#include <vector>
#include <array>
#include <functional>

namespace bloom::groups {
struct Options {
    bool camera = false;
    unsigned mic = 0, mix = 0; // zero disables a source
    bool clicks = false;
    Tick budget() const {
        return (8000000 + camera * 3000000 + (mic + mix) * 768000LL) * 6 / 8;
    }
};
constexpr Tick reserve = 512LL << 20;
inline Tick first(Tick us, int rate) {
    return us / 1000000 * rate + (us % 1000000 * rate + 999999) / 1000000;
}

enum class Kind { Screen, Camera, Bubble, Split, Focus, Click };
struct Event {
    Tick us, order;
    Kind kind;
    double x = 0, y = 0;
    string json(Options opt) const {
        string type, payload;
        switch (kind) {
        case Kind::Screen: payload = "\"screen\""; break;
        case Kind::Camera: payload = "\"presenter\""; break;
        case Kind::Bubble: payload = "\"bubble\""; break;
        case Kind::Split: payload = "\"split\""; break;
        case Kind::Focus:
        case Kind::Click:
            require(kind != Kind::Click || opt.clicks);
            require(x >= 0 && x <= 1 && y >= 0 && y <= 1);
            type = kind == Kind::Click ? "click" : "focus";
            payload = std::format("[{},{}]", x, y);
            break;
        default: throw Fault::Encode;
        }
        if (type.empty()) {
            require(opt.camera || kind == Kind::Screen);
            type = "scene";
        }
        return std::format(R"({{"tUs":{},"order":{},"kind":"{}","payload":{}}})",
                           us, order, type, payload) + "\n";
    }
};

struct Lease {
    inline static std::atomic_flag active{};
    Lease() { require(!active.test_and_set(), Fault::Busy); }
    Lease(const Lease&) = delete;
    ~Lease() { active.clear(); }
};

// Caller owns COM/MF startup and serializes all operations on the writer thread.
// A failure poisons this instance. Release it and reconcile the surviving prefix.
class Take {
    Lease lease;
    fs::path root, dir;
    Options opt;
    std::function<void(const char*)> boundary;
    std::function<Tick()> quota;
    std::vector<winrt::handle> directories;
    std::optional<File> lock, journal, events;
    std::optional<Video> videos[2];
    std::optional<Wave> waves[2];
    Tick seq = 0, sealed = 0, eventBytes = 0;
    Event last{-1, -1, Kind::Screen};
    bool failed = false, done = false;

    void pin(const fs::path& p) {
        HANDLE h = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        require(h != INVALID_HANDLE_VALUE, Fault::InvalidProject);
        winrt::handle owned{h};
        BY_HANDLE_FILE_INFORMATION info{};
        require(GetFileInformationByHandle(h, &info) &&
                (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT), Fault::InvalidProject);
        directories.push_back(std::move(owned));
    }
    void space(Tick extra = 0) {
        ULARGE_INTEGER freeBytes{};
        require(GetDiskFreeSpaceExW(root.c_str(), &freeBytes, nullptr, nullptr) &&
                freeBytes.QuadPart >= static_cast<ULONGLONG>(reserve + extra) &&
                (!quota || quota() >= reserve + extra), Fault::DiskLow);
    }
    void point(const char* phase) {
        if (boundary) boundary(phase);
        space();
    }
    string metadata() const {
        GUID id{};
        check_hresult(CoCreateGuid(&id));
        wchar_t guid[40]{};
        require(StringFromGUID2(id, guid, 40) == 39);
        SYSTEMTIME t{};
        GetSystemTime(&t);
        auto json = std::format(
            R"({{"version":1,"projectId":"{}","createdUtc":"{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z","canvas":[1920,1080],"sources":{{"screen":true,"camera":{},"mic":{},"mix":{}}},"clickOptIn":{},"tracks":[)",
            winrt::to_string(guid).substr(1, 36), t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
            opt.camera, opt.mic != 0, opt.mix != 0, opt.clicks);
        json += R"({"id":1,"kind":"screen","codec":"H264","dimensions":[1920,1080]})";
        if (opt.camera) json += R"(,{"id":2,"kind":"camera","codec":"H264","dimensions":[1280,720]})";
        auto audio = [&](int idNum, const char* name, unsigned n) {
            if (n) json += std::format(
                R"(,{{"id":{},"kind":"{}","codec":"PCM16","rate":48000,"channels":{}}})",
                idNum, name, n);
        };
        audio(3, "mic", opt.mic);
        audio(4, "mix", opt.mix);
        return json + "]}";
    }
    template<class F> void step(F action) {
        require(!failed && !done, Fault::InvalidState);
        failed = true;
        action();
        failed = false;
    }
    static void publish(const fs::path& from, const fs::path& to) {
        require(MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH));
    }
    static constexpr const char* names[] = {"screen.mp4","camera.mp4","mic.wav","mix.wav","events.jsonl"};
    fs::path temp(int i) const { return dir / (string("pending-") + names[i]); }
public:
    Take(fs::path folder, Options options, std::function<void(const char*)> hook = {},
         std::function<Tick()> available = {})
        : root(folder.lexically_normal()), opt(options), boundary(std::move(hook)),
          quota(std::move(available)) {
        require(opt.mic <= 2 && opt.mix <= 2 && root.is_absolute() &&
                root.root_name().native().size() == 2 && root.extension() == L".bloom" &&
                GetDriveTypeW(root.root_path().c_str()) == DRIVE_FIXED, Fault::InvalidProject);
        for (const auto& part : root.relative_path()) {
            const auto& name = part.native();
            require(!name.empty() && name.back() != L'.' && name.back() != L' ' &&
                    name.find_first_of(L":*?\"<>|") == std::wstring::npos &&
                    name.find(L'\0') == std::wstring::npos, Fault::InvalidProject);
        }
        wchar_t system[32]{};
        require(GetVolumeInformationW(root.root_path().c_str(), nullptr, 0, nullptr, nullptr,
                nullptr, system, 32) && wcscmp(system, L"NTFS") == 0, Fault::InvalidProject);
        auto base = root.root_path();
        auto parents = root.parent_path().relative_path();
        for (const auto& part : parents) {
            base /= part;
            pin(base);
        }
        fs::create_directory(root);
        pin(root);
        lock.emplace(root / "project.lock", OPEN_ALWAYS);
        for (const auto& item : fs::directory_iterator(root))
            require(item.path().filename() == L"project.lock", Fault::InvalidProject);
        space(opt.budget());
        File project(root / "project.json");
        project.write(metadata());
        project.flush();
        require(fs::create_directory(root / "groups"));
        pin(root / "groups");
        journal.emplace(root / "commits.jsonl");
    }

    Tick sealedUs() const { return sealed; }
    void begin() { step([&] {
        require(!events, Fault::InvalidState);
        space(opt.budget());
        dir = root / "groups" / std::to_string(seq);
        require(fs::create_directory(dir));
        pin(dir);
        videos[0].emplace(temp(0), false);
        if (opt.camera) videos[1].emplace(temp(1), true);
        if (opt.mic) waves[0].emplace(temp(2), opt.mic);
        if (opt.mix) waves[1].emplace(temp(3), opt.mix);
        events.emplace(temp(4));
        eventBytes = 0;
    }); }

    void frame(bool camera, Tick index, std::span<const BYTE> pixels) { step([&] {
        auto& video = videos[camera];
        require(video && index == first(sealed, 30) + video->count);
        point(camera ? "camera" : "screen");
        video->write(pixels);
    }); }
    void audio(bool mix, Tick index, std::span<const int16_t> pcm) { step([&] {
        auto& wave = waves[mix];
        require(wave && index == first(sealed, 48000) + wave->count);
        point(mix ? "mix" : "mic");
        wave->write(pcm);
    }); }
    void event(Event e) { step([&] {
        require(events && e.us >= sealed && e.order >= 0 &&
                (e.us > last.us || (e.us == last.us && e.order > last.order)));
        if (last.us < 0) require(e.us == 0 && e.kind != Kind::Focus && e.kind != Kind::Click);
        auto line = e.json(opt);
        point("event");
        events->write(line);
        eventBytes += line.size();
        last = e;
    }); }

    enum class End { Cadence, Pause, Stop };
    void seal(Tick end, End why) { step([&] {
        require(events && end > sealed && end - sealed <= 5000000 &&
                (why != End::Cadence || end - sealed == 5000000));
        auto frames = first(end, 30) - first(sealed, 30);
        auto samples = first(end, 48000) - first(sealed, 48000);
        require(frames > 0, Fault::NoVideoTick);
        require(last.us >= 0 && last.us < end);
        string files;
        for (int i = 0; i < 5; ++i) {
            Tick size{};
            if (i < 2) {
                if (!videos[i]) continue;
                require(videos[i]->count == frames);
                point("video-finalize");
                size = videos[i]->finish(temp(i));
                videos[i].reset();
            } else if (i < 4) {
                auto& wave = waves[i - 2];
                if (!wave) continue;
                require(wave->count == samples);
                point("wav-finalize");
                size = wave->finish();
                wave.reset();
            } else {
                point("events-flush");
                size = events->flush();
                require(size == eventBytes);
                events.reset();
            }
            point("before-rename");
            publish(temp(i), dir / names[i]);
            point("after-rename");
            require(fs::file_size(dir / names[i]) == static_cast<uintmax_t>(size));
            if (i < 4) {
                if (!files.empty()) files += ",";
                files += std::format(R"({{"trackId":{},"bytes":{}}})", i + 1, size);
            }
        }
        auto line = std::format(R"({{"seq":{},"startUs":{},"endUs":{},"files":[{}],"eventBytes":{}}})",
                                seq, sealed, end, files, eventBytes) + "\n";
        point("before-append");
        journal->write(line);
        point("after-append");
        journal->flush();
        sealed = end;
        ++seq;
        directories.pop_back();
    }); }

    void complete() { step([&] {
        require(seq && !events, Fault::InvalidState);
        point("complete");
        auto tmp = root / "pending-complete.json";
        {
            File file(tmp);
            file.write(std::format(R"({{"seq":{},"durationUs":{}}})", seq - 1, sealed));
            point("marker-written");
            file.flush();
        }
        point("marker-publish");
        publish(tmp, root / "complete.json");
        done = true;
    }); }
};
}
