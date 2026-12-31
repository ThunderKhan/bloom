#include "worker.hpp"
#include <cassert>
#include <iostream>

using namespace bloom::record;

void captureFaultGuards() {
    using D=bloom::display::Result;
    using C=bloom::camera::Result;
    using A=bloom::audio::Status;
    for (auto r : {D::resolution,D::color,D::unsupported})
        assert(captureFault(r)==Fault::Unsupported);
    assert(captureFault(C::unsupported)==Fault::Unsupported);
    assert(captureFault(A::unsupported)==Fault::Unsupported);
    assert(captureFault(D::permission)==Fault::Permission);
    assert(captureFault(C::permission)==Fault::Permission);
    assert(captureFault(A::permission)==Fault::Permission);
    assert(captureFault(A::ok)==Fault::None);
    assert(captureFault(A::overflow)==Fault::Overload);
    assert(captureFault(D::overload)==Fault::Overload);
    assert(captureFault(C::overload)==Fault::Overload);
    assert(captureFault(A::discontinuity)==Fault::DeviceLost);
    assert(captureFault(D::closed)==Fault::DeviceLost);
    assert(captureFault(C::lost)==Fault::DeviceLost);
    Input in{};
    // No audio means drain can finish without polling either producer.
    Interval late(in,0);
    late.cameraWorker=std::jthread([&](std::stop_token stop) {
        while (!stop.stop_requested()) std::this_thread::yield();
        late.fail(Fault::Permission);
    });
    try { late.finish(1000000,0); assert(false); }
    catch (Fault f) { assert(f==Fault::Permission && !late.cameraWorker.joinable()); }
    Interval src(in,0);
    src.check();
    src.fail(Fault::Permission);
    src.fail(Fault::DeviceLost);
    try { src.check(); assert(false); }
    catch (Fault f) { assert(f==Fault::Permission); }
}

void commandGuards() {
    using bloom::live::Command;
    Input in{};
    in.selection={1,2,3,4,5,bloom::start::Scene::bubble,true,{}};
    Job job(nullptr,std::move(in));
    assert(!job.post({1,1,Command::Stop,{}}));
    assert(!job.post({2,2,Command::Stop,{}}));
    for(int i=0;i<7;++i) assert(job.post({1,2,Command::Mark,{}}));
    assert(!job.post({1,2,Command::Mark,{}}));
    assert(job.post({1,2,Command::Stop,{}}));
    assert(job.stopPending());
    for(int i=0;i<7;++i) {
        auto r=job.next();
        assert(r && r->command==Command::Mark);
    }
    auto last=job.next();
    assert(last && last->command==Command::Stop);
    assert(!job.post({1,2,Command::Stop,{}}));
    assert(!job.post({1,2,Command::Resume,{}}));
    assert(!job.next());
}

void sessionGuards() {
    Session empty;
    assert(!empty.send(Start));
    Session s(Session::Sources{1});
    assert(s.hasDisplay());
    s.apply(Start);
    s.apply(Cancel);
    assert(!s.hasDisplay() && !s.send(Op::Started));
    for (auto f:{Fault::Permission,Fault::DeviceLost,Fault::Overload}) {
        Session t(Session::Sources{1});
        t.apply(Start);
        t.apply(Begin);
        t.apply(Op::Started);
        assert(!t.point(false,2,2,1920,1080));
        t.apply(Tick,5100000);
        for (int unknown : {0,17}) {
            assert(!t.send(static_cast<Op>(unknown)));
            auto unchanged=t.snapshot();
            assert(unchanged.state==bloom::live::State::Recording && unchanged.screen);
            assert(unchanged.elapsedUs==5100000 && unchanged.fault==Fault::None);
        }
        if (f==Fault::Permission) t.apply(Lock); else t.apply(Lost,int(f));
        assert(!t.point(true,2,2,1920,1080));
        t.apply(Sealed,5000000);
        auto result=t.snapshot();
        assert(result.state==bloom::live::State::Review && result.sealedUs==5000000 && result.fault==f);
    }
    Pcm pcm;
    int16_t sample[]{1,-1};
    assert(!pcm.add(1,sample,2));
    for(int i=0;i<12000;++i) assert(pcm.add(i,sample,2));
    assert(!pcm.add(12000,sample,2));
    for (int lag:{20000,42000}) for (int hz:{90,120,144}) {
        Video fast;
        fast.arm(1000000,0);
        int i=0;
        for(int frame=0;frame<64;++frame) {
            auto deadline=pts(frame+1)+lag;
            while(i*1000000LL/hz<=deadline) {
                fast.push(1000000+i*1000000LL/hz,std::make_shared<Bytes>(1,BYTE(i)));
                ++i;
            }
            assert(fast.frames.size()<=3);
            auto result=fast.at(1000000+pts(frame),1000000);
            int expected=int(((pts(frame)+1)*hz-1)/1000000);
            assert(result && result->front()==BYTE(expected));
        }
        assert(!fast.dropped);
    }
    // Preserve bounded failure when the consumer really cannot keep up.
    Video slow;
    slow.arm(1000000,0);
    int inputIndex=0;
    for(int frame=0;frame<=150;++frame) {
        while(inputIndex*1000000LL/144<=pts(frame+1)+90000) {
            slow.push(1000000+inputIndex*1000000LL/144,std::make_shared<Bytes>(1,BYTE(inputIndex)));
            ++inputIndex;
        }
        assert(slow.frames.size()<=3);
        try {
            slow.at(1000000+pts(frame),1000000);
            assert(frame<150);
        } catch(Fault f) { assert(frame==150 && f==Fault::Overload); }
    }
    Video resumed;
    resumed.arm(2000000,10000);
    auto due=std::make_shared<Bytes>(1,42);
    resumed.push(2023333,due);
    for(int i=2;i<=4;++i)
        resumed.push(1990000+pts(i),std::make_shared<Bytes>(1,BYTE(i)));
    assert(resumed.at(2023333,2000000)==due && !resumed.dropped);
    assert(resumed.at(1990000+pts(2),2000000)->front()==2);
    Video v;
    auto pic=std::make_shared<Bytes>(8);
    for(int i=0;i<16;++i) v.push(1+i*41000,pic);
    assert(v.frames.size()==3);
    v.at(1,1);
    try { v.at(5000001,1); assert(false); }
    catch(Fault f) { assert(f==Fault::Overload); }
}

void exercise(const std::filesystem::path& folder) {
    Input in;
    in.selection={1,2,3,4,5,bloom::start::Scene::bubble,true,{}};
    in.folder=folder;
    Session s({1,2,3,4,true},bloom::live::Scene::Bubble);
    s.apply(Start); s.apply(Begin);
    Writer writer(folder,{true,2,2,true});
    BYTE white[16]{}, black[16]{};
    memset(white,255,16);
    auto screen=convert(white,8,2,2,false);
    auto camera=convert(black,8,2,2,true);
    assert(screen->front()==16 && (*screen)[960]>=234 && (*camera)[640]==16);
    for(int part=0;part<2;++part) {
        if (part) s.apply(Resume);
        s.apply(Op::Started);
        auto snapshot=s.snapshot();
        assert(snapshot.screen && snapshot.camera && snapshot.mic && snapshot.mix);
        assert(s.elapsedUs()==(part ? 2000000 : 0));
        Interval src(in,s.elapsedUs());
        src.origin=part ? 15000000 : 10000000;
        Pipeline pipeline(writer,src);
        for(int i=0;i<(part?120:60);++i) {
            Time frame=(part?60:0)+i;
            Time at=pts(frame),end=pts(frame+1);
            Time wall=src.origin+at-src.offset;
            s.apply(Tick,active(src.origin,wall,src.offset));
            if (frame==15 || frame==30 || frame==60) {
                int scene=frame==15?2:frame==30?0:3;
                s.apply(Scene,scene);
                pipeline.event({at,0,layout(scene)});
                if(scene==2) assert(!s.point(false,10,10,1920,1080));
            }
            if(frame==90) {
                auto mark=s.point(true,960,540,1920,1080);
                assert(mark && mark->us==3000000 && mark->x==.5);
                pipeline.event(*mark);
            }
            if(frame==120) {
                assert(!s.point(false,-1,50,1920,1080));
                auto click=s.point(false,480,270,1920,1080);
                assert(click && click->x==.25);
                pipeline.event(*click);
            }
            src.video[0].push(wall,screen);
            src.video[1].push(wall,camera);
            for(Time n=tick(at,48000);n<tick(end,48000);++n) {
                // The pause at 96000 samples must not restart the waveform.
                int16_t a[]{int16_t(n%997),0}, b[]{0,int16_t(-n%997)};
                assert(src.pcm[0].add(n,a,1) && src.pcm[1].add(n,b,2));
            }
            pipeline.pump(end);
        }
        Time end=part?6000000:2000000;
        s.apply(Tick,end);
        s.apply(part?Stop:Pause);
        pipeline.pump(end,part?End::Stop:End::Pause);
        auto deadline=GetTickCount64()+60000;
        while (writer.committed()!=end) {
            writer.check(); assert(GetTickCount64()<deadline); Sleep(10);
        }
        if (!part) {
            s.apply(Paused);
            assert(!s.point(false,100,100,1920,1080));
            assert(!s.snapshot().camera);
        }
    }
    writer.finish(true);
    writer.check();
    s.apply(Sealed,writer.committed());
    assert(s.snapshot().state==bloom::live::State::Review && s.elapsedUs()==6000000 && s.revision()==1);
    assert(std::filesystem::exists(folder/"complete.json"));
}
int wmain(int argc,wchar_t** argv) {
    try {
        assert(argc==2);
        winrt::init_apartment();
        winrt::check_hresult(MFStartup(MF_VERSION));
        captureFaultGuards();
        commandGuards();
        sessionGuards();
        exercise(std::filesystem::path(argv[1])/"F1.bloom");
        winrt::check_hresult(MFShutdown());
        puts("PASS F1 session, pause, clocks, two tracks of video and audio, consent, faults and common seals");
        return 0;
    } catch(Fault f) { std::cerr<<"Recorder fault "<<int(f)<<'\n'; }
      catch(...) { std::cerr<<"Unexpected test failure\n"; }
    return 1;
}
