#pragma once

#include "ssx/core/types.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx {

// An element of an XML file: its name, attributes and the elements in it. Text between elements isn't kept, as none of
// our files put anything there.
struct XmlElement {
  std::string name;
  std::vector<std::pair<std::string, std::string>> attributes;
  std::vector<XmlElement> children;
  int line = 0;  // where it starts, for messages

  // The attribute's value, or null if there is none.
  const std::string* Attribute(std::string_view key) const;
};

// Reads the small part of XML that our own files need (UTF-8): elements, attributes, comments, the <?xml?> line, and the
// five named and the numbered entities. Document types are refused. False if the file is malformed, with what is wrong
// and the line in `error`.
bool ParseXml(std::string_view text, XmlElement& root, std::string& error);

// Text made safe to stand in an attribute.
std::string EscapeXml(std::string_view text);

}  // namespace ssx
