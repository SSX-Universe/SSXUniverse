// Copied from SSX Tricky's decomp (ai/ridermetrix_data.inc): changed only to run in SSX Online (// ONLINE:).
// The unit's initialised data (doc/data_sections.md). It is above the functions, as in retail: the tables' strings
// come before the functions' constants.
// The words trick names are put together from.
static const char* gStrTrickNameTakeoff[6] = { "", "Switch ", "Rail To ", "Rail To Switch ", "Late ", 0 };
static const char* gStrTrickNameOrient[4] = { "", "FS ", "BS ", 0 };
static const char* gStrTrickNameSpin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ",
    "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0
};
static const char* gStrTrickNameReps[4] = { "", "", "Double ", "Triple " };
static const char* gStrTrickNameFlip[6] = { "", "Front Flip ", "Back Flip ", "Rodeo ", "Misty ", 0 };
static const char* gStrTrickNameSpecial[46] = {
    "", "Crippler ", "Egg Flip ", "Mc Twist ", "Haakon Flip ", "Wetcat ", "Full On ", "Breakdancer ", "Scratch Artist ",
    "Famous ", "DJ ", "Mindless ", "Banzai ", "Shiny ", "Torpedo ", "Twister ", "Nose Picker ", "Horrifying ", "Gross ",
    "Backwash ", "Ambulance Trip ", "Ligament ", "Cartilage ", "Hospitalized ", "Life Insurance ", "Tripped Out ",
    "Plain Brown Wrapper ", "Brown Bag ", "Lunch Box ", "Grab Bag ", "Crippled Squirrel ", "Montezuma ", "Homesick ",
    "Double Jointed ", "Spider ", "Chunks ", "Heimlich ", "Gargle ", "Sick ", "Shell Cracker ", "Deathwish ",
    "Iron Lung ",
    "Multiple Fracture ", "Roadkill ", "???", 0
};
static const char* gStrTrickNamePostspin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ",
    "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0
};
static const char* gStrTrickNameLand[4] = { "", "Air", "To Fakie", "To Rail" };
static const char* gStrTrickNameMonster[8] = {
    "", "Take a Seat", "Trouble at the Ranch", "Have a Nice Trip", "Look Mom, No Control", "That was Weak",
    "Simply Brutal", "Tumbleina"
};
static const char* gStrTrickNameRail[6] = { "", "50/50 Rail ", "Switch 50/50 Rail ", "BS Rail ", "FS Rail ", 0 };
static const char* gStrTrickNameRailspin[12] = {
    "", "180 ", "360 ", "540 ", "720 ", "900 ",
    "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", 0
};
static const char* gStrTrickNameTolate[2] = { "", "To Late " };
static const char* gStrTrickNameGrab[102] = {
    "", "Canadian Bacon ", "Chicken Salad ", "Crail ", "Cross ", "Experimental ", "Flying Squirrel ", "Iguana ",
    "Indy ", "Japan ", "Lein ", "Melancholy ", "Method ", "Mute ", "Nosegrab ", "Nuclear ", "Roast Beef ", "Rocket ",
    "Seatbelt ", "Skunk ", "Slob ", "Spaghetti ", "Stiffy ", "Stalefish ", "Stalemaskey ", "Swiss Cheese ", "Tailgrab ",
    "Canadian BACK Bacon ", "RUBBER Chicken Salad ", "HOLY Crail ", "Cross THE ROAD ", "UNETHICAL Experimental ",
    "SKINNED Flying Squirrel ", "Iguana KABOB ", "SINFUL Indy ", "MADE IN Japan ", "MEAN Lein ", "GLEEFUL Melancholy ",
    "Method MADNESS ", "MUTATION ", "NOSEBLEED ", "Nuclear REACTOR ", "Roast Beef JERKY ", "Rocket BOOSTER ",
    "BUCKLED Seatbelt ", "FUNKY Skunk ", "TOTAL Slob ", "MEATBALLED Spaghetti ", "IFFY Stiffy ", "FILET O'Stalefish ",
    "FRESH Stalemaskey ", "RIPE Swiss Cheese ", "Tail WAG ", "Can Can ", "Heel Clicker ", "CliffHanger ", "SuperMan ",
    "Sad Sack ", "Hand in Hand ", "Paddle Wheel ", "Scooter ", "Gut Buster ", "Magician ", "Proper Propeller ",
    "Body Board ", "Nac Nac ", "Indian ", "Bar Hop ", "Nothing ", "Blender ", "Judo ", "Footloose ", "Benihana ",
    "The Rake ", "FrogHop ", "Torpedo ", "Near Miss ", "Cordova ", "Hart Attack ", "Mulisha ", "LazyBoy ", "Madonna ",
    "Airwalk ", "Iron Cross ", "Dervish ", "Triple H ", "FloorBoard ", "Coffin Roll ", "StuntMan ", "Worm ",
    "Pirouette Grind ", "Bronco Buster ", "Walking The Dog ", "SuperMan Barspin ", "Pommel Me ", "HeadSpin 2 Poseur ",
    "LaLaLa Lock Step ", "Guillotine ", "Soul Grind ", "Hang 10 Backflip ", "Aerial Spock 540 ", "Combo Grab "
};
// Descriptive names: how the two tables of named tricks are laid out. A row for every spin: none, 180 to 1800 degrees
// frontside, the same backside. A column for every flip: none, one to three forwards, one to three backwards.
enum {
    kMaxNamedSpins = 10, // half turns
    kMaxNamedFlips = 3,
    kNumSpinRows = 1 + 2 * kMaxNamedSpins,
    kNumFlipColumns = 1 + 2 * kMaxNamedFlips
};
static int gKickerSpecial[kNumSpinRows][kNumFlipColumns] = {
    { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 6, 16, 0, 25, 35 }, { 0, 0, 0, 17, 0, 0, 36 }, { 0, 0, 7, 18, 0, 26, 37 },
    { 0, 0, 8, 19, 0, 27, 43 }, { 0, 0, 9, 0, 0, 28, 0 }, { 0, 0, 10, 0, 0, 29, 0 }, { 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 20, 0, 0, 39 }, { 0, 0, 11, 21, 0, 30, 40 },
    { 0, 0, 0, 22, 0, 0, 41 }, { 0, 0, 12, 23, 0, 31, 42 }, { 0, 0, 13, 24, 0, 32, 43 }, { 0, 0, 14, 0, 0, 33, 0 },
    { 0, 0, 15, 0, 0, 34, 0 }
};
static int gWallSpecial[kNumSpinRows][kNumFlipColumns] = {
    { 0, 2, 0, 0, 2, 0, 0 }, { 0, 0, 0, 0, 1, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0 }, { 0, 5, 6, 16, 0, 25, 35 }, { 0, 0, 0, 17, 0, 0, 36 }, { 0, 0, 7, 18, 0, 26, 37 },
    { 0, 0, 8, 19, 0, 27, 43 }, { 0, 0, 9, 0, 0, 28, 0 }, { 0, 0, 10, 0, 0, 29, 0 }, { 0, 0, 0, 0, 1, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0 }, { 0, 3, 0, 0, 0, 0, 0 }, { 0, 0, 0, 20, 0, 0, 39 }, { 0, 0, 11, 21, 0, 30, 40 },
    { 0, 0, 0, 22, 0, 0, 41 }, { 0, 0, 12, 23, 0, 31, 42 }, { 0, 0, 13, 24, 0, 32, 43 }, { 0, 0, 14, 0, 0, 33, 0 },
    { 0, 0, 15, 0, 0, 34, 0 }
};
