// Copied from SSX 3 (the decomp's src/tables.cpp).
// Tables of SSX 3 that the decomp keeps in its all_in_one files (src/ai, src/util, src/be), ai/ai.cpp and be/belibrary.cpp.
#include "common.h"
#include "outside.h"
#include "vector.h"
#include "path/pathsys.h"
#include "eamath.h"
#include "ai/ridermetrix.h"
#include "be/beintbagt.h"
#include "confman/cfm_def.h"
#include "confman/cfm_sav_curves.h"

namespace ssx::online::ssx3::game {

float kHighSpeedCollideThresh = kph2cps(80.0f);
float kFinishStopThreshCPS = kph2cps(10.0f);
t2Vector cfm_def::Physics_BoardPress_kBPEasyBalanceRate_data[4] = { t2Vector(0.0f, 0.2f), t2Vector(0.4f, 0.4f), t2Vector(0.6f, 0.4f), t2Vector(1.0f, 0.2f) };
t2Vector cfm_def::Physics_BoardPress_kBPHardBalanceRate_data[4] = { t2Vector(0.0f, 0.3f), t2Vector(0.4f, 1.2f), t2Vector(0.6f, 1.2f), t2Vector(1.0f, 0.3f) };
float kSpinOutOfAng = deg2rad(45.0f);
float kIntoSpinAbortAng = deg2rad(5.0f);
extern const float kMaxAdjSpinAng = deg2rad(100.0f);
extern const float kMaxAdjFlipAng = deg2rad(100.0f);
float kMaxPressFlipAng = deg2rad(20.0f);
float kSpinNoDecayThresh = deg2rad(360.0f);
float kFlipNoDecayThresh = deg2rad(360.0f);
float kAirAdjFwdMaxAng = deg2rad(45.0f);
t2Vector cfm_def::Physics_Cruise_kPowderTiltBwd_data[4] = { t2Vector(0.0f, 0.2f), t2Vector(16.0f, 0.2f), t2Vector(80.0f, 1.0f), t2Vector(120.0f, 1.0f) };
t2Vector cfm_def::Physics_Turn_kMaxTurnKickAngle_data[4] = { t2Vector(0.0f, 30.498f), t2Vector(20.0f, 30.498f), t2Vector(50.0f, 30.498f), t2Vector(120.0f, 30.498f) };
t2Vector cfm_def::Physics_Turn_kKickAngleSpeed_data[4] = { t2Vector(0.0f, 1.0f), t2Vector(20.0f, 1.0f), t2Vector(50.0f, 1.0f), t2Vector(120.0f, 1.0f) };
t2Vector cfm_def::Physics_Turn_kDigMult_data[4] = { t2Vector(0.0f, 0.2f), t2Vector(20.0f, 0.7f), t2Vector(50.0f, 0.8f), t2Vector(120.0f, 1.0f) };
t2Vector cfm_def::Physics_Turn_kSteerTuneMinAttribEffect_data[4] = { t2Vector(0.0f, 0.68162f), t2Vector(20.0f, 0.68162f), t2Vector(50.0f, 0.68162f), t2Vector(120.0f, 0.68162f) };
t2Vector cfm_def::Physics_Turn_kSteerTuneMaxAttribEffect_data[4] = { t2Vector(0.0f, 0.81286f), t2Vector(20.0f, 0.81286f), t2Vector(50.0f, 0.81286f), t2Vector(120.0f, 0.81286f) };
t2Vector cfm_def::Physics_Turn_kLowSpeedRotation_data[4] = { t2Vector(0.0f, 1.0f), t2Vector(20.0f, 1.0f), t2Vector(50.0f, 1.0f), t2Vector(120.0f, 1.0f) };

t2Vector D_004D5120[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5140[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5160[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5180[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D51A0[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D51C0[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D51E0[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5200[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5220[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5240[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5260[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5280[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D52A0[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D52C0[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D52E0[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5300[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5320[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5340[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector D_004D5360[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };

const tHoldBonusDB kBigAirBonusDB[] = {{6.0f, 5000.0f}, {8.0f, 5000.0f}, {10.0f, 10000.0f}, {-1.0f, 0.0f}};
const tHoldBonusDB kLongGrabBonusDB[] = {{3.0f, 4000.0f}, {6.0f, 2000.0f}, {9.0f, 1000.0f}, {-1.0f, 0.0f}};
const tHoldBonusDB kLongPressBonusDB[] = {{5.0f, 1000.0f}, {10.0f, 2000.0f}, {15.0f, 4000.0f}, {20.0f, 4000.0f}, {25.0f, 4000.0f}, {30.0f, 4000.0f}, {35.0f, 4000.0f}, {40.0f, 4000.0f}, {45.0f, 4000.0f}, {50.0f, 4000.0f}, {55.0f, 4000.0f}, {60.0f, 4000.0f}, {65.0f, 4000.0f}, {70.0f, 4000.0f}, {75.0f, 4000.0f}, {80.0f, 4000.0f}, {85.0f, 4000.0f}, {90.0f, 4000.0f}, {95.0f, 4000.0f}, {100.0f, 4000.0f}, {105.0f, 4000.0f}, {110.0f, 4000.0f}, {115.0f, 4000.0f}, {120.0f, 4000.0f}, {-1.0f, 0.0f}};
const tHoldBonusDB kLongPlantBonusDB[] = {{2.0f, 2000.0f}, {3.0f, 2000.0f}, {4.0f, 2000.0f}, {5.0f, 2000.0f}, {6.0f, 2000.0f}, {7.0f, 2000.0f}, {8.0f, 2000.0f}, {9.0f, 2000.0f}, {10.0f, 2000.0f}, {11.0f, 2000.0f}, {12.0f, 2000.0f}, {-1.0f, 0.0f}};
const tHoldBonusDB kLongRailBonusDB[] = {{10000.0f, 1000.0f}, {12000.0f, 3000.0f}, {14000.0f, 5000.0f}, {16000.0f, 7000.0f}, {18000.0f, 9000.0f}, {20000.0f, 12000.0f}, {22000.0f, 16000.0f}, {24000.0f, 20000.0f}, {26000.0f, 30000.0f}, {28000.0f, 40000.0f}, {30000.0f, 50000.0f}, {-1.0f, 0.0f}};

const t2Vector* kBPEasyBalanceRateDef = cfm_def::Physics_BoardPress_kBPEasyBalanceRate_data;
const t2Vector* kBPEasyBalanceRate = cfm_sav::Physics_BoardPress_kBPEasyBalanceRate;
const t2Vector* kBPHardBalanceRateDef = cfm_def::Physics_BoardPress_kBPHardBalanceRate_data;
const t2Vector* kBPHardBalanceRate = cfm_sav::Physics_BoardPress_kBPHardBalanceRate;
unsigned int kInAirSphereMask = 3;

extern const tBEUber kMethodUbers[];
extern const tBEUber kMuteUbers[];
extern const tBEUber kStalefishUbers[];
extern const tBEUber kIndyUbers[];
extern const tBEUber kNoseUbers[];
extern const tBEUber kTailUbers[];
const tBEGrabDB kGrabDB[] = {
    {75, 87, 4, 96, 108, 20, 6, 0, (tBEUber*)kMethodUbers},
    {76, 88, 5, 97, 109, 21, 6, 0, (tBEUber*)kMuteUbers},
    {81, 89, 6, 102, 110, 22, 6, 0, (tBEUber*)kStalefishUbers},
    {72, 86, 3, 93, 107, 19, 6, 0, (tBEUber*)kIndyUbers},
    {77, 90, 7, 98, 111, 23, 11, 0, (tBEUber*)kNoseUbers},
    {74, 438, 12, 95, 438, 28, 0, 0, 0},
    {83, 438, 9, 104, 438, 25, 0, 0, 0},
    {73, 438, 11, 94, 438, 27, 0, 0, 0},
    {84, 438, 17, 105, 438, 33, 0, 0, 0},
    {85, 91, 8, 106, 112, 24, 11, 0, (tBEUber*)kTailUbers},
    {82, 438, 16, 103, 438, 32, 0, 0, 0},
    {78, 438, 13, 99, 438, 29, 0, 0, 0},
    {71, 438, 10, 92, 438, 26, 0, 0, 0},
    {80, 438, 15, 101, 438, 31, 0, 0, 0},
    {79, 438, 14, 100, 438, 30, 0, 0, 0}};
const tBEUber kMethodUbers[] = {{119, 169, 47, 0}, {122, 172, 48, 0}, {120, 170, 49, 10000}, {123, 173, 50, 10000}, {121, 171, 51, 15000}, {124, 174, 52, 15000}};
const tBEUber kMuteUbers[] = {{125, 175, 53, 0}, {128, 178, 54, 0}, {126, 176, 55, 10000}, {129, 179, 56, 10000}, {127, 177, 57, 15000}, {130, 180, 58, 15000}};
const tBEUber kStalefishUbers[] = {{131, 181, 35, 0}, {134, 184, 36, 0}, {132, 182, 37, 10000}, {135, 185, 38, 10000}, {133, 183, 39, 15000}, {136, 186, 40, 15000}};
const tBEUber kIndyUbers[] = {{113, 163, 41, 0}, {116, 166, 42, 0}, {114, 164, 43, 10000}, {117, 167, 44, 10000}, {115, 165, 45, 15000}, {118, 168, 46, 15000}};
const tBEUber kNoseUbers[] = {{137, 187, 65, 0}, {140, 190, 66, 0}, {138, 188, 67, 10000}, {141, 191, 68, 10000}, {139, 189, 69, 15000}, {142, 192, 70, 15000}, {154, 204, 71, 30000}, {155, 205, 72, 30000}, {156, 206, 73, 30000}, {157, 207, 74, 30000}, {158, 208, 75, 30000}};
const tBEUber kTailUbers[] = {{143, 193, 59, 0}, {146, 196, 60, 0}, {144, 194, 61, 10000}, {147, 197, 62, 10000}, {145, 195, 63, 15000}, {148, 198, 64, 15000}, {149, 199, 76, 30000}, {150, 200, 77, 30000}, {151, 201, 78, 30000}, {152, 202, 79, 30000}, {153, 203, 80, 30000}};

// From cBELibrary's setting up.
void initGrabPoints(tBEGrabPointsDB* grabPointsDB)
{
    grabPointsDB[0].pointsPerGrab = 0;
    grabPointsDB[0].pointsPerSec = 0;
    grabPointsDB[3].pointsPerGrab = 200;
    grabPointsDB[3].pointsPerSec = 400;
    grabPointsDB[4].pointsPerGrab = 200;
    grabPointsDB[4].pointsPerSec = 400;
    grabPointsDB[5].pointsPerGrab = 200;
    grabPointsDB[5].pointsPerSec = 400;
    grabPointsDB[6].pointsPerGrab = 200;
    grabPointsDB[6].pointsPerSec = 400;
    grabPointsDB[7].pointsPerGrab = 250;
    grabPointsDB[7].pointsPerSec = 400;
    grabPointsDB[8].pointsPerGrab = 250;
    grabPointsDB[8].pointsPerSec = 400;
    grabPointsDB[9].pointsPerGrab = 250;
    grabPointsDB[9].pointsPerSec = 400;
    grabPointsDB[10].pointsPerGrab = 300;
    grabPointsDB[10].pointsPerSec = 400;
    grabPointsDB[11].pointsPerGrab = 300;
    grabPointsDB[11].pointsPerSec = 400;
    grabPointsDB[12].pointsPerGrab = 300;
    grabPointsDB[12].pointsPerSec = 400;
    grabPointsDB[13].pointsPerGrab = 300;
    grabPointsDB[13].pointsPerSec = 400;
    grabPointsDB[14].pointsPerGrab = 350;
    grabPointsDB[14].pointsPerSec = 400;
    grabPointsDB[15].pointsPerGrab = 300;
    grabPointsDB[15].pointsPerSec = 400;
    grabPointsDB[16].pointsPerGrab = 300;
    grabPointsDB[16].pointsPerSec = 400;
    grabPointsDB[17].pointsPerGrab = 300;
    grabPointsDB[17].pointsPerSec = 400;
    grabPointsDB[19].pointsPerGrab = 200;
    grabPointsDB[19].pointsPerSec = 500;
    grabPointsDB[20].pointsPerGrab = 200;
    grabPointsDB[20].pointsPerSec = 500;
    grabPointsDB[21].pointsPerGrab = 200;
    grabPointsDB[21].pointsPerSec = 500;
    grabPointsDB[22].pointsPerGrab = 200;
    grabPointsDB[22].pointsPerSec = 500;
    grabPointsDB[23].pointsPerGrab = 200;
    grabPointsDB[23].pointsPerSec = 500;
    grabPointsDB[24].pointsPerGrab = 200;
    grabPointsDB[24].pointsPerSec = 500;
    grabPointsDB[25].pointsPerGrab = 200;
    grabPointsDB[25].pointsPerSec = 500;
    grabPointsDB[26].pointsPerGrab = 200;
    grabPointsDB[26].pointsPerSec = 500;
    grabPointsDB[27].pointsPerGrab = 200;
    grabPointsDB[27].pointsPerSec = 500;
    grabPointsDB[28].pointsPerGrab = 200;
    grabPointsDB[28].pointsPerSec = 500;
    grabPointsDB[29].pointsPerGrab = 200;
    grabPointsDB[29].pointsPerSec = 500;
    grabPointsDB[30].pointsPerGrab = 200;
    grabPointsDB[30].pointsPerSec = 500;
    grabPointsDB[31].pointsPerGrab = 200;
    grabPointsDB[31].pointsPerSec = 500;
    grabPointsDB[32].pointsPerGrab = 200;
    grabPointsDB[32].pointsPerSec = 500;
    grabPointsDB[33].pointsPerGrab = 200;
    grabPointsDB[33].pointsPerSec = 500;
    grabPointsDB[41].pointsPerGrab = 1000;
    grabPointsDB[41].pointsPerSec = 3000;
    grabPointsDB[43].pointsPerGrab = 2000;
    grabPointsDB[43].pointsPerSec = 3000;
    grabPointsDB[45].pointsPerGrab = 2500;
    grabPointsDB[45].pointsPerSec = 3000;
    grabPointsDB[42].pointsPerGrab = 1000;
    grabPointsDB[42].pointsPerSec = 3000;
    grabPointsDB[44].pointsPerGrab = 2000;
    grabPointsDB[44].pointsPerSec = 3000;
    grabPointsDB[46].pointsPerGrab = 2500;
    grabPointsDB[46].pointsPerSec = 3000;
    grabPointsDB[47].pointsPerGrab = 1000;
    grabPointsDB[47].pointsPerSec = 3000;
    grabPointsDB[49].pointsPerGrab = 2000;
    grabPointsDB[49].pointsPerSec = 3000;
    grabPointsDB[51].pointsPerGrab = 2500;
    grabPointsDB[51].pointsPerSec = 3000;
    grabPointsDB[48].pointsPerGrab = 1000;
    grabPointsDB[48].pointsPerSec = 3000;
    grabPointsDB[50].pointsPerGrab = 2000;
    grabPointsDB[50].pointsPerSec = 3000;
    grabPointsDB[52].pointsPerGrab = 2500;
    grabPointsDB[52].pointsPerSec = 3000;
    grabPointsDB[53].pointsPerGrab = 1000;
    grabPointsDB[53].pointsPerSec = 3000;
    grabPointsDB[55].pointsPerGrab = 2000;
    grabPointsDB[55].pointsPerSec = 3000;
    grabPointsDB[57].pointsPerGrab = 2500;
    grabPointsDB[57].pointsPerSec = 3000;
    grabPointsDB[54].pointsPerGrab = 1000;
    grabPointsDB[54].pointsPerSec = 3000;
    grabPointsDB[56].pointsPerGrab = 2000;
    grabPointsDB[56].pointsPerSec = 3000;
    grabPointsDB[58].pointsPerGrab = 2500;
    grabPointsDB[58].pointsPerSec = 3000;
    grabPointsDB[35].pointsPerGrab = 1000;
    grabPointsDB[35].pointsPerSec = 3000;
    grabPointsDB[37].pointsPerGrab = 2000;
    grabPointsDB[37].pointsPerSec = 3000;
    grabPointsDB[39].pointsPerGrab = 2500;
    grabPointsDB[39].pointsPerSec = 3000;
    grabPointsDB[36].pointsPerGrab = 1000;
    grabPointsDB[36].pointsPerSec = 3000;
    grabPointsDB[38].pointsPerGrab = 2000;
    grabPointsDB[38].pointsPerSec = 3000;
    grabPointsDB[40].pointsPerGrab = 2500;
    grabPointsDB[40].pointsPerSec = 3000;
    grabPointsDB[65].pointsPerGrab = 1000;
    grabPointsDB[65].pointsPerSec = 3000;
    grabPointsDB[67].pointsPerGrab = 2000;
    grabPointsDB[67].pointsPerSec = 3000;
    grabPointsDB[69].pointsPerGrab = 2500;
    grabPointsDB[69].pointsPerSec = 3000;
    grabPointsDB[66].pointsPerGrab = 1000;
    grabPointsDB[66].pointsPerSec = 3000;
    grabPointsDB[68].pointsPerGrab = 2000;
    grabPointsDB[68].pointsPerSec = 3000;
    grabPointsDB[70].pointsPerGrab = 2500;
    grabPointsDB[70].pointsPerSec = 3000;
    grabPointsDB[59].pointsPerGrab = 1000;
    grabPointsDB[59].pointsPerSec = 3000;
    grabPointsDB[61].pointsPerGrab = 2000;
    grabPointsDB[61].pointsPerSec = 3000;
    grabPointsDB[63].pointsPerGrab = 2500;
    grabPointsDB[63].pointsPerSec = 3000;
    grabPointsDB[60].pointsPerGrab = 1000;
    grabPointsDB[60].pointsPerSec = 3000;
    grabPointsDB[62].pointsPerGrab = 2000;
    grabPointsDB[62].pointsPerSec = 3000;
    grabPointsDB[64].pointsPerGrab = 2500;
    grabPointsDB[64].pointsPerSec = 3000;
    grabPointsDB[71].pointsPerGrab = 3000;
    grabPointsDB[71].pointsPerSec = 4000;
    grabPointsDB[72].pointsPerGrab = 3000;
    grabPointsDB[72].pointsPerSec = 4000;
    grabPointsDB[73].pointsPerGrab = 3000;
    grabPointsDB[73].pointsPerSec = 4000;
    grabPointsDB[74].pointsPerGrab = 3000;
    grabPointsDB[74].pointsPerSec = 4000;
    grabPointsDB[75].pointsPerGrab = 3000;
    grabPointsDB[75].pointsPerSec = 4000;
    grabPointsDB[76].pointsPerGrab = 3000;
    grabPointsDB[76].pointsPerSec = 4000;
    grabPointsDB[77].pointsPerGrab = 3000;
    grabPointsDB[77].pointsPerSec = 4000;
    grabPointsDB[78].pointsPerGrab = 3000;
    grabPointsDB[78].pointsPerSec = 4000;
    grabPointsDB[79].pointsPerGrab = 3000;
    grabPointsDB[79].pointsPerSec = 4000;
    grabPointsDB[80].pointsPerGrab = 3000;
    grabPointsDB[80].pointsPerSec = 4000;
    grabPointsDB[81].pointsPerGrab = 5000;
    grabPointsDB[81].pointsPerSec = 5000;
    grabPointsDB[82].pointsPerGrab = 5000;
    grabPointsDB[82].pointsPerSec = 5000;
    grabPointsDB[83].pointsPerGrab = 5000;
    grabPointsDB[83].pointsPerSec = 5000;
    grabPointsDB[84].pointsPerGrab = 5000;
    grabPointsDB[84].pointsPerSec = 5000;
}

} // namespace ssx::online::ssx3::game
