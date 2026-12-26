#include "ssx/core/xml.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace ssx {
namespace {

// Deeper than any file of ours; it keeps a made-up one from using up the stack.
constexpr int kMaxDepth = 32;

class Reader {
public:
  explicit Reader(std::string_view text) : text_(text) {}

  bool Read(XmlElement& root, std::string& error) {
    if (text_.starts_with("\xEF\xBB\xBF")) at_ = 3;  // a byte order mark, as Notepad may write
    const bool ok = SkipToMarkup(false) && (At("<") || Fail("there is no element")) && Element(root, 0) && SkipToMarkup(false) &&
                    (at_ == text_.size() || Fail("something follows the last element"));
    if (!ok) error = std::format("line {}: {}", Line(), message_);
    return ok;
  }

private:
  bool At(std::string_view s) const { return text_.substr(at_).starts_with(s); }
  bool Take(std::string_view s) {
    if (!At(s)) return false;
    at_ += s.size();
    return true;
  }
  bool Fail(const char* message) {
    message_ = message;
    return false;
  }
  int Line() {
    // Counted on from the last time, so that asking for every element stays cheap.
    line_ += static_cast<int>(std::count(text_.begin() + static_cast<std::ptrdiff_t>(counted_), text_.begin() + static_cast<std::ptrdiff_t>(at_), '\n'));
    counted_ = at_;
    return line_;
  }
  static bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
  static bool IsName(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':' ||
           static_cast<unsigned char>(c) >= 0x80;
  }
  void SkipSpace() {
    while (at_ < text_.size() && IsSpace(text_[at_])) ++at_;
  }
  bool SkipPast(std::string_view end, const char* message) {
    const size_t found = text_.find(end, at_);
    if (found == std::string_view::npos) return Fail(message);
    at_ = found + end.size();
    return true;
  }

  // On to the next element's tag, over comments, processing instructions and, inside an element, text.
  bool SkipToMarkup(bool inside) {
    for (;;) {
      SkipSpace();
      if (Take("<!--")) {
        if (!SkipPast("-->", "a comment has no end")) return false;
      } else if (Take("<?")) {
        if (!SkipPast("?>", "a <? has no end")) return false;
      } else if (At("<!")) {
        return Fail("only elements and comments are read");
      } else if (at_ == text_.size() || At("<")) {
        return true;
      } else if (inside) {
        at_ = std::min(text_.find('<', at_), text_.size());
      } else {
        return Fail("there is text outside the elements");
      }
    }
  }

  bool Name(std::string& out) {
    const size_t start = at_;
    while (at_ < text_.size() && IsName(text_[at_])) ++at_;
    out = text_.substr(start, at_ - start);
    return !out.empty() || Fail("a name is missing");
  }

  static void AppendUtf8(u32 c, std::string& out) {
    if (c < 0x80) {
      out += static_cast<char>(c);
    } else if (c < 0x800) {
      out += {static_cast<char>(0xC0 | (c >> 6)), static_cast<char>(0x80 | (c & 0x3F))};
    } else if (c < 0x10000) {
      out += {static_cast<char>(0xE0 | (c >> 12)), static_cast<char>(0x80 | ((c >> 6) & 0x3F)), static_cast<char>(0x80 | (c & 0x3F))};
    } else {
      out += {static_cast<char>(0xF0 | (c >> 18)), static_cast<char>(0x80 | ((c >> 12) & 0x3F)), static_cast<char>(0x80 | ((c >> 6) & 0x3F)),
              static_cast<char>(0x80 | (c & 0x3F))};
    }
  }

  bool Entity(std::string& out) {
    const size_t end = text_.find(';', at_);
    if (end == std::string_view::npos || end - at_ > 12) return Fail("an & has no ; (write &amp; for the character itself)");
    std::string_view name = text_.substr(at_, end - at_);
    at_ = end + 1;
    constexpr std::pair<std::string_view, char> kNamed[] = {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}};
    for (const auto& [key, c] : kNamed) {
      if (name == key) {
        out += c;
        return true;
      }
    }
    if (!name.starts_with('#')) return Fail("an unknown & name");
    name.remove_prefix(1);
    const int base = name.starts_with('x') ? 16 : 10;
    if (base == 16) name.remove_prefix(1);
    u32 c = 0;
    const auto [stop, error] = std::from_chars(name.data(), name.data() + name.size(), c, base);
    if (error != std::errc{} || stop != name.data() + name.size() || c == 0 || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000)) return Fail("an unusable & number");
    AppendUtf8(c, out);
    return true;
  }

  bool Value(std::string& out) {
    if (!At("\"") && !At("'")) return Fail("an attribute's value isn't in quotes");
    const char quote = text_[at_++];
    while (at_ < text_.size() && text_[at_] != quote) {
      const char c = text_[at_];
      if (c == '<') return Fail("a quote isn't closed");
      ++at_;
      if (c != '&') out += IsSpace(c) ? ' ' : c;
      else if (!Entity(out)) return false;
    }
    return at_ < text_.size() ? (++at_, true) : Fail("a quote isn't closed");
  }

  bool Element(XmlElement& out, int depth) {
    if (depth >= kMaxDepth) return Fail("elements are too deep in each other");
    out.line = Line();
    ++at_;  // the <
    if (!Name(out.name)) return false;
    for (;;) {
      const size_t before = at_;
      SkipSpace();
      if (Take("/>")) return true;
      if (Take(">")) break;
      if (at_ == before) return Fail("a tag isn't closed");
      std::pair<std::string, std::string> attribute;
      if (!Name(attribute.first)) return false;
      SkipSpace();
      if (!Take("=")) return Fail("an attribute has no =");
      SkipSpace();
      if (!Value(attribute.second)) return false;
      if (out.Attribute(attribute.first)) return Fail("an attribute is there twice");
      out.attributes.push_back(std::move(attribute));
    }
    for (;;) {
      if (!SkipToMarkup(true)) return false;
      if (at_ == text_.size()) return Fail("an element has no end");
      if (Take("</")) {
        std::string ended;
        if (!Name(ended)) return false;
        SkipSpace();
        return (ended == out.name && Take(">")) || Fail("an end tag doesn't fit its element");
      }
      if (!Element(out.children.emplace_back(), depth + 1)) return false;
    }
  }

  std::string_view text_;
  size_t at_ = 0, counted_ = 0;
  int line_ = 1;
  const char* message_ = "";
};

}  // namespace

const std::string* XmlElement::Attribute(std::string_view key) const {
  for (const auto& [name, value] : attributes) {
    if (name == key) return &value;
  }
  return nullptr;
}

bool ParseXml(std::string_view text, XmlElement& root, std::string& error) {
  root = {};
  return Reader(text).Read(root, error);
}

std::string EscapeXml(std::string_view text) {
  std::string out;
  for (const char c : text) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default: out += c;
    }
  }
  return out;
}

}  // namespace ssx
