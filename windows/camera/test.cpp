#include "camera.h"
#include <cassert>
#include <cstdio>

using namespace bloom::camera;
using namespace std;

// Instantiate and link the production path without ever requesting a device.
Result native(bool enabled, const wstring& link, stop_token stop,
              int64_t (*now)(), bool (*sink)(Mode, IMFSample*, int64_t)) {
    return run(enabled, link, stop, now, sink);
}

struct Fixture {
    static inline int opens, live, cancels;
    static inline bool denied, gap;
    int index = 0;
    Fixture() { ++live; }
    ~Fixture() { --live; }
    void cancel() noexcept { ++cancels; }
    Mode open(const wstring& link) {
        assert(link == L"chosen");
        ++opens;
        if (denied) winrt::throw_hresult(E_ACCESSDENIED);
        return {2, 2, 25, 1};
    }
    Packet next() {
        if (index == 3) winrt::throw_hresult(MF_E_SHUTDOWN);
        Packet p;
        check_hresult(MFCreateSample(p.sample.put()));
        com_ptr<IMFMediaBuffer> pixels;
        check_hresult(MFCreateMemoryBuffer(16, pixels.put()));
        BYTE* data = nullptr;
        check_hresult(pixels->Lock(&data, nullptr, nullptr));
        memset(data, 40 + index, 16);
        check_hresult(pixels->Unlock());
        check_hresult(pixels->SetCurrentLength(16));
        check_hresult(p.sample->AddBuffer(pixels.get()));
        p.discontinuity = gap && index == 1;
        p.ticks100ns = 9000000 + index++ * 400000;
        return p;
    }
};

int main() {
    winrt::init_apartment();
    check_hresult(MFStartup(MF_VERSION));
    assert((Mode{1280,720,30000,1001}.supported()));
    assert((!Mode{1280,720,31,1}.supported()));
    assert((!Mode{1920,1080,30,1}.supported()));
    assert((!Mode{1280,720,30,0}.supported()));
    Calibration clock;
    int64_t time;
    assert(clock.map(0, 100, time) && time == 100);
    assert(!clock.map(0, 101, time));
    assert(!clock.map(10, 80102, time));
    assert(!clock.map(900000, 101, time));
    assert(!clock.map(100, 99, time));
    Calibration overflow;
    assert(overflow.map(1, INT64_MAX, time));
    assert(!overflow.map(11, INT64_MAX, time));

    int frames = 0;
    auto now = [&] { return 500000LL + frames * 40000; };
    auto patch = [&](Mode mode, IMFSample* sample, int64_t us) {
        assert(mode.width == 2 && us == now());
        com_ptr<IMFMediaBuffer> buffer;
        check_hresult(sample->GetBufferByIndex(0, buffer.put()));
        BYTE* data = nullptr;
        DWORD size;
        check_hresult(buffer->Lock(&data, nullptr, &size));
        assert(size == 16 && data[0] == 40 + frames && data[15] == data[0]);
        check_hresult(buffer->Unlock());
        ++frames;
        return true;
    };
    stop_source stop;
    auto capture = [&] { return run<Fixture>(true, L"chosen", stop.get_token(), now, patch); };
    assert(run<Fixture>(false, L"chosen", {}, now, patch) == Result::disabled);
    assert(run<Fixture>(true, L"", {}, now, patch) == Result::unsupported);
    assert(Fixture::opens == 0);
    Fixture::denied = true;
    assert(capture() == Result::permission && frames == 0 && Fixture::live == 0);
    Fixture::denied = false;
    // Record continuously while the preview switches to screen-only and back.
    int preview[2]{}, shown = 0;
    auto scene = [&](Mode mode, IMFSample* sample, int64_t us) {
        const bool visible = us < 540000 || us >= 580000;
        if (visible) {
            assert(shown < 2);
            preview[shown++] = frames;
        }
        return patch(mode, sample, us);
    };
    assert(run<Fixture>(true, L"chosen", {}, now, scene) == Result::lost);
    assert(frames == 3 && Fixture::opens == 2);
    assert(shown == 2 && preview[0] == 0 && preview[1] == 2);
    frames = 0;
    Fixture::gap = true;
    assert(capture() == Result::clock && frames == 1);
    Fixture::gap = false;
    frames = 0;
    assert(run<Fixture>(true, L"chosen", {}, now, [](auto...) { return false; }) == Result::overload);
    auto cancel = [&](Mode m, IMFSample* s, int64_t us) {
        stop.request_stop();
        return patch(m, s, us);
    };
    assert(run<Fixture>(true, L"chosen", stop.get_token(), now, cancel) == Result::cancelled);
    assert(capture() == Result::cancelled && Fixture::opens == 5 && frames == 1);
    assert(Fixture::live == 0 && Fixture::cancels == 1);
    check_hresult(MFShutdown());
    puts("Camera synthetic samples, calibration, refusal, loss and cancellation passed");
}
