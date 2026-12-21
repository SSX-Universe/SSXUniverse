// Copied from SSX 3 (the decomp's src/be/belibrary.cpp).
#include "common.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

tBELocationDB cBELibrary::locationDB[kMAX_LOCATIONS] = {
    { kLOCATION_ARA1, "Snow Jam", "Snow Jam", "ARA1", "BAM", kPEAK_1, kLOCATIONTYPE_COURSE, 0, 0 },
    { kLOCATION_BRA2, "Metro-City", "Metro", "BRA2", "BAM", kPEAK_1, kLOCATIONTYPE_COURSE, 1, 0 },
    { kLOCATION_CRA3, "Ruthless Ridge", "Ridge", "CRA3", "BAM", kPEAK_2, kLOCATIONTYPE_COURSE, 2, 1 },
    { kLOCATION_DRA4, "Intimidator", "Intimid", "DRA4", "BAM", kPEAK_2, kLOCATIONTYPE_COURSE, 3, 2 },
    { kLOCATION_ERA5, "Gravitude", "Gravitude", "ERA5", "BAM", kPEAK_3, kLOCATIONTYPE_COURSE, 4, 2 },
    { kLOCATION_ASS1, "R&B", "R&B", "ASS1", "BAM", kPEAK_1, kLOCATIONTYPE_COURSE, 6, 0 },
    { kLOCATION_DSS2, "Style Mile", "Style", "DSS2", "BAM", kPEAK_2, kLOCATIONTYPE_COURSE, 7, 1 },
    { kLOCATION_ESS3, "Kick Doubt", "Kick", "ESS3", "BAM", kPEAK_3, kLOCATIONTYPE_COURSE, 8, 2 },
    { kLOCATION_ABA1, "Crow's Nest", "Crow", "ABA1", "BAM", kPEAK_1, kLOCATIONTYPE_COURSE, 9, 0 },
    { kLOCATION_CBA2, "Launch Time", "Launch", "CBA2", "BAM", kPEAK_2, kLOCATIONTYPE_COURSE, 10, 1 },
    { kLOCATION_EBA3, "Much-2-Much", "Much", "EBA3", "BAM", kPEAK_3, kLOCATIONTYPE_COURSE, 11, 2 },
    { kLOCATION_BHP1, "The Junction", "Disfunk", "BHP1", "BAM", kPEAK_1, kLOCATIONTYPE_COURSE, 12, 0 },
    { kLOCATION_CHP2, "Schizophrenia", "Schizo", "CHP2", "BAM", kPEAK_2, kLOCATIONTYPE_COURSE, 13, 1 },
    { kLOCATION_EHP3, "Perpendiculous", "Perpend", "EHP3", "BAM", kPEAK_3, kLOCATIONTYPE_COURSE, 14, 2 },
    { kLOCATION_ABC1, "Happiness", "Happiness", "ABC1", "BAM", kPEAK_1, kLOCATIONTYPE_COURSE, 15, 0 },
    { kLOCATION_DBC2, "Ruthless", "Ruthless", "DBC2", "BAM", kPEAK_2, kLOCATIONTYPE_COURSE, 16, 1 },
    { kLOCATION_EBC3, "The Throne", "Throne", "EBC3", "BAM", kPEAK_3, kLOCATIONTYPE_COURSE, 17, 2 },
    { kLOCATION_HUB_A, "Green Base Station", "Green Station", "A", "BAM", kPEAK_1, kLOCATIONTYPE_HUB, 18, 0 },
    { kLOCATION_HUB_B, "Blue Base Station", "Blue Station", "B", "BAM", kPEAK_1, kLOCATIONTYPE_HUB, 19, 0 },
    { kLOCATION_HUB_C, "Yellow Mid Station", "Yellow Station", "C", "BAM", kPEAK_2, kLOCATIONTYPE_HUB, 20, 1 },
    { kLOCATION_HUB_D, "Red Mid Station", "Red Station", "D", "BAM", kPEAK_2, kLOCATIONTYPE_HUB, 21, 1 },
    { kLOCATION_HUB_E, "Black Top Station", "Black Station", "E", "BAM", kPEAK_3, kLOCATIONTYPE_HUB, 22, 2 },
    { kLOCATION_DEBUG, "Debug Track", "DEBUG", "dbg", "DBG", kPEAK_1, kLOCATIONTYPE_COURSE, -1, 0 }
};

tBESectionDB cBELibrary::sectionDB[50] = {
    { 0, "ARA1", kSECTIONTYPE_COURSE }, { 1, "BRA2", kSECTIONTYPE_COURSE },
    { 2, "CRA3", kSECTIONTYPE_COURSE }, { 3, "DRA4", kSECTIONTYPE_COURSE },
    { 4, "ERA5", kSECTIONTYPE_COURSE }, { 5, "ASS1", kSECTIONTYPE_COURSE },
    { 6, "DSS2", kSECTIONTYPE_COURSE }, { 7, "ESS3", kSECTIONTYPE_COURSE },
    { 8, "ABA1", kSECTIONTYPE_COURSE }, { 9, "CBA2", kSECTIONTYPE_COURSE },
    { 10, "EBA3", kSECTIONTYPE_COURSE }, { 11, "BHP1", kSECTIONTYPE_COURSE },
    { 12, "CHP2", kSECTIONTYPE_COURSE }, { 13, "EHP3", kSECTIONTYPE_COURSE },
    { 14, "ABC1", kSECTIONTYPE_COURSE }, { 15, "DBC2", kSECTIONTYPE_COURSE },
    { 16, "EBC3", kSECTIONTYPE_COURSE }, { 17, "A", kSECTIONTYPE_HUB },
    { 18, "B", kSECTIONTYPE_HUB }, { 19, "C", kSECTIONTYPE_HUB },
    { 20, "D", kSECTIONTYPE_HUB }, { 21, "E", kSECTIONTYPE_HUB },
    { 22, "EBC3_E", kSECTIONTYPE_SPOKE }, { 23, "E_ERA5", kSECTIONTYPE_SPOKE },
    { 24, "E_ESS3", kSECTIONTYPE_SPOKE }, { 25, "E_EHP3", kSECTIONTYPE_SPOKE },
    { 26, "E_EBA3", kSECTIONTYPE_SPOKE }, { 27, "ERA5_C", kSECTIONTYPE_SPOKE },
    { 28, "C_CRA3", kSECTIONTYPE_SPOKE }, { 29, "C_CHP2", kSECTIONTYPE_SPOKE },
    { 30, "C_CBA2", kSECTIONTYPE_SPOKE }, { 31, "CRA3_D", kSECTIONTYPE_SPOKE },
    { 32, "DBC2_D", kSECTIONTYPE_SPOKE }, { 33, "D_DRA4", kSECTIONTYPE_SPOKE },
    { 34, "D_DSS2", kSECTIONTYPE_SPOKE }, { 35, "DRA4_A", kSECTIONTYPE_SPOKE },
    { 36, "ABC1_A", kSECTIONTYPE_SPOKE }, { 37, "A_ARA1", kSECTIONTYPE_SPOKE },
    { 38, "A_ASS1", kSECTIONTYPE_SPOKE }, { 39, "A_ABA1", kSECTIONTYPE_SPOKE },
    { 40, "ARA1_B", kSECTIONTYPE_SPOKE }, { 41, "B_BRA2", kSECTIONTYPE_SPOKE },
    { 42, "B_BHP1", kSECTIONTYPE_SPOKE }, { 43, "TRANSP", kSECTIONTYPE_TRANSPORT },
    { 44, "ASKY", kSECTIONTYPE_SKY }, { 45, "BSKY", kSECTIONTYPE_SKY },
    { 46, "CSKY", kSECTIONTYPE_SKY }, { 47, "DSKY", kSECTIONTYPE_SKY },
    { 48, "ESKY", kSECTIONTYPE_SKY }, { 49, "dbg", kSECTIONTYPE_COURSE }
};

} // namespace ssx::online::ssx3::game
