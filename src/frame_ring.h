#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <cstddef>
// Independent of swapchain index: ImGui increments its buffers in render-call
// order. Never reuse either side's per-frame resources before its own fence.
namespace frame_ring {
constexpr std::size_t max_slots=8;
class Ring {
    std::array<std::uint64_t,max_slots> fence_{};
    std::size_t count_=0, next_=0;
public:
    bool configure(std::size_t n) {
        if(n<2||n>max_slots)return false;
        count_=n;next_=0;fence_={};return true;
    }
    std::size_t slot() const { return next_; }
    bool ready(std::uint64_t completed) const {
        return count_ && completed!=std::numeric_limits<std::uint64_t>::max() &&
               fence_[next_]<=completed;
    }
    bool submitted(std::uint64_t value) {
        if(!count_ || !value || value==std::numeric_limits<std::uint64_t>::max())return false;
        fence_[next_]=value;next_=(next_+1)%count_;return true;
    }
    std::uint64_t last() const {
        std::uint64_t maximum=0;
        for(auto v:fence_)if(v>maximum)maximum=v;
        return maximum;
    }
};
}
