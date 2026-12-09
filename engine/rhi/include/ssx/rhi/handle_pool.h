#pragma once

#include "ssx/core/types.h"

#include <utility>
#include <vector>

namespace ssx::rhi {

// Slot pool that hands out generation-checked handles. Backends use it to
// store their per-resource state. T must be default constructible.
template <class T, class H>
class HandlePool {
public:
  H Create(T value) {
    u32 index;
    if (!free_.empty()) {
      index = free_.back();
      free_.pop_back();
    } else {
      index = static_cast<u32>(slots_.size());
      slots_.emplace_back();
    }
    Slot& slot = slots_[index];
    slot.value = std::move(value);
    slot.alive = true;
    ++liveCount_;
    return H{index, slot.generation};
  }

  T* Get(H handle) {
    if (!handle.IsValid() || handle.index >= slots_.size()) return nullptr;
    Slot& slot = slots_[handle.index];
    if (!slot.alive || slot.generation != handle.generation) return nullptr;
    return &slot.value;
  }

  // Returns the stored value through `out` (if non-null). False if the handle was stale.
  bool Destroy(H handle, T* out = nullptr) {
    T* value = Get(handle);
    if (!value) return false;
    if (out) *out = std::move(*value);
    Slot& slot = slots_[handle.index];
    slot.value = T{};
    slot.alive = false;
    ++slot.generation;
    if (slot.generation == 0) slot.generation = 1;
    free_.push_back(handle.index);
    --liveCount_;
    return true;
  }

  size_t LiveCount() const { return liveCount_; }

  template <class F>
  void ForEachLive(F&& fn) {
    for (Slot& slot : slots_) {
      if (slot.alive) fn(slot.value);
    }
  }

private:
  struct Slot {
    T value{};
    u32 generation = 1;
    bool alive = false;
  };

  std::vector<Slot> slots_;
  std::vector<u32> free_;
  size_t liveCount_ = 0;
};

}  // namespace ssx::rhi
