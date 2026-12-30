// What is kept for this user of this machine alone (ssx/platform/secret.h).
#include "test_framework.h"

#include "ssx/platform/secret.h"

#include <algorithm>
#include <string_view>
#include <vector>

using namespace ssx;

SSX_TEST(WhatIsProtectedComesBackWholeOrNotAtAll) {
  constexpr std::string_view kSaid = "https://example.invalid\nsecret-session";
  const std::vector<u8> plain(kSaid.begin(), kSaid.end());
  const auto kept = platform::Protect(plain);
  if (!kept) return;  // not on this system yet
  CHECK(std::search(kept->begin(), kept->end(), plain.begin(), plain.end()) == kept->end());
  CHECK(platform::Unprotect(*kept) == plain);
  const auto again = platform::Protect(plain);
  CHECK(again && *again != *kept);  // nobody sees that it is the same
  CHECK(again && platform::Unprotect(*again) == plain);

  std::vector<u8> changed = *kept;
  if (!changed.empty()) changed.back() ^= 1;
  CHECK(!platform::Unprotect(changed));
  CHECK(!platform::Unprotect(std::span(*kept).first(kept->size() - 1)));
  CHECK(!platform::Unprotect(std::span(*kept).first(4)));
  CHECK(!platform::Unprotect({}));
  CHECK(!platform::Unprotect(plain));
}
