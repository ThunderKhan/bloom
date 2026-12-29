#define BLOOM_EDIT_TEST
#include "files.h"
#include "editor.h"
#include <cassert>
#include <fstream>
#include <iostream>

using namespace edits;

static void refuses(Fault expected, auto operation) {
    try { operation(); }
    catch (Fault actual) {
        assert(expected == actual);
        return;
    }
    assert(false);
}

static void exercise(Path dir) {
    Files files(dir);
    Project p{"fixture", 6000000, true, false, {3}};
    int calls = 0;
    auto events = [&] {
        ++calls;
        return Events{{{1, 0, "live", "bubble"}, {2, 2000000, "live", "split"}},
            {{3, 3000000, "manual", .5, .5}}};
    };
    Editor editor(p, files.read(), events);
    auto original = editor.current();
    assert(editor.base() == 1 && !files.read() && original->trimOut == 6000000);
    auto local = p;
    local.id = "a29a1861-34cc-4ee2-813f-9aadc716503e";
    auto encoded = encode({1, 2, local.id, *original});
    assert(decode(local, encoded).projectId == local.id);
    refuses(Fault::InvalidProject, [&]{ decode(p, encoded); });
    std::filesystem::create_hard_link(dir / L"screen.mp4", dir / L"edit.json");
    refuses(Fault::InvalidProject, [&]{ files.read(); });
    std::filesystem::remove(dir / L"edit.json");
    Draft d = *original;
    d.trimIn = 1000000;
    d.trimOut = 5000000;
    d.gains[0].gain = 1.25;
    d.motion = false;
    editor.change(1, d);
    editor.save(files);
    auto saved = files.read();
    assert(saved && !files.backup() && editor.base() == 2);
    editor.undo();
    assert(editor.current() == original);
    editor.redo();
    assert(editor.current()->trimIn == 1000000);

    Editor restart(p, files.read(), events);
    assert(calls == 1 && !restart.isDirty());
    refuses(Fault::InvalidState, [&]{ restart.undo(); });
    auto clip = restart.current();
    assert(clip->trimIn == 1000000 && clip->trimOut == 5000000);
    assert(clip->scenes[1].tUs == 2000000 && clip->focus[0].tUs == 3000000);
    assert(clip->gains[0].gain == 1.25 && !clip->motion);
    refuses(Fault::Stale, [&]{ restart.change(1, d); });
    auto invalid = [&](auto mutate) {
        auto bad = d;
        mutate(bad);
        refuses(Fault::InvalidProject, [&]{ restart.change(2, bad); });
        assert(restart.current() == clip && !restart.isDirty() && files.read() == saved);
    };
    invalid([](Draft& a){ a.trimOut = a.trimIn; });
    invalid([](Draft& a){ a.trimOut = 6000001; });
    invalid([](Draft& a){ a.focus.push_back({4, 4399999, "manual", 0, 1}); });
    invalid([](Draft& a){ a.scenes.push_back({4, 2199999, "manual", "screen"}); });
    invalid([](Draft& a){ a.scenes[0].id = 3; });
    invalid([](Draft& a){ a.focus[0].x = -0.1; });
    invalid([](Draft& a){ a.gains[0].gain = 2.1; });
    invalid([](Draft& a){ a.gains[0].trackId = 4; });
    invalid([](Draft& a){ a.focus[0].origin = "click"; });
    for (auto bytes : {saved->substr(1), "{\"version\":1," + saved->substr(1),
            saved->substr(0, 11) + "2" + saved->substr(12), *saved + "!"}) {
        refuses(Fault::InvalidProject, [&]{ decode(p, bytes); });
    }
    refuses(Fault::InvalidProject, [&]{ decode(p, string(limit + 1, ' ')); });

    d.focus.clear();
    restart.change(2, d);
    restart.undo();
    assert(restart.current() == clip);
    d.scenes[1].kind = "screen";
    d.gains[0].muted = true;
    restart.change(2, d);
    refuses(Fault::InvalidState, [&]{ restart.redo(); });
    {
        Handle block(CreateFileW((dir / L"edit.json").c_str(), GENERIC_READ, FILE_SHARE_READ,
            nullptr, OPEN_EXISTING, 0, nullptr));
        assert(block.h != INVALID_HANDLE_VALUE);
        refuses(Fault::Busy, [&]{ restart.save(files); });
        assert(files.read() == saved && restart.base() == 2 && restart.isDirty());
    }
    restart.save(files);
    assert(files.backup() == saved && !restart.isDirty());
    refuses(Fault::Stale, [&]{ editor.save(files); });
    Editor reopened(p, files.read(), events);
    assert(calls == 1 && reopened.base() == 3 && reopened.current()->focus.empty());
    assert(reopened.current()->scenes[1].kind == "screen" && reopened.current()->gains[0].muted);
    const auto third = files.read();
    reopened.change(3, *clip);
    {
        Handle block(CreateFileW((dir / L"edit.json").c_str(), GENERIC_READ, FILE_SHARE_READ,
            nullptr, OPEN_EXISTING, 0, nullptr));
        assert(block.h != INVALID_HANDLE_VALUE);
        refuses(Fault::Busy, [&]{ reopened.save(files); });
        assert(files.read() == third && files.backup() == saved && reopened.isDirty());
    }
    reopened.save(files);
    assert(files.backup() == third && reopened.base() == 4);
    assert(!blood_last_trap_code());
}

int main() {
    auto dir = std::filesystem::temp_directory_path() /
        (std::to_wstring(GetCurrentProcessId()) + L"-edits.bloom");
    assert(std::filesystem::create_directory(dir));
    auto source = dir / L"screen.mp4";
    std::ofstream(source, std::ios::binary) << "synthetic-sealed-bytes";
    try { exercise(std::filesystem::canonical(dir)); }
    catch (Fault fault) {
        std::cerr << "unexpected fault " << static_cast<int>(fault) << " at check "
                  << failedCheck << ", system code " << systemError << '\n';
        return 1;
    }
    std::ifstream media(source, std::ios::binary);
    assert(string(std::istreambuf_iterator<char>(media), {}) == "synthetic-sealed-bytes");
    media.close();
    std::filesystem::remove_all(dir);
    std::cout << "PASS F2 restart, history, stale and invalid edits, replacement, retry, backup, source bytes\n";
}
