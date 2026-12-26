#include "test_framework.h"

#include "ssx/core/xml.h"

#include <string>

using namespace ssx;

SSX_TEST(XmlIsRead) {
  XmlElement root;
  std::string error;
  CHECK(ParseXml("\xEF\xBB\xBF<?xml version=\"1.0\"?>\n<!-- <no> -->\n<a one = \"1 &amp; &#x41;&#233;\" two='\"'>\n words <b/>\n<b x=''><c></c></b >\n</a>\n<!-- end -->\n", root, error));
  CHECK_EQ(root.name, std::string("a"));
  CHECK_EQ(root.line, 3);
  CHECK_EQ(*root.Attribute("one"), std::string("1 & A\xC3\xA9"));
  CHECK_EQ(*root.Attribute("two"), std::string("\""));
  CHECK(root.Attribute("three") == nullptr);
  CHECK_EQ(root.children.size(), size_t(2));
  CHECK_EQ(root.children[1].line, 5);
  CHECK(root.children[1].children.size() == 1 && root.children[1].children[0].name == "c");

  const std::string odd = "a<b>&\"'c";
  CHECK(ParseXml("<a v=\"" + EscapeXml(odd) + "\"/>", root, error) && *root.Attribute("v") == odd);
}

SSX_TEST(DamagedXmlIsRefusedWithItsLine) {
  XmlElement root;
  std::string error;
  for (const char* bad : {"", "words", "<a>", "<a", "<a b>", "<a b=c/>", "<a b='1' b='2'/>", "<a b='1'c='2'/>", "<a></b>", "<a/><b/>", "<a b='&nope;'/>", "<a b='&#0;'/>",
                          "<a b='&'/>", "<a b='<'/>", "<!DOCTYPE a><a/>", "<!-- <a/>", "<a/>words"}) {
    CHECK(!ParseXml(bad, root, error) && !error.empty());
  }
  CHECK(!ParseXml("<a>\n<b>\n</a>", root, error));
  CHECK(error.starts_with("line 3:"));
  std::string deep;
  for (int i = 0; i < 100000; ++i) deep += "<a>";
  CHECK(!ParseXml(deep, root, error));
  // Cut short anywhere, it is refused and nothing worse.
  const std::string whole = "<?xml version='1.0'?><a b='&#65;'><!-- c --><d e=\"f\"/></a>";
  for (size_t n = 0; n < whole.size(); ++n) CHECK(!ParseXml(std::string_view(whole).substr(0, n), root, error));
  CHECK(ParseXml(whole, root, error));
}
