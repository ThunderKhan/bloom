#pragma once
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <vector>

// Compare only QPC epoch timestamps, in 100 ns units. Never fit a stream
// to the first flash: that would erase constant latency.
struct Markers {
    std::vector<int64_t> edges;
    bool armed = false;

    void observe(int64_t time, bool bright) {
        if (!bright) armed = true;
        if (bright && armed) {
            armed = false;
            if (edges.empty() || time - edges.back() > 20000000) edges.push_back(time);
        }
    }

    int64_t worstOffset(const Markers& other) const {
        if (edges.size() != 6 || other.edges.size() != 6)
            throw std::runtime_error("Expected six pulses per source");
        int64_t worst = 0;
        for (size_t i = 0; i < edges.size(); ++i) {
            if (i && std::abs(edges[i] - edges[i-1] - 50000000) > 1600000)
                throw std::runtime_error("Unstable stimulus intervals");
            auto offset = std::abs(edges[i] - other.edges[i]);
            if (offset > worst) worst = offset;
        }
        return worst;
    }
};
