#include "worker.hpp"
#include <wtsapi32.h>

namespace bloom::record {
class App final : public Setup {
    HWND owner{}, panel{};
    std::unique_ptr<Job> job;
    live::Strip strip;
    start::Panel setup;
    bool testing{}, testedTray{}, testedKey{}, running{}, cancelled{};
    Time deadline{}, refreshAt{}, nextTrayCheck{};
    bool lostTray{};
    std::wstring stopHint;
    unsigned lastSecond{};
    static const wchar_t* recovery(Fault fault) {
        switch (fault) {
        case Fault::Permission: return L"Unlock Windows and check capture permissions.";
        case Fault::DeviceLost: return L"Reconnect your devices and select your screen again.";
        case Fault::DiskLow: return L"Free up space or choose another drive.";
        case Fault::Overload: return L"Close busy apps or try recording without the camera.";
        case Fault::Unsupported: return L"Choose a supported screen or device.";
        case Fault::Busy: return L"Close other apps using the device.";
        default: return L"Check the recording folder and available space.";
        }
    }
    live::Snapshot snapshot{};
    static bool submit(void* context,live::Request r) noexcept {
        auto& app=*static_cast<App*>(context);
        try { return app.job && app.job->post(r); }
        catch (...) { if(app.job) app.job->abort=true; return false; }
    }
    static LRESULT CALLBACK window(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
        auto app=reinterpret_cast<App*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if (app) {
            if (msg==WM_DISPLAYCHANGE || (msg==WM_WTSSESSION_CHANGE && wp==WTS_SESSION_LOCK) ||
                (msg==WM_POWERBROADCAST && wp==PBT_APMSUSPEND)) {
                app->invalidateDisplay();
                if (app->job) app->job->locked=true;
                app->stopPreviews();
                if (!app->job && app->panel) app->setup.displayChanged();
            }
            if (msg==WM_CLOSE) {
                if (app->job) app->job->abort=true;
                return 0;
            }
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    void report() {
        if (!job) return;
        if (job->done) {
            job->worker.join();
            strip.close();
            if (panel && IsWindow(panel)) {
                std::wstring reason=cancelled ? L"Cancelled. Choose a screen to try again." :
                    std::wstring(L"Could not start. ")+recovery(job->error);
                job.reset();
                testing=cancelled=running=false;
                setup.update({1,3,start::Phase::idle,0,reason});
                ShowWindow(panel,SW_SHOW);
                return;
            }
            const bool early=job->errorCode();
            std::wstring message;
            if(lostTray) message=L"Bloom stopped because the tray control became unavailable.\n\n";
            if(early) {
                message+=recovery(job->error);
                message+=L"\nKeep any project files for recovery.\n\n";
            }
            message+=early ? L"Verified duration  " : L"Duration  ";
            message+=live::clockText(job->saved);
            message+=L"\n\nProject folder\n"+job->in.folder.wstring();
            job.reset();
            recorderDialog(nullptr,early ? L"Recording stopped early" : L"Recording saved",
                           message,nullptr,early);
            return;
        }
        if (!job->worker.joinable()) {
            if (cancelled || job->locked || (testing && now()>=deadline)) {
                job->session.apply(Cancel);
                strip.close();
                job.reset();
                auto reason=cancelled ? L"Cancelled. Choose a screen to try again." :
                    testing && now()>=deadline ? L"Stop test timed out. Choose a screen and try again." :
                    L"Screen access changed. Choose a screen again.";
                testing=cancelled=false;
                setup.update({1,3,start::Phase::idle,0,reason});
                return;
            }
            if (testing) {
                // The countdown takes ownership of the status once Stop is proven.
                auto left=deadline-now();
                if(left<=0) return;
                auto seconds=unsigned((left+999999)/1000000);
                if(seconds!=lastSecond) {
                    lastSecond=seconds;
                    setup.stopTest(stopHint,seconds);
                }
                return;
            }
            auto remaining=deadline-now();
            if (remaining>0) {
                setup.update({1,2,start::Phase::arming,unsigned((remaining+999999)/1000000),{}});
                return;
            }
            ShowWindow(panel,SW_HIDE);
            job->worker=std::thread([work=job.get()]{work->run();});
            return;
        }
        std::deque<live::Snapshot> changes;
        { std::lock_guard lock(job->gate); changes.swap(job->replies); }
        for (auto s:changes) {
            snapshot=s;
            if (!running) {
                if (!strip.begin(s,testedKey,testedTray)) { job->abort=true; return; }
                setup.update({1,2,start::Phase::recording,0,{}});
                panel=nullptr;
                running=true;
            } else strip.acknowledge(s);
        }
        if (running && strip.handle() && !lostTray && now()>=nextTrayCheck) {
            nextTrayCheck=now()+1000000;
            auto guard=strip.checkStopRoute();
            lostTray=guard!=live::StopGuard::Available;
            if (guard==live::StopGuard::Failed) job->abort=true;
        }
        // Avoid synthetic acknowledgements while a real request is awaiting a reply.
        if (running && strip.handle() && now()>=refreshAt) {
            refreshAt=now()+250000;
            strip.updateClock(job->elapsed);
        }
    }
public:
    App():strip(submit,this),setup(*this,loadPreferences(),reducedMotion()) {}
    ~App() {
        if (job) { job->abort=true; job.reset(); }
        if(owner) { WTSUnRegisterSessionNotification(owner); DestroyWindow(owner); }
    }
    start::Token begin(start::Selection s) override try {
        if (job || !valid(s)) return 0;
        MONITORINFO info{sizeof(info)};
        if(!GetMonitorInfoW(monitor,&info)) return 0;
        GUID guid{};
        winrt::check_hresult(CoCreateGuid(&guid));
        wchar_t id[40]{};
        need(StringFromGUID2(guid,id,40)==39);
        Input in{s,picked,monitor,info.rcMonitor,cameraLink,micId,mixId,
            destinationRoot/(std::wstring(L"Bloom-")+std::wstring(id+1,36)+L".bloom")};
        if (!strip.prepare(false)) return 0;
        auto routes=strip.availability();
        const live::Snapshot initial{1,2,live::State::Recording,live::Scene(s.scene),
            true,bool(s.camera),bool(s.mic),bool(s.mix),0,0};
        bool key=routes.readyFor(initial,true,false);
        bool tray=routes.readyFor(initial,false,true);
        if(!key && !tray) { strip.close(); return 0; }
        stopHint=key ? L"Press Ctrl+Alt+S." : L"Double-click the Bloom tray icon.";
        std::wstring help=L"After you select Start test, you have 30 seconds.\n\n";
        help+=stopHint;
        if(key && tray) help+=L" Or double-click the Bloom tray icon.";
        help+=s.options.seconds ? L"\nThe countdown starts when the test succeeds." : L"\nRecording starts immediately when the test succeeds.";
        help+=L"\n\nUse the same control to stop recording. Bloom records the entire screen "
              L"and all enabled sources, even when hidden.";
        if(tray) help+=L"\nIf you test the tray icon, Bloom stops if it loses that control.";
        auto missing=routes.unavailableKeys();
        if(!missing.empty()) help+=L"\n\n"+missing;
        if(!recorderDialog(panel,L"Test how to stop recording",help,L"Start test") ||
           !valid(s)) { strip.close(); return 0; }
        lastSecond=0;
        job=std::make_unique<Job>(owner,std::move(in));
        testing=true; testedTray=testedKey=cancelled=lostTray=false;
        nextTrayCheck=0;
        deadline=now()+30000000;
        return 1;
    } catch (...) { strip.close(); job.reset(); return 0; }
    void cancel(start::Token) override {
        cancelled=true;
        if (job) job->abort=true;
    }
    int loop() {
        WNDCLASSW wc{};
        wc.lpfnWndProc=window;
        wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"BloomRecordEvents";
        need(RegisterClassW(&wc)!=0);
        owner=CreateWindowW(wc.lpszClassName,L"",0,0,0,0,0,nullptr,nullptr,wc.hInstance,nullptr);
        need(owner && WTSRegisterSessionNotification(owner,NOTIFY_FOR_THIS_SESSION));
        SetWindowLongPtrW(owner,GWLP_USERDATA,LONG_PTR(this));
        panel=setup.create();
        need(panel && SetTimer(owner,1,30,nullptr));
        // Project opening belongs to the studio, unavailable in the trial.
        ShowWindow(GetDlgItem(panel,OPEN_PROJECT),SW_HIDE);
        ShowWindow(panel,SW_SHOW);
        MSG msg{};
        while((job || IsWindow(panel)) && GetMessageW(&msg,nullptr,0,0)>0) {
            if(msg.hwnd==owner && (msg.message==updated || msg.message==WM_TIMER)) { report(); continue; }
            if(job && msg.hwnd==strip.handle() && !running) {
                bool key=msg.message==WM_HOTKEY && msg.wParam==live::first+6;
                bool tray=msg.message==live::trayMessage && msg.wParam==1 && msg.lParam==WM_LBUTTONDBLCLK;
                if(key || tray) {
                    if (!testing) { cancel(1); continue; }
                    // A hotkey can arrive before a lower-priority timeout message.
                    if (cancelled || job->locked || now()>=deadline) { report(); continue; }
                    auto s=job->in.selection;
                    live::Snapshot initial{1,2,live::State::Recording,live::Scene(s.scene),
                        true,bool(s.camera),bool(s.mic),bool(s.mix),0,0};
                    if(strip.availability().readyFor(initial,key,tray)) {
                        testedKey=key; testedTray=tray;
                        testing=false;
                        deadline=now()+s.options.seconds*1000000LL;
                    } else if (strip.availability().tray) setup.stopTest(stopHint,lastSecond);
                    continue;
                }
            }
            if (setup.translate(msg) || (strip.handle() && IsDialogMessageW(strip.handle(),&msg))) continue;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        return 0;
    }
};
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        winrt::check_hresult(MFStartup(MF_VERSION));
        int result=bloom::record::App{}.loop();
        MFShutdown();
        return result;
    } catch (...) {
        MessageBoxW(nullptr,L"Recording unavailable. Check Windows permissions and free space.",L"Bloom",MB_ICONERROR);
        return 1;
    }
}
