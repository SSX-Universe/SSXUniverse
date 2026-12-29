#pragma once

#include "ssx/core/types.h"

#include <atomic>
#include <functional>
#include <string>

namespace ssx::platform {

struct HttpRules {
  u64 most = 0;                            // more bytes than this are refused
  bool thisMachine = false;                // also plain http, but only from 127.0.0.1 (testing)
  const std::atomic<bool>* stop = nullptr;  // gives up once it is set
};

// Fetches a page over https with the system's own client, and hands it over piece by piece; false from `take` stops it. It blocks:
// never call it on the UI thread. False with what went wrong. It sends nothing about the player, no cookies and no sign-in, and
// never goes on from https to http.
bool HttpGet(const std::string& url, const HttpRules& rules, const std::function<bool(const void*, size_t)>& take, std::string& error);

}  // namespace ssx::platform
