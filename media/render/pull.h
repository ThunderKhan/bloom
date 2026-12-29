#pragma once
#include "decode.h"
#include "frame.h"
#include "mix.h"
#include <optional>
#include <utility>

namespace bloom::render {
struct Frame {
    Time timeUs{}, firstSample{};
    Bytes rgba;
    std::vector<double> stereo;
    bool clipped{};
};
enum class Result { ready, end, stale, unavailable };

// UI requests and presentation use the same mutex. Never hold it while decoding.
class Scrubber {
    std::mutex lock;
    uint64_t generation{};
    std::optional<Frame> latest;
public:
    uint64_t request() {
        std::lock_guard guard(lock);
        latest.reset();
        return ++generation;
    }
    Result publish(uint64_t token, Frame frame) {
        std::lock_guard guard(lock);
        if (!token || token!=generation) return Result::stale;
        latest=std::move(frame);
        return Result::ready;
    }
    std::optional<Frame> take() {
        std::lock_guard guard(lock);
        return std::exchange(latest,std::nullopt);
    }
};

class Renderer {
    Revision rev;
    Compositor gpu;
    Video screen, camera;
    bool failed=false;
    size_t group(Time sample, int hz) const {
        auto it=std::upper_bound(rev.groups.begin(),rev.groups.end(),sample,
            [hz](Time n, Group g) { return n<tick(g.end,hz); });
        require(it!=rev.groups.end());
        return it-rev.groups.begin();
    }
    fs::path folder(size_t i) const { return rev.root/"groups"/std::to_string(i); }

    void audio(Frame& f, Time start, Time end) const {
        const Time first=tick(start,48000), limit=tick(end,48000);
        f.firstSample=first-tick(rev.start,48000);
        auto mc=rev.mic.muted ? 0 : rev.mic.channels;
        auto pc=rev.playback.muted ? 0 : rev.playback.channels;
        if ((!mc && !pc) || first==limit) return;
        std::vector<double> m,p;
        for (Time n=first;n<limit;) {
            size_t i=group(n,48000);
            auto span=rev.groups[i];
            Time until=std::min(limit,tick(span.end,48000));
            Time offset=n-tick(span.start,48000);
            append(folder(i)/"mic.wav",rev.mic,offset,until-n,m);
            append(folder(i)/"mix.wav",rev.playback,offset,until-n,p);
            n=until;
        }
        f.stereo.resize((limit-first)*2);
        double unused{};
        auto status=render_mix(rev.start,rev.end,first,limit-first,mc,rev.mic.gain,
            pc,rev.playback.gain,mc ? m.data() : &unused,m.size(),
            pc ? p.data() : &unused,p.size(),f.stereo.data(),f.stereo.size());
        require(status==1 || status==2);
        f.clipped=status==2;
    }
public:
    explicit Renderer(Revision input, bool software=false) : rev(std::move(input)),gpu(software) {
        Time cursor=0;
        for (auto g:rev.groups) {
            require(g.start==cursor && g.end>cursor && g.end-cursor<=5000000);
            cursor=g.end;
        }
        require(rev.start>=0 && rev.end>rev.start && rev.end<=cursor && !rev.scenes.empty());
        for (auto a:{rev.mic,rev.playback})
            require(a.channels>=0 && a.channels<=2 && a.gain>=0 && a.gain<=2);
    }

    // Serial worker, pinned revision. Recreate after a fault. Never expose a partial frame.
    Result pull(Time index, Frame& output) noexcept {
        output={};
        if (failed || index<0) return Result::unavailable;
        Time duration=rev.end-rev.start;
        if (index>=tick(duration,30)) return Result::end;
        try {
            Frame f;
            f.timeUs=index/30*1000000+(index%30)*1000000/30;
            auto at=rev.start+f.timeUs;
            // Largest global n with floor(n * 1e6 / 30) <= at.
            auto n=tick(at+1,30)-1;
            size_t i=group(n,30);
            auto local=n-tick(rev.groups[i].start,30);
            Time dummyTime{};
            double plan[32]{},dummy{};
            require(render_plan(rev.start,rev.end,f.timeUs,rev.camera,rev.reduced,
                rev.scenes.data(),rev.scenes.size(),rev.boxes.empty()?&dummy:rev.boxes.data(),rev.boxes.size(),
                rev.marks.empty()?&dummyTime:rev.marks.data(),rev.marks.size(),
                rev.points.empty()?&dummy:rev.points.data(),rev.points.size(),plan,32)==1);
            const auto& s=screen.read(folder(i)/"screen.mp4",local,1920,1080);
            const Bytes empty;
            const auto& c=rev.camera && (plan[6]>0 || plan[18]>0)
                ? camera.read(folder(i)/"camera.mp4",local,1280,720) : empty;
            f.rgba=gpu.compose(plan,s,c);
            Time step= index%3==2 ? 33334 : 33333;
            audio(f,at,at+std::min(step,rev.end-at));
            output=std::move(f);
            return Result::ready;
        } catch (const winrt::hresult_error& error) {
            fprintf(stderr,"Renderer HRESULT %08x at output %lld\n",unsigned(error.code().value),index);
        } catch (const std::exception& error) {
            fprintf(stderr,"Renderer failure %s at output %lld\n",error.what(),index);
        } catch (...) {}
        {
            failed=true;
            return Result::unavailable;
        }
    }
};
}
