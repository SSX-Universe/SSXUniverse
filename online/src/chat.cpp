#include "ssx/online/chat.h"

#include "chat_words.h"
#include "ssx/net/session.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace ssx::online {
namespace {

constexpr char kAnyLetter = '*';  // "f*ck"
constexpr char kILetter = '1';    // an i or an l

// A letter as it is meant: a to z, or one of the two above.
struct Letter {
  char is = 0;
  bool sure = false;  // a letter, not a sign or a digit in place of one
  size_t from = 0, to = 0;  // where it is in the text
};
using Word = std::vector<Letter>;

u32 ReadCode(std::string_view text, size_t& at) {  // of valid UTF-8
  const u8 lead = static_cast<u8>(text[at++]);
  const int more = lead < 0xC0 ? 0 : lead < 0xE0 ? 1 : lead < 0xF0 ? 2 : 3;
  u32 code = more ? lead & (0x3Fu >> more) : lead;
  for (int i = 0; i < more && at < text.size(); ++i) code = code << 6 | (static_cast<u8>(text[at++]) & 0x3Fu);
  return code;
}

struct Range {
  u32 first;
  std::string_view letters;  // what each looks like, a space for none
};
// Letters with accents and those of other alphabets that pass for ours.
constexpr std::array kAlike = {
    Range{0xC0, "aaaaaaaceeeeiiiidnooooo ouuuuy saaaaaaaceeeeiiiidnooooo ouuuuy y"},
    Range{0x100, "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkkllllllllllnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs"},
    Range{0x391, "ab  ezh ik mn o p  ty x"},
    Range{0x3B1, "ab  e n ik uv o p  tu x w"},
    Range{0x410, "a b  e    k mho pcty x"},
    Range{0x430, "a b  e    k mho pcty x"},
    Range{0x450, "ee  esiij"},
};

Letter Read(u32 c) {
  const auto plain = [](u32 n) { return Letter{static_cast<char>('a' + n), true}; };
  if (c >= 'a' && c <= 'z') return plain(c - 'a');
  if (c >= 'A' && c <= 'Z') return plain(c - 'A');
  if (c >= 0xFF21 && c <= 0xFF3A) return plain(c - 0xFF21);
  if (c >= 0xFF41 && c <= 0xFF5A) return plain(c - 0xFF41);
  if (c >= 0x24B6 && c <= 0x24E9) return plain((c - 0x24B6) % 26);
  if (c >= 0x1D400 && c <= 0x1D6A3) return plain((c - 0x1D400) % 26);  // mathematical ones, in many styles
  if (c >= 0x1F1E6 && c <= 0x1F1FF) return plain(c - 0x1F1E6);
  if (c >= 0xFF10 && c <= 0xFF19) c = c - 0xFF10 + '0';
  switch (c) {
    case '0': return {'o'};
    case '1': case '!': case '|': case 0xA1: return {kILetter};
    case '3': case 0x20AC: return {'e'};
    case '4': case '@': return {'a'};
    case '5': case '$': return {'s'};
    case '6': case '9': return {'g'};
    case '7': case '+': return {'t'};
    case '8': return {'b'};
    case '*': case '#': return {kAnyLetter};
    default: break;
  }
  for (const Range& r : kAlike) {
    if (c >= r.first && c - r.first < r.letters.size() && r.letters[c - r.first] != ' ') return {r.letters[c - r.first], true};
  }
  return {};
}

bool Same(char wanted, char is) { return is == wanted || is == kAnyLetter || (is == kILetter && (wanted == 'i' || wanted == 'l')); }

// How many letters of `word` from `at` on are the hidden word, each of its letters said any number of times; 0 if they aren't.
size_t Match(const Word& word, size_t at, std::string_view hidden) {
  size_t i = at, open = 0;
  for (size_t k = 0; k < hidden.size(); ++k) {
    const char wanted = static_cast<char>((hidden[k] - 'a' + 13) % 26 + 'a');
    if (i >= word.size() || !Same(wanted, word[i].is) || (k == 0 && word[i].is == kAnyLetter)) return 0;
    open += word[i++].is == kAnyLetter;
    if (k + 1 < hidden.size() && hidden[k + 1] == hidden[k]) continue;
    while (i < word.size() && word[i].is != kAnyLetter && word[i].is != kILetter && word[i].is == wanted) ++i;
  }
  return open * 2 <= hidden.size() ? i - at : 0;
}

bool Is(const Word& word, std::string_view hidden, bool ends) {
  const size_t n = Match(word, 0, hidden);
  if (n == 0) return false;
  if (n == word.size()) return true;
  return ends && (word.back().is == 's' || word.back().is == 'z') && (n + 1 == word.size() || (n + 2 == word.size() && word[n].is == 'e'));
}

bool Bad(const Word& word) {
  if (std::none_of(word.begin(), word.end(), [](const Letter& l) { return l.sure; })) return false;  // a number
  if (std::any_of(std::begin(words::kFine), std::end(words::kFine), [&](std::string_view w) { return Is(word, w, false); })) return false;
  for (const std::string_view w : words::kAnywhere) {
    for (size_t at = 0; at < word.size(); ++at) {
      if (Match(word, at, w)) return true;
    }
  }
  return std::any_of(std::begin(words::kWhole), std::end(words::kWhole), [&](std::string_view w) { return Is(word, w, true); });
}

// Without the signs around it, which are most likely just that: "what!"
Word Bare(Word word) {
  while (!word.empty() && !word.back().sure) word.pop_back();
  word.erase(word.begin(), std::find_if(word.begin(), word.end(), [](const Letter& l) { return l.sure; }));
  return word;
}

struct Masks {
  std::vector<bool> hidden;  // by byte
  void Hide(size_t from, size_t to) { std::fill(hidden.begin() + static_cast<std::ptrdiff_t>(from), hidden.begin() + static_cast<std::ptrdiff_t>(to), true); }
  void Hide(const Word& w) { Hide(w.front().from, w.back().to); }
};

void HideWords(std::string_view text, Masks& masks) {
  std::vector<Word> words;
  std::vector<bool> spaced;  // whether there is more than a sign or two before it
  bool space = true, inside = false;
  for (size_t at = 0; at < text.size();) {
    const size_t from = at;
    const u32 code = ReadCode(text, at);
    Letter l = Read(code);
    if (!l.is) {
      inside = false;
      space = space || !(code < 0x80 && std::string_view(".-_/'`~:=\\").find(static_cast<char>(code)) != std::string_view::npos);
      continue;
    }
    if (!inside) words.emplace_back(), spaced.push_back(space);
    inside = true, space = false;
    l.from = from, l.to = at;
    words.back().push_back(l);
  }
  const auto bad = [&](const Word& w) { return Bad(w) || Bad(Bare(w)); };
  for (size_t i = 0; i < words.size(); ++i) {
    if (bad(words[i])) masks.Hide(words[i]);
    // Letters one by one, with whatever between them.
    if (words[i].size() == 1 && (i == 0 || words[i - 1].size() != 1)) {
      Word all;
      for (size_t k = i; k < words.size() && words[k].size() == 1; ++k) all.push_back(words[k][0]);
      if (all.size() > 2 && bad(all)) masks.Hide(all);
    }
    // Pieces with a sign between them, and two pieces that are one word together.
    if (i > 0 && !spaced[i] && (i == 1 || spaced[i - 1])) {
      Word all = words[i - 1];
      for (size_t k = i; k < words.size() && !spaced[k]; ++k) all.insert(all.end(), words[k].begin(), words[k].end());
      if (bad(all)) masks.Hide(all);
    }
    if (i + 1 < words.size() && words[i].front().sure) {
      Word both = words[i];
      both.insert(both.end(), words[i + 1].begin(), words[i + 1].end());
      if (std::any_of(std::begin(words::kAnywhere), std::end(words::kAnywhere), [&](std::string_view w) { return Is(both, w, true); })) masks.Hide(both);
    }
    for (std::string_view phrase : words::kPhrases) {
      size_t k = i;
      bool all = true;
      while (all && !phrase.empty()) {
        const size_t end = std::min(phrase.find(' '), phrase.size());
        all = k < words.size() && (Is(words[k], phrase.substr(0, end), false) || Is(Bare(words[k]), phrase.substr(0, end), false));
        phrase.remove_prefix(std::min(end + 1, phrase.size()));
        ++k;
      }
      if (all) masks.Hide(words[i].front().from, words[k - 1].back().to);
    }
  }
}

bool Digit(char c) { return c >= '0' && c <= '9'; }
bool Plain(char c) { return Digit(c) || (c >= 'a' && c <= 'z') || c == '-'; }

// Whether what stands between two spaces leads somewhere: a web or mail address, or one of a machine.
bool Leads(std::string_view piece) {
  std::string s(piece);
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  if (s.find("://") != std::string::npos || s.find("www.") != std::string::npos) return true;
  if (const size_t at = s.find('@'); at != std::string::npos && at > 0 && s.find('.', at + 2) != std::string::npos && s.find('.', at) + 1 < s.size()) return true;
  constexpr std::string_view kEnds[] = {"com", "net", "org", "gg", "io", "tv", "ru", "xyz", "info", "link", "app", "dev", "uk", "de", "fr", "eu", "cc", "biz", "online", "site", "club", "live", "store", "shop"};
  constexpr std::string_view kWithMore[] = {"me", "ly", "be", "co", "to", "it", "us", "is", "gl", "sh", "ai", "im"};  // words as well: only with a slash
  for (size_t dot = s.find('.'); dot != std::string::npos; dot = s.find('.', dot + 1)) {
    if (dot == 0 || !Plain(s[dot - 1])) continue;
    size_t end = dot + 1;
    while (end < s.size() && Plain(s[end])) ++end;
    const std::string_view name = std::string_view(s).substr(dot + 1, end - dot - 1);
    if (std::find(std::begin(kEnds), std::end(kEnds), name) != std::end(kEnds)) return true;
    if (end < s.size() && s[end] == '/' && std::find(std::begin(kWithMore), std::end(kWithMore), name) != std::end(kWithMore)) return true;
  }
  // Four numbers with dots between them.
  for (size_t i = 0; i < s.size(); ++i) {
    if (!Digit(s[i]) || (i > 0 && (Digit(s[i - 1]) || s[i - 1] == '.'))) continue;
    size_t k = i, parts = 0;
    while (k < s.size() && Digit(s[k])) {
      const size_t from = k;
      while (k < s.size() && Digit(s[k])) ++k;
      if (k - from > 3) break;
      ++parts;
      if (parts == 4 || k >= s.size() || s[k] != '.') break;
      ++k;
    }
    if (parts == 4) return true;
  }
  return false;
}

void HideAddresses(std::string_view text, Masks& masks) {
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(' ', at), text.size());
    if (Leads(text.substr(at, end - at))) masks.Hide(at, end);
    at = end + 1;
  }
  // Phone numbers: more digits in a row than points have, with what is written between them. Commas are for points, and several
  // short numbers that all end in 0 are spins, such as 540 720 900.
  constexpr size_t kMostDigits = 8;
  for (size_t at = 0; at < text.size(); ++at) {
    if (!Digit(text[at])) continue;
    size_t last = at, digits = 0, k = at;
    size_t group = 0;
    bool spins = true;
    for (; k < text.size() && (Digit(text[k]) || std::string_view(" -./()").find(text[k]) != std::string_view::npos); ++k) {
      group = Digit(text[k]) ? group + 1 : 0;
      if (!group) continue;
      last = k, ++digits;
      spins = spins && group <= 4 && (text[k] == '0' || (k + 1 < text.size() && Digit(text[k + 1])));
    }
    if (digits > kMostDigits && !spins) masks.Hide(at, last + 1);
    at = k;
  }
}

}  // namespace

std::string FilterChat(std::string_view said) {
  std::string text;
  const std::string clean = net::CleanText(said, kChatMaxBytes);
  for (size_t at = 0; at < clean.size();) {
    const size_t from = at;
    const u32 code = ReadCode(clean, at);
    if (code >= 0x300 && code < 0x370) continue;  // marks over the letter before, of which there can be any number
    if (code == ' ' && !text.empty() && text.back() == ' ') continue;
    text.append(clean, from, at - from);
  }
  Masks masks{std::vector<bool>(text.size())};
  HideWords(text, masks);
  HideAddresses(text, masks);
  std::string out;
  for (size_t at = 0; at < text.size();) {
    const size_t from = at;
    ReadCode(text, at);
    if (masks.hidden[from]) out += '*';
    else out.append(text, from, at - from);
  }
  return out;
}

}  // namespace ssx::online
