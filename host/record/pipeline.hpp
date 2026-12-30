#pragma once
#include "inputs.hpp"

namespace bloom::record {
// One interval between start/resume and pause/stop. Group boundaries never reset
// global frame or sample numbering. A pending event at the exclusive end is dropped.
class Pipeline {
    Writer& writer;
    Interval& source;
    Time cursor, groupStart;
    std::deque<groups::Event> events;
    Time order{};
    Picture black[2];
    bool camera;
public:
    Pipeline(Writer& w,Interval& src):writer(w),source(src),cursor(src.offset),
        groupStart(cursor),camera(src.in.selection.camera!=0) {
        for(int i=0;i<=int(camera);++i) {
            int n=i?1280*720:1920*1080;
            auto b=std::make_shared<Bytes>(n*3/2,BYTE(128));
            memset(b->data(),16,n);
            black[i]=b;
        }
        if (!cursor) event({0,0,layout(int(src.in.selection.scene))});
    }
    void event(groups::Event e) {
        need(events.size()<4096 && e.us>=cursor,Fault::Overload);
        e.order=order++;
        events.push_back(e);
    }
    void pump(Time until,std::optional<End> final={}) {
        writer.check();
        while(cursor<until) {
            auto index=tick(cursor,30);
            Time edge=groupStart+5000000;
            Time end=std::min(edge,pts(index+1));
            if (!final && end>until) break;
            end=std::min(end,until);
            const auto count=tick(end,48000);
            if (!final && ((source.in.selection.mic && source.pcm[0].first+Time(source.pcm[0].queue.size())<count) ||
                           (source.in.selection.mix && source.pcm[1].first+Time(source.pcm[1].queue.size())<count))) {
                need(until-cursor<250000,Fault::DeviceLost);
                break;
            }
            Packet p;
            p.video=index;
            p.sample=tick(cursor,48000);
            p.end=end;
            while(!events.empty() && events.front().us<end) {
                p.events.push_back(events.front()); events.pop_front();
            }
            for (int i=0;i<2;++i) {
                if ((!i || camera) && index<tick(end,30)) {
                    auto wall=source.origin+(pts(index)-source.offset);
                    auto image=source.video[i].at(wall,source.origin);
                    p.pixels[i]=image?image:black[i];
                }
                if (i?source.in.selection.mix:source.in.selection.mic)
                    p.pcm[i]=source.pcm[i].take(count);
            }
            if (end==edge || (final && end==until)) {
                need(tick(groupStart,30)<tick(end,30),Fault::Encode);
                p.seal=end==edge?End::Cadence:*final;
                groupStart=end;
            }
            writer.post(std::move(p));
            cursor=end;
        }
        // Pause exactly on a frame boundary can require a seal without a new tick.
        if (final && cursor==until && groupStart<until) {
            Packet p;
            p.end=until; p.seal=final;
            writer.post(std::move(p));
            groupStart=until;
        }
    }
};
}
