#include "audio.hpp"
#include <cassert>
#include <cstdio>

using namespace bloom::audio;
struct Fake {
    static inline int opens[2], closes[2], releases;
    static inline Status error;
    static inline DWORD flags;
    static inline bool jump;
    static inline unsigned frames = 480;
    static inline Us span = 10000, wall;
    static inline int packets = 2;
    unsigned index{}, n{};
    float data[960]{};
    Status open(Track t, const std::wstring&, Format& format) {
        index = unsigned(t);
        ++opens[index];
        n = 0;
        format = {48000, 2, true};
        return Status::ok;
    }
    Status read(Packet& p) {
        if (error != Status::ok) return error;
        if (int(n) >= packets) return Status::ok;
        for (unsigned j = 0; j < 480; ++j) {
            data[j*2] = index ? 0.f : (j % 48 < 24 ? .5f : -.5f);
            data[j*2+1] = index ? (j % 24 < 12 ? .25f : -.25f) : 0.f;
        }
        p = {reinterpret_cast<BYTE*>(data), frames, n ? flags : 0,
             1000ULL + n * frames + (n && jump), UINT64((wall + n * span) * 10)};
        ++n;
        return Status::ok;
    }
    Status release(UINT32) { ++releases; return Status::ok; }
    void close() { ++closes[index]; }
};

bool discard(Track, Us, const int16_t*, unsigned) { return true; }
// Compile and link native entry points without accessing hardware in CI.
Status native(Capture<>& capture, const std::wstring* mic, const std::wstring* mix) {
    auto r = capture.start(mic, mix, {0,0});
    return r == Status::ok ? capture.poll(discard) : r;
}

int main() {
    std::wstring id = L"test";
    Capture<Fake> capture;
    for (unsigned mask = 0; mask < 4; ++mask) {
        Us counts[2]{};
        auto check = [&](Track t, Us i, const int16_t* pcm, unsigned channels) {
            assert(i == counts[unsigned(t)]++ && channels == 2);
            assert(pcm[0] == (t == Track::mic ? (i % 48 < 24 ? 16384 : -16384) : 0));
            assert(pcm[1] == (t == Track::mix ? (i % 24 < 12 ? 8192 : -8192) : 0));
            return true;
        };
        for (int group = 0; group < 2; ++group) {
            Fake::wall = group ? 15000000 : 10000000;
            Fake::packets = group ? 400 : 200;
            assert(capture.start(mask & 1 ? &id : nullptr, mask & 2 ? &id : nullptr,
                                 {Fake::wall, group ? 2000000 : 0}) == Status::ok);
            assert(capture.poll(check, group ? 19000000 : 12000000) == Status::ok);
        }
        for (unsigned i = 0; i < 2; ++i) {
            bool on = (mask & (1u << i)) != 0;
            assert(counts[i] == (on ? 288000 : 0));
            assert(Fake::opens[i] == (on ? 2 : 0) && Fake::closes[i] == Fake::opens[i]);
            Fake::opens[i] = Fake::closes[i] = 0;
        }
    }
    Fake::wall = 0;
    Fake::span = 10001;
    Fake::packets = 1000;
    Us count{};
    auto drift = [&](Track, Us i, const int16_t*, unsigned) { return i == count++; };
    assert(capture.start(&id, nullptr, {}) == Status::ok);
    assert(capture.poll(drift, 10001000) == Status::ok && count == 480048);

    Stream mono{{44100, 1, false}};
    int16_t pulse[441]{};
    pulse[0] = 30000;
    pulse[147] = -1234;
    count = 0;
    auto impulse = [&](Track, Us i, const int16_t* pcm, unsigned channels) {
        assert(channels == 1 && i == count++ && pcm[0] <= 0);
        if (i == 159) assert(pcm[0] == -1225);
        return true;
    };
    Origin origin{21, 0};
    assert(mono.accept(Track::mic, origin, {reinterpret_cast<BYTE*>(pulse),441}, 5021, impulse) == Status::ok);
    // With the origin moved 21 us, the peak is just before index 159.
    assert(mono.render(Track::mic, origin, 100000, 5021, impulse) == Status::ok && count == 240);

    // Source starts at 0.9 us. Its second sample at 21.733 us must
    // never contribute to the last eligible output tick before 21 us.
    Stream fractional{{48000, 1, false}};
    int16_t boundary[480]{};
    boundary[1] = 32000;
    int emitted = 0;
    auto checkCut = [&](Track, Us index, const int16_t* pcm, unsigned) {
        assert(index == 1 && pcm[0] == 0);
        ++emitted;
        return true;
    };
    Packet edge{reinterpret_cast<BYTE*>(boundary),480,0,0,9};
    assert(fractional.accept(Track::mic, {}, edge, 21, checkCut) == Status::ok);
    edge.position = 480;
    edge.qpc100ns += 100000;
    assert(fractional.accept(Track::mic, {}, edge, 21, checkCut) == Status::ok);
    assert(emitted == 1);

    auto fault = [&](Status expected) {
        auto before = Fake::closes[1];
        assert(capture.start(&id, &id, {}) == Status::ok);
        assert(capture.poll(discard, 20000) == expected);
        assert(Fake::closes[1] == before + 1 && capture.poll(discard) == Status::invalid);
    };
    Fake::error = classify(E_ACCESSDENIED);
    fault(Status::permission);
    Fake::error = classify(AUDCLNT_E_DEVICE_INVALIDATED);
    fault(Status::lost);
    Fake::error = Status::ok;
    Fake::jump = true;
    fault(Status::discontinuity);
    Fake::jump = false;
    Fake::flags = AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY;
    fault(Status::discontinuity);
    Fake::flags = AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR;
    fault(Status::discontinuity);
    Fake::flags = 0;
    Fake::frames = 12001;
    fault(Status::overflow);
    Fake::frames = 480;
    auto blocked = [](Track, Us, const int16_t*, unsigned) { return false; };
    assert(capture.start(&id, &id, {}) == Status::ok);
    int before = Fake::releases;
    assert(capture.poll(blocked, 20000) == Status::overflow && Fake::releases == before + 2);
    puts("Audio selection, F1, drift, impulse and faults passed.");
}
