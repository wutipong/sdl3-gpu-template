
#ifndef FRAME_TIME_HISTORY_HPP
#define FRAME_TIME_HISTORY_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>

template <std::size_t Capacity = 120>
struct FrameTimeHistory
{
    std::array<float, Capacity> samples {};
    std::size_t offset = 0;

    void push(float ms)
    {
        samples[offset] = ms;
        offset = (offset + 1) % Capacity;
    }

    float average() const
    {
        float sum = std::accumulate(samples.begin(), samples.end(), 0.0f);
        return sum / static_cast<float>(Capacity);
    }

    float max_sample() const { return *std::max_element(samples.begin(), samples.end()); }
};

#endif // FRAME_TIME_HISTORY_HPP