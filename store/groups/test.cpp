#include "groups.h"
#include <iostream>
#include <fstream>
#include <cassert>
using namespace bloom::groups;

template<class F> void reject(F fn, Fault why) {
    try { fn(); }
    catch (Fault f) { if (f == why) return; throw; }
    throw std::runtime_error("negative control accepted");
}

void group(Take& take, Tick end, Take::End why) {
    auto start = take.sealedUs();
    std::cout << "Group " << start << " to " << end << std::endl;
    take.begin();
    if (!start) take.event({0,0,Kind::Bubble});
    if (start == 5000000) {
        take.event({start,0,Kind::Split});
        take.event({start,1,Kind::Focus,0.25,0.5});
        take.event({start+1,0,Kind::Camera});
    }
    std::vector<BYTE> screen(1920*1080*3/2,128), camera(1280*720*3/2,128);
    for (Tick n = first(start,30); n < first(end,30); ++n) {
        std::memset(screen.data(), n%2 ? 180 : 40, 1920*1080);
        std::memset(camera.data(), n%2 ? 40 : 180, 1280*720);
        take.frame(false,n,screen);
        take.frame(true,n,camera);
    }
    auto n = first(start,48000);
    std::vector<int16_t> mic, mix;
    for (auto i = n; i < first(end,48000); ++i) {
        auto pulse = static_cast<int16_t>(i % 1000);
        mic.push_back(pulse);
        mix.push_back(-pulse);
        mix.push_back(pulse);
    }
    take.audio(false,n,mic);
    take.audio(true,n,mix);
    take.seal(end,why);
    assert(take.sealedUs() == end);
}

void run() {
    auto root = fs::current_path() / "cases";
    assert(fs::create_directory(root));
    auto out = root / "full.bloom";
    Options all{true,1,2};
    {
        auto path = root / "quota.bloom";
        // 13,304,000 bits/s for the four tracks plus 20 percent for five seconds.
        constexpr Tick minimum = reserve + 9978000;
        Tick available = minimum - 1;
        auto quota = [&] { return available; };
        reject([&]{ Take low(path,all,{},quota); }, Fault::DiskLow);
        assert(!fs::exists(path / "project.json"));
        available = minimum;
        Take enough(path,all,{},quota);
        group(enough,33000,Take::End::Pause);
        --available;
        reject([&]{ enough.begin(); }, Fault::DiskLow);
        assert(enough.sealedUs() == 33000 && !fs::exists(path / "groups/1"));
    }
    {
        auto path = root / "crossed.bloom";
        Tick available = reserve + 20000000;
        Take t(path,{}, {}, [&]{ return available; });
        t.begin();
        available = reserve - 1;
        reject([&]{t.event({0,0,Kind::Screen});},Fault::DiskLow);
        assert(!t.sealedUs());
    }
    {
        fs::create_directory(out);
        std::ofstream(out / "project.lock");
        Take take(out,all);
        reject([&]{ Take second(out,all); }, Fault::Busy);
        reject([&]{ Take other(root / "other.bloom",all); }, Fault::Busy);
        group(take,5000000,Take::End::Cadence);
        group(take,5100001,Take::End::Pause);
        group(take,5200000,Take::End::Stop);
        take.complete();
        reject([&]{take.begin();},Fault::InvalidState);
    }
    reject([&]{ Take overwrite(out,all); }, Fault::InvalidProject);
    {
        auto path = root / "locked.bloom";
        fs::create_directory(path);
        File held(path / "project.lock");
        reject([&]{ Take busy(path,all); }, Fault::Busy);
    }
    {
        Take t(root / "off.bloom",{});
        t.begin();
        t.event({0,0,Kind::Screen});
        reject([&]{ t.event({1,0,Kind::Click,.1,.1}); },Fault::Encode);
    }
    {
        Take t(root / "order.bloom",{});
        t.begin();
        t.event({0,2,Kind::Screen});
        reject([&]{t.event({0,1,Kind::Focus});},Fault::Encode);
    }
    {
        Take t(root / "missing.bloom",all);
        t.begin();
        t.event({0,0,Kind::Screen});
        reject([&]{t.seal(5000000,Take::End::Cadence);},Fault::Encode);
    }
    {
        Take t(root / "tiny.bloom",all);
        group(t,1000,Take::End::Pause);
        t.begin();
        reject([&]{t.seal(2000,Take::End::Stop);},Fault::NoVideoTick);
        assert(t.sealedUs()==1000);
    }
    std::vector<string> phases;
    {
        Take t(root / "reference.bloom",all,[&](const char* phase){ phases.push_back(phase); });
        group(t,33000,Take::End::Stop);
        t.complete();
    }
    for (size_t n = 0; n < phases.size(); ++n) {
        std::cout << "Inject " << n << " " << phases[n] << std::endl;
        auto path = root / ("fail" + std::to_string(n) + ".bloom");
        bool committed = phases[n] == "complete" || phases[n] == "marker-written" ||
                         phases[n] == "marker-publish";
        size_t at = 0;
        {
            Take t(path,all,[&](const char* phase){
                assert(phases.at(at) == phase);
                if (at++ == n) throw Fault::DiskLow;
            });
            reject([&]{group(t,33000,Take::End::Stop); t.complete();},Fault::DiskLow);
            assert(t.sealedUs() == (committed ? 33000 : 0));
            reject([&]{t.begin();},Fault::InvalidState);
        }
        bool appended = phases[n]=="after-append" || committed;
        assert((fs::file_size(path / "commits.jsonl") != 0) == appended);
        assert(!fs::exists(path / "complete.json"));
    }
    std::cout << phases.size() << " injected boundaries passed\n";
}

int main() {
    try {
        winrt::init_apartment();
        check_hresult(MFStartup(MF_VERSION));
        try { run(); } catch (...) { MFShutdown(); throw; }
        check_hresult(MFShutdown());
        return 0;
    } catch (Fault f) { std::cerr << "storage fault " << int(f) << '\n'; }
    catch (const winrt::hresult_error& e) { std::cerr << std::hex << e.code().value << '\n'; }
    catch (const std::exception&) { std::cerr << "test failed\n"; }
    return 1;
}
