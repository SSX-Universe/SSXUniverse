// Copied from SSX (2000)'s decomp (ui/overlaypictures.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD1_OVERLAYPICTURES_H
#define HUD1_OVERLAYPICTURES_H

namespace ssx::online::ssx1::hud {
// Descriptive names: the pictures, by their place in gOverlayPictures (setupPictures in ui/overlayman.cpp fills it).
// Each is named after what the code uses it for: the buttons after the pad's buttons that the code tests where it draws
// them and their places in the replay's help (kReplayHelpPictures), the courses after their venues. The gaps are
// pictures that no code uses, or whose use doesn't show what they are.
enum tOverlayPictureId {
    PICTURE_SPACE = -2, // in a list of pictures (tPopLine): a gap
    PICTURE_LIST_END = -1,
    PICTURE_DIGIT_0 = 0, // the digits of a rider in first place, up to 9
    PICTURE_DIGIT_1 = 1,
    PICTURE_DIGIT_2 = 2,
    PICTURE_DIGIT_3 = 3,
    PICTURE_DIGIT_4 = 4,
    PICTURE_DIGIT_5 = 5,
    PICTURE_DIGIT_6 = 6,
    // 10
    PICTURE_GO = 11,
    PICTURE_CHECKPOINT_LEAD = 12, // the words over the lead at a checkpoint
    PICTURE_CHECKPOINT_TIME = 13, // and over the time that one adds
    PICTURE_NOT_FINISHED = 14,    // shown to a rider whose race ends without a finish
    PICTURE_FINISHED = 15,
    PICTURE_ST = 16, // the ends of the places: 1st, 2nd, 3rd, 4th
    PICTURE_ND = 17,
    PICTURE_RD = 18,
    PICTURE_TH = 19,
    PICTURE_ALT_DIGIT_0 = 20, // a second set of digits, up to 29
    PICTURE_ALT_DIGIT_1 = 21,
    // 30
    PICTURE_ALT_ND = 31,
    PICTURE_ALT_RD = 32,
    PICTURE_ALT_TH = 33,
    PICTURE_PLACE = 34, // the word after a place
    PICTURE_WINNER = 35,
    // 36: shown with the HUD event 14, a trick with a special grab or with certain flips
    PICTURE_LONG_LINE = 37, // the line beside the boost meter and the progress bar
    PICTURE_MULTIPLIER = 38, // a snow crystal
    PICTURE_OWN_MARKER_LEFT = 39, // the riders on the progress bar: the view's own, other players, computers
    PICTURE_PLAYER_MARKER_LEFT = 40,
    PICTURE_PLAYER_MARKER_RIGHT = 41,
    PICTURE_OWN_MARKER_RIGHT = 42,
    PICTURE_COMPUTER_MARKER_LEFT = 43,
    PICTURE_COMPUTER_MARKER_RIGHT = 44,
    PICTURE_FINISH_MARKER = 45,
    PICTURE_CHECKPOINT_MARKER = 46, // laps have it too
    PICTURE_MEDAL_BRONZE = 47,
    PICTURE_MEDAL_SILVER = 48,
    PICTURE_MEDAL_GOLD = 49,
    PICTURE_SPARK_0 = 50, // what flies up the boost meter after a landing
    PICTURE_SPARK_1 = 51,
    PICTURE_SPARK_2 = 52,
    PICTURE_SPARK_3 = 53,
    PICTURE_METER_TOP = 54, // behind the four below
    PICTURE_METER_TOP_HIGH = 55, // the top of the boost meter, by how full it is
    PICTURE_METER_TOP_MEDIUM = 56,
    PICTURE_METER_TOP_LOW = 57,
    PICTURE_METER_TOP_EMPTY = 58,
    PICTURE_METER_SECTION_HIGH = 59, // beside each of the meter's three sections
    PICTURE_METER_SECTION_MEDIUM = 60,
    PICTURE_METER_SECTION_LOW = 61,
    PICTURE_METER_EMPTY = 62, // the meter's pieces: an empty one, and a full one of each section
    PICTURE_METER_HIGH = 63,
    PICTURE_METER_MEDIUM = 64,
    PICTURE_METER_LOW = 65,
    // 66
    PICTURE_FAKIE = 67,
    PICTURE_SNOWDREAM = 68,
    PICTURE_MESABLANCA = 69,
    PICTURE_ELYSIUM_ALPS = 70,
    PICTURE_MERQURY_CITY = 71,
    PICTURE_NO_COURSE = 72, // in the places of the courses that no results screen is for
    PICTURE_PIPEDREAM = 73,
    PICTURE_ALOHA_ICE_JAM = 74,
    PICTURE_TOKYO_MEGAPLEX = 75,
    PICTURE_PANEL_CORNER = 76,
    PICTURE_LINE_END = 77, // a line that fades out
    PICTURE_PLAIN = 78, // one point of a texture: its scales are its size
    PICTURE_BOX_SIDE = 79,
    PICTURE_BOX_CORNER = 80,
    PICTURE_BOX_OTHER_CORNER = 81,
    PICTURE_RECORD_LIGHT = 82, // behind the light that shows that the replay's highlight is recorded
    // 83
    PICTURE_BAR = 84,
    PICTURE_BAR_END = 85,
    PICTURE_CIRCLE = 86,
    PICTURE_TRIANGLE = 87,
    PICTURE_X = 88,
    PICTURE_SQUARE = 89,
    PICTURE_BUTTON_BACK = 90, // behind the four above
    // 91
    PICTURE_NAME_CURSOR = 92,
    PICTURE_SELECT = 93,
    PICTURE_START = 94,
    PICTURE_STICK = 95,
    PICTURE_DPAD = 96,
    PICTURE_LSHIFT = 97,
    PICTURE_LSHIFT2 = 98,
    PICTURE_RSHIFT = 99,
    PICTURE_RSHIFT2 = 100,
    PICTURE_ARROWS = 101, // left and right
    PICTURE_LOADING = 102, // turns while the game loads; the backdrop has five of them
    // 103, 104
    PICTURE_HELP_LINE = 105, // from a text of the replay's help to its button
    // 106, 107
    PICTURE_DISC = 108,
    // 109
    PICTURE_ARROW_LEFT = 110,
    PICTURE_ARROW_RIGHT = 111,
    PICTURE_ARROW_UP = 112,
    PICTURE_ARROW_DOWN = 113,
    PICTURE_START_BACK = 114, // behind the buttons above
    PICTURE_SELECT_BACK = 115,
    PICTURE_DPAD_BACK = 116,
    PICTURE_SHIFT_BACK = 117,
    PICTURE_SHIFT2_BACK = 118,
    PICTURE_STICK_BACK = 119,
    PICTURE_DPAD_LEFT = 120, // the d-pad's lit arms
    PICTURE_DPAD_RIGHT = 121,
    PICTURE_DPAD_UP = 122,
    PICTURE_DPAD_DOWN = 123,
    // 124
    PICTURE_LESSON_CONTROLLER = 125, // the lessons' controller, whole and its upper part, and its lit buttons
    PICTURE_LESSON_CONTROLLER_TOP = 126,
    PICTURE_LESSON_SQUARE = 127,
    PICTURE_LESSON_TRIANGLE = 128,
    PICTURE_LESSON_CIRCLE = 129,
    PICTURE_LESSON_X = 130,
    PICTURE_LESSON_STICK_LEFT = 131,
    PICTURE_LESSON_STICK_UP = 132,
    PICTURE_LESSON_STICK_RIGHT = 133,
    PICTURE_LESSON_STICK_DOWN = 134,
    PICTURE_LESSON_DPAD_LEFT = 135,
    PICTURE_LESSON_DPAD_UP = 136,
    PICTURE_LESSON_DPAD_RIGHT = 137,
    PICTURE_LESSON_DPAD_DOWN = 138,
    PICTURE_LESSON_SHOULDER_RIGHT_UPPER = 139,
    PICTURE_LESSON_SHOULDER_RIGHT_LOWER = 140,
    PICTURE_LESSON_SHOULDER_LEFT_UPPER = 141,
    PICTURE_LESSON_SHOULDER_LEFT_LOWER = 142,
    PICTURE_LESSON_SELECT = 143,
    PICTURE_LESSON_START = 144,
    PICTURE_LESSON_TITLE = 145, // where the results have the course's name
    kNumOverlayPictures = 146
};

// Descriptive names (SSX Tricky's, the same bits but for PICTURE_CENTRED, which is two there): how drawPicture and
// drawNumber place a picture.
enum ePictureFlags {
    PICTURE_MIRRORED = 0x1,
    PICTURE_UPSIDE_DOWN = 0x2,
    PICTURE_FROM_BOTTOM = 0x4, // y is the bottom
    PICTURE_FROM_RIGHT = 0x8,  // x is the right side
    PICTURE_ON_SIDE = 0x10,
    PICTURE_CENTRED = 0x20,
    PICTURE_EVEN_DIGITS = 0x40 // drawNumber's: every digit gets the width of the widest
};
} // namespace ssx::online::ssx1::hud

#endif
