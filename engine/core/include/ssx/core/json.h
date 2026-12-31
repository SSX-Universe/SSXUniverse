#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx {

struct JsonValue {
  enum class Type { Null, Bool, Number, String, Array, Object };
  Type type = Type::Null;
  bool boolean = false;
  double number = 0.0;
  std::string text;                                        // UTF-8, as it is in the file: it may hold anything
  std::vector<JsonValue> items;                            // of an array
  std::vector<std::pair<std::string, JsonValue>> members;  // of an object, in the order of the file

  JsonValue() = default;  // said here, as clang otherwise looks for it before the type is complete

  // A member by name, or null. Of two with the same name, the last.
  const JsonValue* Find(std::string_view name) const;
  // A member that is a string, or null.
  const std::string* Text(std::string_view name) const;
};

// Reads JSON as people write it by hand: a byte-order mark and a comma after the last item are let through. False for anything
// else that isn't JSON, with the line and what is wrong there in `error`. Fit for files from strangers.
bool ParseJson(std::string_view text, JsonValue& out, std::string& error);

// A text as JSON has it, with its quotes. Line ends stay; other control characters become spaces.
std::string JsonQuoted(std::string_view text);

}  // namespace ssx
