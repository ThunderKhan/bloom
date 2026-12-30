#pragma once
#include "media.h"
#include <format>
#include <set>
#include <functional>

namespace bloom::recover {
struct Project {
    string id;
    bool camera{}, clicks{};
    std::map<Tick, int> tracks; // video width or audio channels
    Tick sealedUs{};
};
inline void dimensions(const Value& v, int width) {
    auto& a = v.list();
    need(a.size() == 2 && a[0].integer() == width &&
         a[1].integer() == (width == 1920 ? 1080 : 720));
}
inline Project metadata(const string& data) {
    auto v = Parser(data).read();
    v.object(7);
    need(v["version"].integer() == 1);
    Project p;
    p.id = v["projectId"].str();
    GUID guid{};
    need(p.id.size() == 36 && SUCCEEDED(CLSIDFromString(
        winrt::to_hstring("{" + p.id + "}").c_str(), &guid)));
    auto utc = v["createdUtc"].str();
    need(utc.size() == 20);
    for (size_t i = 0; i < utc.size(); ++i) {
        char c = "####-##-##T##:##:##Z"[i];
        need(c == '#' ? utc[i] >= '0' && utc[i] <= '9' : c == utc[i]);
    }
    dimensions(v["canvas"],1920);
    p.clicks = v["clickOptIn"].flag();
    auto& sources = v["sources"];
    sources.object(4);
    need(sources["screen"].flag());
    p.camera = sources["camera"].flag();
    const string names[]{"","screen","camera","mic","mix"};
    for (auto& t : v["tracks"].list()) {
        Tick id = t["id"].integer();
        need(id >= 1 && id <= 4 && t["kind"].str() == names[id]);
        t.object(id <= 2 ? 4 : 5);
        int shape = id == 1 ? 1920 : 1280;
        if (id <= 2) {
            need(t["codec"].str() == "H264");
            dimensions(t["dimensions"],shape);
        } else {
            shape = t["channels"].number<int>();
            need(t["codec"].str() == "PCM16" && t["rate"].integer() == 48000 &&
                 (shape == 1 || shape == 2));
        }
        need(p.tracks.emplace(id,shape).second);
    }
    for (int i = 1; i <= 4; ++i) need(sources[names[i]].flag() == p.tracks.contains(i));
    return p;
}

struct Group {
    File directory;
    vector<File> files;
    string row;
};

// The editor validates the entire revision against the sealed project.
// Missing or unusable revisions leave event replay to its usual draft loader.
using EditCheck = std::function<bool(const Project&, const string&)>;
class Session {
    Path root;
    vector<File> pins;
    Project p;
    string meta, edit;
    bool backup{};
    Reason stop = Reason::Marker;
    vector<Group> groups;

    void events(const File& f, Tick end) {
        Tick last = -1, order = -1;
        f.rows([&](const string& line) {
            auto e = Parser(line).read();
            e.object(4);
            Tick time = e["tUs"].integer(), n = e["order"].integer();
            auto kind = e["kind"].str();
            auto& payload = e["payload"];
            need(time >= p.sealedUs && time < end && n >= 0 &&
                 (time > last || (time == last && n > order)));
            if (!p.sealedUs && last == -1) need(time == 0 && kind == "scene");
            if (kind == "scene") {
                auto s = payload.str();
                need(s == "screen" || (p.camera &&
                    (s == "bubble" || s == "presenter" || s == "split")));
            } else {
                need(kind == "focus" || (kind == "click" && p.clicks));
                need(payload.list().size() == 2);
                for (auto& point : payload.items) {
                    double x = point.number<double>();
                    need(x >= 0 && x <= 1);
                }
            }
            last = time;
            order = n;
        });
        need(p.sealedUs || last >= 0);
    }
    void group(const string& line) {
        auto row = Parser(line).read();
        row.object(5);
        Tick end = row["endUs"].integer();
        need(row["seq"].integer() == Tick(groups.size()) && row["startUs"].integer() == p.sealedUs &&
            end > p.sealedUs && end-p.sealedUs <= 5000000, Reason::Sequence);
        Group g{File(root/"groups"/std::to_string(groups.size()),File::Directory),{},line};
        auto remaining = p.tracks;
        const char* names[]{"","screen.mp4","camera.mp4","mic.wav","mix.wav"};
        for (auto& item : row["files"].list()) {
            item.object(2);
            Tick id = item["trackId"].integer();
            need(remaining.erase(id) == 1);
            auto& file = g.files.emplace_back(g.directory.path/names[id]);
            need(file.size() == item["bytes"].integer(), Reason::Size);
            int shape = p.tracks.at(id);
            if (id <= 2) video(file,shape,id == 1 ? 1080 : 720,first(end,30)-first(p.sealedUs,30));
            else wave(file,shape,DWORD(first(end,48000)-first(p.sealedUs,48000)));
        }
        need(remaining.empty());
        auto& log = g.files.emplace_back(g.directory.path/"events.jsonl");
        need(log.size() == row["eventBytes"].integer(), Reason::Size);
        try { events(log,end); }
        catch (Reason r) { if (r == Reason::Invalid) throw Reason::Event; throw; }
        groups.push_back(std::move(g));
        p.sealedUs = end;
    }
    void scan() {
        pins.emplace_back(root/"groups",File::Directory);
        File(root/"commits.jsonl").rows([&](const string& line) { group(line); });
        auto marker = Parser(File(root/"complete.json").document()).read();
        marker.object(2);
        if (!groups.empty() && marker["seq"].integer() == Tick(groups.size())-1 &&
            marker["durationUs"].integer() == p.sealedUs) stop = Reason::Complete;
    }
    string revision(const Path& name, const EditCheck& valid) const {
        try {
            auto bytes = File(root/name).document();
            auto v = Parser(bytes).read();
            if (v["version"].integer() == 1 && v["projectId"].str() == p.id &&
                valid(p,bytes)) return bytes;
        } catch (Reason r) {
            if (r != Reason::Missing && r != Reason::Invalid) throw;
        }
        return {};
    }
public:
    // Caller owns COM/MF startup and keeps this noncopyable lease throughout review.
    Session(Path selected, const EditCheck& valid) : root(selected), pins(pin(root)) {
        meta = File(root/"project.json").document();
        p = metadata(meta);
        try { scan(); }
        catch (Reason r) {
            if (r == Reason::Limit || r == Reason::Unsafe || r == Reason::Version ||
                r == Reason::IO || r == Reason::Busy) throw;
            stop = r;
        }
        edit = revision("edit.json", valid);
        if (edit.empty()) {
            edit = revision("edit.json.bak", valid);
            backup = !edit.empty();
        }
    }
    Tick durationUs() const { return p.sealedUs; }
    Reason reason() const { return stop; }
    const Project& project() const { return p; }
    bool offersBackup() const { return backup; }
    const string& revisionBytes() const { return edit; }
    Path confirm(bool acceptBackup = false) const {
        need(!groups.empty() && stop != Reason::Complete, Reason::NoPrefix);
        GUID guid{};
        need(SUCCEEDED(CoCreateGuid(&guid)),Reason::IO);
        wchar_t name[40]{};
        need(StringFromGUID2(guid,name,40) == 39);
        auto id = winrt::to_string(name).substr(1,36);
        auto dest = root.parent_path()/("Recovered-"+id+".bloom");
        vector<File> dirs;
        auto create = [&](Path dir) {
            need(CreateDirectoryW(dir.c_str(),nullptr),Reason::IO);
            dirs.emplace_back(dir,File::Directory);
        };
        create(dest);
        File lock(dest/"project.lock",File::Create);
        create(dest/"groups");
        auto rewrite = [&](string data) { return data.replace(data.find(p.id),36,id); };
        save(dest/"project.json",rewrite(meta));
        File journal(dest/"commits.jsonl",File::Create);
        for (auto& g : groups) {
            auto to = dest/"groups"/g.directory.path.filename();
            create(to);
            for (auto& file : g.files) file.copy(to/file.path.filename());
            journal.append(g.row+"\n");
            journal.flush();
        }
        if (!edit.empty() && (!backup || acceptBackup)) save(dest/"edit.json",rewrite(edit));
        save(dest/"complete.json",std::format(R"({{"seq":{},"durationUs":{}}})",groups.size()-1,p.sealedUs));
        return dest;
    }
};
}
