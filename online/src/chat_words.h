// The words that FilterChat takes out. Written with each letter 13 further along the alphabet (rot13), so that nobody has to
// read them who only looks through the sources; every tool for text can turn them back. Lower case letters only.
#pragma once

#include <string_view>

namespace ssx::online::words {

// Also inside of longer words.
inline constexpr std::string_view kAnywhere[] = {
    "shpx", "shx", "sipx", "cuhpx", "sphx", "fuvg", "phag", "avttre", "avttn", "avtte", "snttbg", "ovgpu", "ovngpu",
    "fyhg", "juber", "wvmm", "cbea", "qvyqb", "oybjwbo", "unaqwbo", "zbgureshpx", "nffubyr", "nefrubyr", "jrgonpx",
    "pbpxfhpx", "qvpxurnq", "fuvgurnq", "ohxxnxr", "uragnv", "uherafbua", "nefpuybpu",
};
// Only as a word of their own, or with an s or es at the end: parts of harmless words.
inline constexpr std::string_view kWhole[] = {
    "nff", "nefr", "pbpx", "qvpx", "qvx", "phz", "phzzvat", "phzfubg", "pbba", "pbbaf", "snt", "sntt", "snttl", "gvg",
    "gvggl", "gvggvrf", "cravf", "intvan", "chffl", "chffvrf", "gjng", "jnax", "jnaxre", "jnaxvat", "onfgneq", "encr",
    "encrq", "encre", "encvat", "encvfg", "encvfgf", "zbyrfg", "zbyrfgre", "crqb", "cnrqb", "crqbcuvyr", "cnrqbcuvyr",
    "ergneq", "ergneqrq", "fcvp", "puvax", "tbbx", "xvxr", "cnxv", "genaal", "genaavrf", "qlxr", "arteb", "ornare",
    "enturnq", "gbjryurnq", "frk", "frkl", "frkgvat", "ahqr", "ahqrf", "obbo", "obbof", "obbovrf", "obare", "betnfz",
    "nany", "nahf", "pyvg", "ubeal", "zvys", "cevpx", "obyybpx", "jgs", "fgsh", "tgsb", "xlf", "anmv", "uvgyre",
    "chgn", "chgb", "zvreqn", "craqrwb", "pnoeba", "znevpba", "zreqr", "chgnva", "fnybcr", "pbaaneq", "fpurvffr",
    "fpurvfr", "sbgmr", "jvpufre", "xhejn", "oylng", "plxn", "cbeen", "pnenyub", "ivnqb",
};
// Harmless words with one of the first kind in them.
inline constexpr std::string_view kFine[] = {
    "fphagubecr", "favttre", "favttref", "favttrevat", "favttrerq", "avttneqyl", "zvfuvg", "fuvgnxr", "fuvgnxrf",
};
// Whole words in a row.
inline constexpr std::string_view kPhrases[] = {
    "xvyy lbhefrys", "xvyy hefrys", "unat lbhefrys", "unat hefrys", "arpx lbhefrys", "arpx hefrys", "xvyy he frys",
    "xvyy lbhe frys",
};

}  // namespace ssx::online::words
