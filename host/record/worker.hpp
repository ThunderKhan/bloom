#pragma once
#include "pipeline.hpp"

namespace bloom::record {
constexpr UINT updated=WM_APP+32;

struct Job {
    HWND owner;
    Input in;
    Session session;
    std::atomic<bool> abort{}, locked{}, done{};
    std::mutex gate;
    std::deque<live::Request> commands;
    bool stopAccepted{}; // Protected by gate for the lifetime of this take.
    std::deque<live::Snapshot> replies;
    std::thread worker;
    std::atomic<Time> elapsed{};
    Fault error{};
    Time saved{};
    Job(HWND hwnd,Input input):owner(hwnd),in(std::move(input)) {
        auto& s=in.selection;
        session.v[7]=s.display; session.v[8]=s.camera; session.v[9]=s.mic;
        session.v[10]=s.mix; session.v[11]=s.clicks;
        session.apply(Configure,int(s.scene));
        session.apply(Start);
    }
    ~Job(){ abort=true; if(worker.joinable()) worker.join(); }
    void notify() {
        {
            std::lock_guard lock(gate);
            replies.push_back(session.snapshot());
        }
        PostMessageW(owner,updated,0,0);
    }
    void inspect() {
        if (locked) throw Fault::Permission;
        if (abort) throw Fault::DeviceLost;
    }
    bool post(live::Request r) {
        std::lock_guard lock(gate);
        if(done || stopAccepted || r.id!=1 || r.generation!=2) return false;
        // Keep FIFO acknowledgements and reserve the last slot for Stop.
        constexpr size_t capacity=8;
        const bool stop=r.command==live::Command::Stop;
        if(commands.size()>=(stop ? capacity : capacity-1)) return false;
        commands.push_back(r);
        stopAccepted=stop;
        return true;
    }
    std::optional<live::Request> next() {
        std::lock_guard lock(gate);
        if(commands.empty()) return {};
        auto r=commands.front(); commands.pop_front();
        return r;
    }
    void point(Pipeline& pipeline,bool manual) {
        if (session.v[4]==2 || (!manual && !in.selection.clicks)) return;
        POINT p{};
        if (!GetCursorPos(&p) || !PtInRect(&in.bounds,p)) return;
        DWORD pid{};
        HWND window=WindowFromPoint(p);
        if (!window || !GetWindowThreadProcessId(window,&pid) || pid==GetCurrentProcessId()) return;
        if (auto e=session.point(manual,p.x-in.bounds.left,p.y-in.bounds.top,
            in.bounds.right-in.bounds.left,in.bounds.bottom-in.bounds.top)) pipeline.event(*e);
    }

    bool stopPending() {
        std::lock_guard lock(gate);
        return std::any_of(commands.begin(),commands.end(),[](auto r){return r.command==live::Command::Stop;});
    }
    bool capture(Writer& writer) {
        inspect();
        if (stopPending()) { session.apply(Stop); return false; }
        Interval src(in,session.v[5]);
        src.open();
        Time deadline=now()+10000000;
        while (!src.primed()) {
            inspect(); src.check(); writer.check();
            if (stopPending()) { session.apply(Stop); return false; }
            need(now()<deadline,Fault::DeviceLost);
            Sleep(4);
        }
        Pipeline pipeline(writer,src);
        if (stopPending()) { session.apply(Stop); return false; }
        src.armAudio();
        while (now()<src.origin) {
            inspect();
            if (stopPending()) { session.apply(Stop); return false; }
            src.poll(); Sleep(2);
        }
        inspect();
        session.apply(Started);
        notify();
        bool down=in.selection.clicks && (GetAsyncKeyState(VK_LBUTTON)&0x8000);
        for (;;) {
            inspect(); src.check(); writer.check();
            Time wall=now(),time=active(src.origin,wall,src.offset);
            session.apply(Tick,time);
            elapsed=time;
            if(auto r=next()) {
                switch (r->command) {
                case live::Command::Stop:
                case live::Command::Pause: {
                    bool pause=r->command==live::Command::Pause;
                    session.apply(pause?Pause:Stop);
                    if(!pause) notify();
                    src.screen.request_stop(); src.cameraWorker.request_stop();
                    src.drain(wall,time);
                    src.close();
                    pipeline.pump(time,pause?End::Pause:End::Stop);
                    if(pause) {
                        while(writer.committed()!=time) { inspect(); writer.check(); Sleep(5); }
                        session.apply(Paused);
                        notify();
                    }
                    return pause;
                }
                case live::Command::Scene:
                    if(session.send(Scene,int(r->scene)))
                        pipeline.event({time,0,layout(int(r->scene))});
                    break;
                case live::Command::Mark: point(pipeline,true); break;
                default: break;
                }
                notify();
            }
            if (in.selection.clicks) {
                bool pressed=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
                if (pressed && !down) point(pipeline,false);
                down=pressed;
            }
            src.poll();
            pipeline.pump(time);
            Sleep(2);
        }
    }

    void run() noexcept {
        std::unique_ptr<Writer> writer;
        try {
            winrt::init_apartment();
            auto s=in.selection;
            writer=std::make_unique<Writer>(in.folder,groups::Options{bool(s.camera),
                s.mic?2u:0u,s.mix?2u:0u,s.clicks});
            session.apply(Begin);
            while(capture(*writer)) {
                for (;;) {
                    inspect(); writer->check();
                    if(auto r=next()) {
                        if(r->command==live::Command::Stop) { session.apply(Stop); break; }
                        if(r->command==live::Command::Resume) { session.apply(Resume); break; }
                    }
                    Sleep(5);
                }
                if(session.v[2]==4) break;
            }
            writer->finish(true);
            writer->check();
        } catch (Fault f) { error=f; }
          catch (...) { error=Fault::Encode; }
        if(writer) { writer->finish(false); saved=writer->committed(); }
        if(error!=Fault::None) session.send(Lost,int(error));
        if(session.v[2]==4) session.send(Sealed,saved);
        if(!errorCode() && (!saved || saved!=elapsed)) error=Fault::Encode;
        done=true;
        PostMessageW(owner,updated,0,0);
    }
    bool errorCode() const noexcept { return error!=Fault::None; }
};
}
