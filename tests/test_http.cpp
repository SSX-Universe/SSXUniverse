// Web requests (ssx/platform/http.h), against a page of our own on this machine: nothing here leaves it.
#include "test_framework.h"

#include "ssx/platform/browser_answer.h"
#include "ssx/platform/http.h"

#include <atomic>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

using namespace ssx;

namespace {

// Has a page of 1000 letters at "/?page", and nothing anywhere else.
struct OnePage {
  std::unique_ptr<platform::BrowserAnswer> server = platform::BrowserAnswer::Open();
  std::atomic<bool> stop{false};
  std::thread thread;

  OnePage() {
    if (!server) return;
    thread = std::thread([this] {
      while (!stop) server->Wait(1.0, stop, [](std::string_view query) { return query == "page" ? std::optional(std::string(1000, 'a')) : std::nullopt; });
    });
  }
  ~OnePage() {
    stop = true;
    if (thread.joinable()) thread.join();
  }
  std::string At(const std::string& rest) const { return std::format("http://127.0.0.1:{}/{}", server ? server->Port() : 0, rest); }
};

bool Get(const std::string& url, const platform::HttpRules& rules, std::string& page, std::string& error) {
  page.clear(), error.clear();
  return platform::HttpGet(url, rules, [&](const void* data, size_t size) { return page.append(static_cast<const char*>(data), size), true; }, error);
}

}  // namespace

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))  // where there are web requests yet
SSX_TEST(PagesAreFetchedWithinTheRules) {
  const OnePage s;
  std::string page, error;
  CHECK(Get(s.At("?page"), {.most = 1000, .thisMachine = true}, page, error));
  CHECK_EQ(page, std::string(1000, 'a'));
  CHECK(!Get(s.At("?page"), {.most = 999, .thisMachine = true}, page, error));
  CHECK_EQ(error, std::string("It is bigger than it should be"));
  CHECK(!Get(s.At("?other"), {.most = 1000, .thisMachine = true}, page, error));
  CHECK_EQ(error, std::string("The server answered 404"));
  CHECK(page.empty());
  CHECK(!platform::HttpGet(s.At("?page"), {.most = 1000, .thisMachine = true}, [](const void*, size_t) { return false; }, error));
  CHECK_EQ(error, std::string("It couldn't be written"));
  const std::atomic<bool> stop{true};
  CHECK(!Get(s.At("?page"), {.most = 1000, .thisMachine = true, .stop = &stop}, page, error));
  CHECK_EQ(error, std::string("Stopped"));
}

SSX_TEST(WhatIsThrownWhileFetchingArrives) {
  const OnePage s;
  std::string error;
  bool caught = false;
  try {
    platform::HttpGet(s.At("?page"), {.most = 1000, .thisMachine = true}, [](const void*, size_t) -> bool { throw std::runtime_error("full"); }, error);
  } catch (const std::runtime_error&) {
    caught = true;
  }
  CHECK(caught);
}

SSX_TEST(OnlyHttpsIsAskedOutsideTests) {
  const OnePage s;
  std::string page, error;
  CHECK(!Get(s.At("?page"), {.most = 1000}, page, error));
  CHECK(!error.empty() && page.empty());
  for (const char* other : {"http://localhost:1/", "http://127.0.0.1.example.invalid/", "http://127.0.0.1@example.invalid/", "ftp://127.0.0.1/", "file:///etc/hostname", "nothing", ""}) {
    CHECK(!Get(other, {.most = 1000, .thisMachine = true}, page, error));
    CHECK(!error.empty() && page.empty());
  }
}

SSX_TEST(AServersRefusalIsAnAnswer) {
  const OnePage s;
  platform::HttpAnswer answer;
  std::string error;
  CHECK(platform::HttpTalk({.url = s.At("?page"), .session = "a-session", .build = "abc123"}, {.most = 1000, .thisMachine = true}, answer, error));
  CHECK(answer.status == 200 && answer.body.size() == 1000);
  CHECK(platform::HttpTalk({.url = s.At("?other")}, {.most = 1000, .thisMachine = true}, answer, error));
  CHECK(answer.status == 404 && answer.body == "Not here");
  // Neither may bring a header of its own along.
  CHECK(!platform::HttpTalk({.url = s.At("?page"), .session = "a\r\nX-Other: b"}, {.most = 1000, .thisMachine = true}, answer, error));
  CHECK(!platform::HttpTalk({.url = s.At("?page"), .build = "a\r\nX-Other: b"}, {.most = 1000, .thisMachine = true}, answer, error));
}
#endif
