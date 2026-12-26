#pragma once

// Work in pieces that don't depend on each other, shared out over the machine's threads while a course loads. Returns once
// all of it is done. The pieces must not touch anything they share, and what they find is put in order by the caller, so
// that it is the same on every machine.
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace ssx::online::ssx3 {

template <class Work>
void AtOnce(size_t pieces, const Work& work) {
  std::atomic<size_t> next = 0;
  const auto some = [&] {
    for (size_t i = next++; i < pieces; i = next++) work(i);
  };
  std::vector<std::thread> others;
  const size_t threads = std::min<size_t>(std::max(std::thread::hardware_concurrency(), 1u), pieces);
  for (size_t i = 1; i < threads; ++i) others.emplace_back(some);
  some();
  for (std::thread& other : others) other.join();
}

}  // namespace ssx::online::ssx3
