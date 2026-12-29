#include "start.hpp"
#include <cassert>
#include <fstream>
#include <cstdio>

using namespace bloom::start;

struct Fake : Host {
    uint64_t free = 2000000000;
    bool deny{}, mismatch{};
    int frames{}, cancels{}, starts{}, previews{};
    Selection last{};
    std::string actions;
    std::vector<Display> pick(HWND) override {
        actions += 'P';
        return {{42, 2, 1920, 1080}};
    }
    bool confirm(Token d) override {
        actions += 'C';
        return d == 42 && !mismatch;
    }
    Folder destination(HWND, bool) override { return {17, L"Test folder", free}; }
    Token preview(HWND, int id) override {
        if (deny) return 0;
        ++previews;
        actions += '+';
        return id;
    }
    void closePreview(Token) override { --previews; actions += '-'; }
    void draw(Token t, HDC, RECT) override { assert(previews && t == CAMERA); ++frames; }
    unsigned level(Token) override { return 63; }
    void savePreferences(std::string bytes) override {
        std::ofstream("preferences.test", std::ios::binary) << bytes;
    }
    void openProject(HWND) override {}
    Token begin(Selection s) override {
        assert(!previews);
        last = s;
        actions += 'B';
        return ++starts;
    }
    void cancel(Token id) override {
        assert(id == Token(starts));
        ++cancels;
        actions += 'X';
    }
};

int main() {
    Fake host;
    Panel panel(host, "", false);
    HWND w = panel.create();
    assert(w);
    ShowWindow(w, SW_SHOW);
    SetFocus(GetDlgItem(w, PICK));
    auto key = [&](int vk) {
        for (UINT m : {WM_KEYDOWN, WM_KEYUP}) {
            MSG msg{GetFocus(), m, WPARAM(vk), m == WM_KEYDOWN ? 1 : LPARAM(0xc0000001)};
            if (!panel.translate(msg)) DispatchMessageW(&msg);
        }
    };
    auto space = [&](int id) {
        assert(GetFocus() == GetDlgItem(w, id));
        key(VK_SPACE);
    };
    auto choose = [&] {
        space(PICK);
        assert(GetFocus() == GetDlgItem(w, DISPLAY));
        assert(!IsWindowEnabled(GetDlgItem(w, CONFIRM)));
        key(VK_DOWN);
        key(VK_TAB);
        space(CONFIRM);
    };
    auto click = [&](int id) { SendDlgItemMessageW(w, id, BM_CLICK, 0, 0); };
    auto recordable = [&] { return IsWindowEnabled(GetDlgItem(w, RECORD_TAKE)); };
    assert(!recordable());
    choose();
    assert(GetFocus() == GetDlgItem(w, CAMERA));
    for (int i = 0; i < 8; ++i) key(VK_TAB);
    space(CONSENT);
    key(VK_TAB);
    key(VK_TAB);
    space(RECORD_TAKE);
    auto& s = host.last;
    assert(host.actions == "PCB" && s.display == 42 && s.folder == 17);
    assert(!s.camera && !s.mic && !s.mix && !s.clicks && s.options.seconds == 3);
    panel.update({1, 2, Phase::arming, 2});
    panel.update({1, 1, Phase::idle});
    panel.update({2, 3, Phase::idle});
    key(VK_ESCAPE);
    key(VK_ESCAPE);
    assert(host.actions == "PCBX" && host.cancels == 1);
    panel.update({1, 3, Phase::idle});
    assert(!recordable());
    host.mismatch = true;
    choose();
    assert(!recordable());
    host.mismatch = false;
    choose();
    space(CAMERA);
    UpdateWindow(GetDlgItem(w, PREVIEW));
    assert(host.frames && host.previews == 1);
    host.deny = true;
    click(MIC);
    click(CONSENT);
    assert(!host.previews && !recordable() && IsDlgButtonChecked(w, MIC));
    click(MIC);
    host.deny = false;
    host.free = (512ULL << 20) + 5999999;
    click(FOLDER);
    click(CONSENT);
    assert(!recordable());
    ++host.free;
    click(FOLDER);
    click(CONSENT);
    assert(recordable());
    click(CAMERA);
    click(CONSENT);
    assert(!recordable());
    host.free = 2000000000;
    click(FOLDER);
    click(MIC);
    click(MIX);
    click(CLICKS);
    click(MOTION);
    click(CONSENT);
    click(RECORD_TAKE);
    assert(host.starts == 2 && !host.previews && s.camera && s.mic && s.mix && s.clicks);
    assert(s.groupBudget() == 10554000 && s.options.reduced);
    panel.update({2, 1, Phase::idle, 0, L"Permission denied"});
    assert(!recordable() && !host.previews);
    std::ifstream file("preferences.test", std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(file), {}};
    assert(bytes == "{\"version\":1,\"reducedMotion\":true,\"countdownSeconds\":3}\n");
    file.close();
    std::remove("preferences.test");
    Panel restart(host, bytes, false);
    HWND next = restart.create();
    assert(next && IsDlgButtonChecked(next, MOTION));
    for (int id : {CAMERA, MIC, MIX, CLICKS, CONSENT})
        assert(!IsDlgButtonChecked(next, id));
    assert(!IsWindowEnabled(GetDlgItem(next, RECORD_TAKE)));
    puts("Start keyboard, consent, countdown, storage, denial and restart passed");
}
