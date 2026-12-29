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

// A question to a server of ours, which may be told who asks.
struct HttpAsk {
  std::string method = "GET";
  std::string url;
  std::string json;     // the body; empty for none
  bool file = false;    // it isn't JSON but a file's bytes
  std::string session;  // sent as "Authorization: Bearer"; empty for nobody's
  std::string build;    // which build asks, letters and digits, sent as "X-Ssx-Build"; empty: not said
};
struct HttpAnswer {
  int status = 0;  // whatever it is, also a refusal
  std::string body;
};

// As HttpGet, but it never goes on to another address, so that nobody else is sent the session. True once the server
// answered, whatever it said.
bool HttpTalk(const HttpAsk& ask, const HttpRules& rules, HttpAnswer& answer, std::string& error);

}  // namespace ssx::platform
