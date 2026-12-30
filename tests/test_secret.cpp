// What is kept for this user of this machine alone (ssx/platform/secret.h).
#include "test_framework.h"

#include "ssx/platform/secret.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

using namespace ssx;

SSX_TEST(WhatIsProtectedComesBackWholeOrNotAtAll) {
  constexpr std::string_view kSaid = "https://example.invalid\nsecret-session";
  const std::vector<u8> plain(kSaid.begin(), kSaid.end());
  const auto kept = platform::Protect(plain);
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  CHECK(kept.has_value());
#endif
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

#if defined(__linux__) && !defined(__ANDROID__)
SSX_TEST(AKeyThatOthersCanReadIsReplaced) {
  namespace fs = std::filesystem;
  const std::vector<u8> plain{1, 2, 3};
  const auto before = platform::Protect(plain);
  CHECK(before.has_value());
  fs::path key;
  for (const auto& entry : fs::recursive_directory_iterator(std::getenv("XDG_DATA_HOME"))) {
    if (entry.path().filename() == "secret.key") key = entry.path();
  }
  CHECK(!key.empty());
  if (!before || key.empty()) return;
  const fs::perms own = fs::perms::owner_read | fs::perms::owner_write;
  CHECK(fs::status(key).permissions() == own);

  const auto worksAgain = [&] {
    CHECK(!platform::Unprotect(*before));
    const auto after = platform::Protect(plain);
    CHECK(after && platform::Unprotect(*after) == plain);
    CHECK(!platform::Unprotect(*before));
    CHECK(fs::status(key).permissions() == own);
  };
  fs::permissions(key, own | fs::perms::others_read);
  worksAgain();
  std::ofstream(key, std::ios::trunc).close();
  worksAgain();
}
#endif
