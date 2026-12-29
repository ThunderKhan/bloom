#include "markers.h"
#include <cassert>

int main() {
    for (const int shift : {-800001, -800000, 0, 800000, 800001}) {
        Markers display, tone;
        for (int i = 1; i <= 6; ++i) {
            int64_t t = i * 50000000;
            display.observe(t-1, false);
            tone.observe(t+shift-1, false);
            display.observe(t, true);
            tone.observe(t+shift, true);
            tone.observe(t+shift+1, false);
            tone.observe(t+shift+2, true);
        }
        assert(display.worstOffset(tone) == std::abs(shift));
        tone.edges.pop_back();
        try { display.worstOffset(tone); return 1; }
        catch (const std::runtime_error&) {}
    }
}
