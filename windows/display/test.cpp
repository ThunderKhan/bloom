#include "display.h"
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace bloom::display;

// Compile and link the real adapter without opening a picker or a device.
Result native(const Item& picked, HMONITOR monitor, std::stop_token stop,
              bool (*sink)(dx::Direct3D11::IDirect3DSurface, int64_t)) {
    return run(picked, monitor, stop, sink);
}

constexpr Size mode{1920,1080};
struct Pool {
    int selected = 1, live = 0, count = 0;
    Size size = mode;
    bool duplicate = false;
    std::stop_source stop;
    struct Frame {
        Pool* pool;
        explicit operator bool() const { return true; }
        void Close() { assert(pool->live == 1); --pool->live; }
        Size ContentSize() const { return pool->size; }
        auto SystemRelativeTime() const {
            return std::chrono::duration<int64_t, std::ratio<1,10000000>>(
                pool->duplicate ? 1 : pool->count * 333333);
        }
        auto Surface() const {
            struct Corners { int left, right; };
            const Corners displays[] = {{11,12},{21,22}};
            return displays[pool->selected];
        }
    };
    Frame TryGetNextFrame() {
        assert(live == 0 && count < 5);
        ++live;
        ++count;
        return {this};
    }
};

int main() {
    assert(validate(false,true,true,mode,true) == Result::cancelled);
    assert(validate(true,false,true,mode,true) == Result::cancelled);
    assert(validate(true,true,false,mode,true) == Result::mismatch);
    assert(validate(true,true,true,mode,false) == Result::color);
    assert(validate(true,true,true,{3840,2160},true) == Result::resolution);
    assert(validate(true,true,true,{720,1280},true) == Result::resolution);
    assert(validate(true,true,true,mode,true) == Result::ready);
    auto ready = [] { return Result::ready; };
    for (int display : {0,1}) {
        Pool pool;
        pool.selected = display;
        int n = 0;
        auto check = [&](auto pixels, int64_t time) {
            ++n;
            assert(time == n * 333333 && pixels.left == 11 + display * 10);
            assert(pixels.right == 12 + display * 10);
            if (n == 3) pool.stop.request_stop();
            return true;
        };
        assert(pump(pool, mode, pool.stop.get_token(), ready, check) == Result::cancelled);
        assert(n == 3 && pool.live == 0);
    }
    auto reject = [](auto, auto) { return false; };
    Pool resize;
    resize.size = {800,600};
    assert(pump(resize, mode, {}, ready, reject) == Result::resized && !resize.live);
    Pool busy;
    assert(pump(busy, mode, {}, ready, reject) == Result::overload && !busy.live);
    Pool repeated;
    repeated.duplicate = true;
    assert(pump(repeated, mode, {}, ready, [](auto,auto){ return true; }) == Result::clock);
    assert(!repeated.live && repeated.count == 2);
    for (auto failure : {Result::closed, Result::lost, Result::color}) {
        Pool pool;
        auto status = [&] { return pool.live ? failure : Result::ready; };
        assert(pump(pool, mode, {}, status, reject) == failure && !pool.live);
    }
    puts("Synthetic display corners, timing, cancellation, lease release and faults passed");
}
