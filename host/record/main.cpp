#include "worker.hpp"
#include <wtsapi32.h>

namespace bloom::record {
class App final : public Setup {
    HWND owner{}, panel{};
    std::unique_ptr<Job> job;
    live::Strip strip;
    start::Panel setup;
    bool testing{}, testedTray{}, testedKey{}, running{}, cancelled{};
    Time deadline{}, refreshAt{};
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
                job.reset();
                testing=cancelled=running=false;
                setup.update({1,3,start::Phase::idle,0,L"Start cancelled or device unavailable. Select sources again."});
                ShowWindow(panel,SW_SHOW);
                return;
            }
            auto text=job->errorCode()?L"Recording stopped early. Verified seconds: ":L"Recording saved. Seconds: ";
            auto message=text+std::to_wstring(job->saved/1000000)+L"\n"+job->in.folder.wstring();
            if(job->errorCode()) message+=L"\nKeep the folder for recovery. Check devices and free space.";
            MessageBoxW(nullptr,message.c_str(),L"Bloom",job->errorCode()?MB_ICONWARNING:MB_OK);
            job.reset();
            return;
        }
        if (!job->worker.joinable()) {
            if (cancelled || job->locked || (testing && now()>=deadline)) {
                job->session.apply(Cancel);
                strip.close();
                job.reset();
                setup.update({1,3,start::Phase::idle,0,L"Cancelled. Confirm the display again."});
                return;
            }
            if (testing) return;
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
        // Avoid synthetic acknowledgements while a real request is awaiting a reply.
        if (running && strip.handle() && now()>=refreshAt) {
            refreshAt=now()+250000;
            SetDlgItemTextW(strip.handle(),11,live::clockText(job->elapsed).c_str());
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
        if (!routes.ready(true,true)) { strip.close(); return 0; }
        auto help=routes.help()+L"\n\nBloom records the full display and all enabled sources even when hidden. "
            L"The strip stays hidden until exclusion is verified.\n"
            L"After closing this message, test Stop within 30 seconds to start the countdown. "
            L"Double-click the tray icon or press Ctrl+Alt+S if available. Escape cancels.";
        if(MessageBoxW(panel,help.c_str(),L"Check Stop before recording",MB_OKCANCEL)!=IDOK ||
           !valid(s)) { strip.close(); return 0; }
        job=std::make_unique<Job>(owner,std::move(in));
        testing=true; testedTray=testedKey=cancelled=false;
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
                    auto s=job->in.selection;
                    live::Snapshot initial{1,2,live::State::Recording,live::Scene(s.scene),
                        true,bool(s.camera),bool(s.mic),bool(s.mix),0,0};
                    if(strip.availability().readyFor(initial,key,tray)) {
                        testedKey=key; testedTray=tray;
                        testing=false;
                        deadline=now()+s.options.seconds*1000000LL;
                    } else SetDlgItemTextW(panel,STATUS_TEXT,L"Shortcut conflict. Test Stop with the tray icon.");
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
