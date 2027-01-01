// The SSX 3 module's own heap (games/ssx3/port/core/sys_alloc.h), as it is outside Windows.
#include "core/sys_alloc.h"
#include "test_framework.h"

#include <cstdint>
#include <cstring>

SSX_TEST(TheModulesHeapGivesMemoryLikeMalloc) {
  void* blocks[5] = {};
  for (size_t i = 0; i < 5; ++i) {
    blocks[i] = port::sys_malloc(i * 7);
    CHECK(blocks[i] != nullptr);
    CHECK(reinterpret_cast<uintptr_t>(blocks[i]) % 16 == 0);
    std::memset(blocks[i], static_cast<int>(i), i * 7);
  }
  // Freed from the middle, the end and the start of what it keeps.
  for (const size_t i : {2, 4, 0}) port::sys_free(blocks[i]);
  CHECK(static_cast<unsigned char*>(blocks[3])[20] == 3);
  port::sys_free(blocks[1]);
  port::sys_free(blocks[3]);
  port::sys_free(nullptr);

  auto* const zeros = static_cast<unsigned char*>(port::sys_calloc(100, 10));
  CHECK(zeros != nullptr);
  bool clear = true;
  for (size_t i = 0; zeros && i < 1000; ++i) clear = clear && zeros[i] == 0;
  CHECK(clear);
  port::sys_free(zeros);
}

SSX_TEST(TheModulesHeapRefusesWhatCantBe) {
  CHECK(port::sys_malloc(SIZE_MAX) == nullptr);
  CHECK(port::sys_calloc(SIZE_MAX / 2, 3) == nullptr);
}
