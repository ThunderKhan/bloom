#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../store/groups/groups.h"
#include "../../ui/live/live.hpp"
#include "record_clock.h"
#include "record_session.h"
#include "record_focus.h"
#include <condition_variable>
#include <deque>
#include <thread>
#include <mutex>
#include <memory>
#include <algorithm>
#include <stdexcept>

namespace bloom::record {
using Time = int64_t;
using Bytes = std::vector<BYTE>;
using Picture = std::shared_ptr<const Bytes>;
using Fault = live::Fault;
using End = groups::Take::End;
using Kind = groups::Kind;
inline void need(bool ok, Fault f=Fault::Encode) { if (!ok) throw f; }
inline Time checked(Time n) { need(n>=0); return n; }
inline Time now() {
    LARGE_INTEGER q{}, f{};
    need(QueryPerformanceCounter(&q) && QueryPerformanceFrequency(&f));
    return checked(record_time(0,q.QuadPart,f.QuadPart,0));
}
inline Time tick(Time us,int rate) { return checked(record_time(2,us,rate,0)); }
inline Time pts(Time n) { return checked(record_time(1,n,30,0)); }
inline Time active(Time origin,Time wall,Time offset) {
    return wall==origin ? offset : checked(record_time(3,origin,wall,offset));
}
enum Op : int { Configure=1,Start,Begin,Started,Tick,Scene,Mark,Pause,Paused,Resume,
                Stop,Sealed,Lost,Cancel,Dropped,Lock };
// Only this adapter interprets the slots shared with session-bridge.blood.
class Session {
    static constexpr int slots=16;
    Time v[slots]{};
public:
    struct Sources {
        uint64_t display, camera{}, mic{}, mix{};
        bool clicks{};
    };
    Session()=default;
    explicit Session(Sources sources,live::Scene scene=live::Scene::Screen) {
        v[7]=sources.display; v[8]=sources.camera; v[9]=sources.mic;
        v[10]=sources.mix; v[11]=sources.clicks;
        apply(Configure,int(scene));
    }
    bool hasDisplay() const { return v[7]!=0; }
    bool finalizing() const { return v[2]==4; }
    Time elapsedUs() const { return v[5]; }
    Time revision() const { return v[15]; }
    bool acceptsPoint(bool manual) const {
        return v[2]==2 && !v[3] && v[4]!=2 && (manual || v[11]);
    }
    bool send(Op op,Time arg=0) { return record_command(v,slots,op,arg)==1; }
    void apply(Op op,Time arg=0) { need(send(op,arg),Fault::InvalidState); }
    live::Snapshot snapshot() const {
        using S=live::State;
        // One stable UI routing token per take. Worker generations rotate on resume.
        return {uint64_t(v[0]),2,v[2]==2?S::Recording:v[2]==3?S::Paused:
            v[2]==4?S::Finalizing:v[2]==5?S::Review:S::Idle,live::Scene(v[4]),
            v[12] && v[7],v[12] && v[8],v[12] && v[9],v[12] && v[10],v[5],v[6],
            live::Command::None,Fault(v[13])};
    }
    std::optional<groups::Event> point(bool manual,int x,int y,int width,int height) {
        double pos[2]{};
        if (!acceptsPoint(manual) || !record_point(manual,v[11],v[4]!=2,x,y,width,height,v[5],pos,2))
            return {};
        if (manual && !send(Mark)) return {};
        return groups::Event{v[5],0,manual?Kind::Focus:Kind::Click,pos[0],pos[1]};
    }
};

inline Kind layout(int n) {
    constexpr Kind choices[]{Kind::Screen,Kind::Bubble,Kind::Camera,Kind::Split};
    need(n>=0 && n<4);
    return choices[n];
}

// Top-down BGRA to letterboxed, limited-range Rec.709 NV12. Even chroma origin.
inline Picture convert(const BYTE* src, int pitch, int w, int h, bool camera) {
    int W=camera?1280:1920,H=camera?720:1080;
    need(src && w>0 && h>0 && w<=W && h<=H && pitch>=4*w,Fault::Unsupported);
    int dw=std::min(W,H*w/h)&~1,dh=std::min(H,W*h/w)&~1;
    need(dw && dh,Fault::Unsupported);
    int x0=((W-dw)/2)&~1,y0=((H-dh)/2)&~1;
    auto bytes=std::make_shared<Bytes>(W*H*3/2,BYTE(128));
    auto dst=bytes->data();
    memset(dst,16,W*H);
    for (int y=0;y<dh;y+=2) for (int x=0;x<dw;x+=2) {
        int r=0,g=0,b=0;
        for (int j=0;j<2;++j) for (int i=0;i<2;++i) {
            auto p=src+((y+j)*h/dh)*pitch+((x+i)*w/dw)*4;
            dst[(y+y0+j)*W+x+x0+i]=BYTE(16+((47*p[2]+157*p[1]+16*p[0]+128)>>8));
            b+=p[0]; g+=p[1]; r+=p[2];
        }
        auto uv=dst+W*H+((y0+y)/2)*W+x0+x;
        uv[0]=BYTE(128+((-26*r-86*g+112*b+512)>>10));
        uv[1]=BYTE(128+((112*r-102*g-10*b+512)>>10));
    }
    return bytes;
}

struct Video {
    std::mutex guard;
    std::deque<std::pair<Time,Picture>> frames;
    Picture previous;
    Time oldest=0, last=-1, start=0, offset=0, nextWall=-1;
    void arm(Time origin,Time activeStart) {
        std::lock_guard lock(guard);
        frames.clear();
        start=origin; offset=activeStart;
        oldest=origin;
        previous.reset();
        dropped=0;
        nextWall=start+(pts(tick(offset,30))-offset);
    }
    int dropped=0;
    void push(Time time,Picture pic) {
        std::lock_guard lock(guard);
        need(time>last && pic,Fault::DeviceLost);
        last=time;
        if(time<start) return;
        // Keep the newest eligible input per global 30 Hz output tick.
        // A 144 Hz source must not evict pending output while audio catches up.
        auto bucket=[&](Time t){return tick((t-start)+offset,30);};
        if (!frames.empty() && bucket(frames.back().first)==bucket(time)) {
            frames.back()={time,std::move(pic)};
            return;
        }
        if (frames.size()==3) {
            // A full queue proves the front bucket is closed. If it is already
            // due, promote it to the repeat slot without allocating a fourth
            // queued picture. Never expose a future picture to the consumer.
            if (frames.front().first<=nextWall)
                previous=std::move(frames.front().second);
            else ++dropped;
            frames.pop_front();
        }
        frames.emplace_back(time,std::move(pic));
    }
    Picture at(Time time,Time origin) {
        std::lock_guard lock(guard);
        if (nextWall>=0) {
            need(time==nextWall);
            nextWall=start+(pts(tick(time-start+offset,30)+1)-offset);
        }
        while (!frames.empty() && frames.front().first<=time) {
            if (frames.front().first>=origin) previous=frames.front().second;
            frames.pop_front();
        }
        // Account only for missed output opportunities, not surplus high-refresh inputs.
        if (!oldest) oldest=time;
        if (time-oldest>=5000000) {
            need(dropped<=7,Fault::Overload);
            dropped=0; oldest=time;
        }
        if (!previous && time-origin>1000000) throw (dropped ? Fault::Overload : Fault::DeviceLost);
        return previous;
    }
};

struct Pcm {
    Time first{};
    std::deque<std::array<int16_t,2>> queue;
    bool add(Time index,const int16_t* p,unsigned channels) {
        if (index!=first+Time(queue.size()) || queue.size()>=12000 || channels<1 || channels>2) return false;
        queue.push_back({p[0],p[channels-1]});
        return true;
    }
    std::vector<int16_t> take(Time until) {
        need(until>=first && until-first<=Time(queue.size()),Fault::DeviceLost);
        std::vector<int16_t> out;
        out.reserve(size_t(until-first)*2);
        while (first<until) {
            auto p=queue.front(); queue.pop_front(); ++first;
            out.push_back(p[0]); out.push_back(p[1]);
        }
        return out;
    }
};

struct Packet {
    Time video{}, sample{}, end{};
    Picture pixels[2];
    std::vector<int16_t> pcm[2];
    std::vector<groups::Event> events;
    std::optional<End> seal;
};

// The writer owns every MF sink. Admission is bounded to one five-second segment.
class Writer {
    std::mutex guard;
    std::condition_variable wake;
    std::deque<Packet> queue;
    std::atomic<Time> sealed{};
    bool finishing=false, complete=false;
    std::atomic<Fault> fault{Fault::None};
    std::thread thread;
    void work(const std::filesystem::path& root,groups::Options opts) noexcept {
        try {
            winrt::init_apartment();
            groups::Take writer(root,opts);
            bool open=false;
            for (;;) {
                std::unique_lock lock(guard);
                wake.wait(lock,[&]{ return finishing || !queue.empty(); });
                if (queue.empty()) break;
                Packet p=std::move(queue.front());
                queue.pop_front();
                lock.unlock();
                if (!open) { writer.begin(); open=true; }
                for (auto e:p.events) writer.event(e);
                for (int i=0;i<2;++i) {
                    if (p.pixels[i]) writer.frame(i!=0,p.video,*p.pixels[i]);
                    if (!p.pcm[i].empty()) writer.audio(i!=0,p.sample,p.pcm[i]);
                }
                if (p.seal) {
                    writer.seal(p.end,*p.seal);
                    open=false;
                    sealed=writer.sealedUs();
                }
            }
            if (complete && sealed && !open) writer.complete();
        } catch (groups::Fault f) {
            fault=f==groups::Fault::DiskLow ? Fault::DiskLow :
                  f==groups::Fault::Busy ? Fault::Busy : Fault::Encode;
        } catch (...) { fault=Fault::Encode; }
        wake.notify_all();
    }
public:
    Writer(std::filesystem::path root,groups::Options opts)
        :thread([this,root,opts]{ work(root,opts); }) {}
    ~Writer() { finish(false); }
    void check() const { if (auto f=fault.load();f!=Fault::None) throw f; }
    void post(Packet p) {
        std::lock_guard lock(guard);
        check();
        need(!finishing && queue.size()<150,Fault::Overload);
        queue.push_back(std::move(p));
        wake.notify_one();
    }
    Time committed() const { return sealed.load(); }
    void finish(bool clean) {
        if (!thread.joinable()) return;
        { std::lock_guard lock(guard); finishing=true; complete=clean; }
        wake.notify_one();
        thread.join();
    }
};
}
