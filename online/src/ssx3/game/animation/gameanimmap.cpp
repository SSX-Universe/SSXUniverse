// Copied from SSX 3 (the decomp's src/animation/gameanimmap.cpp).
#include "common.h"
#include "animation/gameanimmap.h"
#include "bx/hashname.h"
#include <stdlib.h>
#include <string.h>
#include "ai/rideranim.h"
#include "animation/animdatabase.h"
#include "worldpainter/worldpainterlayer.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// .sdata
unsigned int* gameanimcmphack = 0;
cGameAnimMap* cGameAnimMap::TheGameAnimMap = 0;
tAnimID kAnimIDInvalid(-1, -1);
tAnimID D_004A4C08(-1, -1);

// The game animation names that GameAnimNames points at.

int gameanimcmp(const void* a, const void* b)
{
    int slotA = *static_cast<const int*>(a);
    int slotB = *static_cast<const int*>(b);
    return gameanimcmphack[slotA] < gameanimcmphack[slotB] ? -1 : 1;
}

cGameAnimMap::cGameAnimMap()
{
    TheGameAnimMap = this;
}

cGameAnimMap::~cGameAnimMap()
{
    TheGameAnimMap = 0;
}

void cGameAnimMap::initMap()
{
    for (int i = 0; i < kGAD_Num; i++) {
        GameAnimHashes[i] = GetHashValue32(GameAnimNames[i]);
        GameAnimSort[i] = i;
    }
    gameanimcmphack = GameAnimHashes;
    qsort(GameAnimSort, kGAD_Num, sizeof(GameAnimSort[0]), gameanimcmp);
    gameanimcmphack = 0;
    memset(GameAnimMap, -1, sizeof(GameAnimMap));
}

int cGameAnimMap::lookupGAD(unsigned int hash)
{
    int low = 0;
    int high = kGAD_Num;
    while (low < high) {
        int middle = (low + high) / 2;
        int slot = GameAnimSort[middle];
        unsigned int slotHash = GameAnimHashes[slot];
        if (hash == slotHash) {
            return slot;
        }
        if (hash < slotHash) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return -1;
}

void cGameAnimMap::setMap(unsigned int hash, tAnimID anim)
{
    int slot = lookupGAD(hash);
    if (slot >= 0) {
        GameAnimMap[slot] = anim;
    }
}

// Filling the ID through a reference gives retail's read-modify-write of both bit-fields.
static inline void setAnimID(tAnimID& id, int sourceID, int animID)
{
    id.SourceID = sourceID;
    id.AnimID = animID;
}

void cGameAnimMap::addSource(int sourceID, cAdfDataSource* source)
{
    for (int i = 0; i < source->getNumAnims(); i++) {
        tAnimID anim;
        setAnimID(anim, sourceID, i);
        setMap(source->getHashName(i), anim);
    }
}

void cGameAnimMap::remSource(cAdfDataSource* source)
{
    for (int i = 0; i < source->getNumAnims(); i++) {
        setMap(source->getHashName(i), kAnimIDInvalid);
    }
}

const char* cGameAnimMap::getAnimName(tAnimID anim)
{
    for (int i = 0; i < kGAD_Num; i++) {
        if (anim == GameAnimMap[i]) {
            return GameAnimNames[i];
        }
    }
    return "";
}

// PSP name: the PSP class has a void testResolve() after remSource; it is empty on the PS2.
void cGameAnimMap::testResolve() {}

char* func_003150B8(char* buffer, ...)
{
    return buffer;
}

// The static initialiser, which GCC builds from the region type above and cfm_sav.h's colours. Its symbol
// and its $I stub (func_00315A00) get these names through config/static_inits.txt.

float cRiderAnimBase::getFrameRateFactor() const
{
    return FrameRateFactor;
}

uint64_t cRiderAnimBase::getGraftingMask() const
{
    return GraftingMask;
}

const tPose& cRiderAnimBase::getOrientationOffset() const
{
    return OrientationOffset;
}

bool cRiderAnimBase::isFlipped() const
{
    return IsFlipped;
}

void cRiderAnimBase::setOrientationOffset(const tPose& offset)
{
    OrientationOffset = offset;
}

void cRiderAnimBase::setGraftingMask(uint64_t mask)
{
    GraftingMask = mask;
}

void tAnimChanFlags::moveFlag(int bit)
{
    uint64_t mask = 1ULL << bit;
    uint64_t moved = mask & Unknown0;
    Unknown0 &= ~mask;
    Unknown8 |= moved;
}

bool tAnimChanFlags::isSet(int bit) const
{
    uint64_t mask = 1ULL << bit;
    return (Unknown0 & mask) != 0;
}

// Defined at the end of the file, after the functions that read it: defined above them, GCC sees the
// initialiser and compiles them differently (the linked build takes the data from the asm piece).
const char* const cGameAnimMap::GameAnimNames[kGAD_Num] = {"G_GATEROCK", "G_SIT_CYC", "G_SIT_INTO_CRUISE", "FL_STAND_CYC", "FL_CRUISE_INTO_STAND", "RNORM_FWD_CYC", "RNORM_TURN_TS_1_CYC", "RNORM_TURN_TS_2_CYC", "RNORM_TURN_HS_1_CYC", "RNORM_TURN_HS_2_CYC", "RCROUCH_FWD_CYC", "RCROUCH_TURN_TS_1_CYC", "RCROUCH_TURN_TS_2_CYC", "RCROUCH_TURN_HS_1_CYC", "RCROUCH_TURN_HS_2_CYC", "RCROUCHSLOW_FWD_CYC", "RCROUCHSLOW_TURN_TS_CYC", "RCROUCHSLOW_TURN_HS_CYC", "RFAST_FWD_CYC", "RFAST_TURN_TS_1_CYC", "RFAST_TURN_TS_2_CYC", "RFAST_TURN_HS_1_CYC", "RFAST_TURN_HS_2_CYC", "RAIR_CROUCH_CYC", "RAIR_NORM_CYC", "RAIR_TS_CYC", "RAIR_HS_CYC", "RICE_FWD_CYC", "RICECROUCH_FWD_CYC", "RICE_TS_1_CYC", "RICE_TS_2_CYC", "RICE_HS_1_CYC", "RICE_HS_2_CYC", "R_BRAKE_FWD_CYC", "R_BRAKE_TS2_CYC", "R_BRAKE_TS_STOP_CYC", "R_BRAKE_HS2_CYC", "R_BRAKE_HS_STOP_CYC", "R_SWITCH", "R_GET_GOING", "R_BUCKLEOFF", "RNORM_BOB_HS_1_CYC", "RNORM_BOB_TS_1_CYC", "BP_NOSE_SWITCH", "BP_NOSE_INTO", "BP_NOSE_LAND", "BP_NOSE_OLLIE", "BP_NOSE_OUTOF", "BP_NOSE_CYC", "BP_NOSE_BAL_FWD_CYC", "BP_NOSE_BAL_BWD_CYC", "BP_NOSE_PIVOT_L", "BP_NOSE_PIVOT_R", "BP_TAIL_SWITCH", "BP_TAIL_INTO", "BP_TAIL_LAND", "BP_TAIL_OLLIE", "BP_TAIL_OUTOF", "BP_TAIL_CYC", "BP_TAIL_BAL_FWD_CYC", "BP_TAIL_BAL_BWD_CYC", "BP_TAIL_PIVOT_L", "BP_TAIL_PIVOT_R", "RS_FWD_CYC", "RS_BAL_L_CYC", "RS_BAL_R_CYC", "RSFS_FWD_CYC", "RSFS_BAL_L_CYC", "RSFS_BAL_R_CYC", "RSBS_FWD_CYC", "RSBS_BAL_L_CYC", "RSBS_BAL_R_CYC", "RSREG_INTO_FS", "RSREG_INTO_BS", "RSFS_INTO_REG", "RSFAKIE_INTO_FS", "RSFAKIE_INTO_BS", "RSBS_INTO_REG", "B_FROM_BEHIND", "B_FROM_FRONT", "B_FROM_TS", "B_HARD_FROM_TS", "B_FROM_HS", "B_HARD_FROM_HS", "L_NORMAL", "L_MEDIUM", "L_MEDIUM_2", "L_HARD", "L_SWITCH", "L_SWITCH_HARD", "L_RS_NORMAL", "L_RSBS_NORMAL", "L_RSFS_NORMAL", "L_SPIN_180_CCW", "L_SPIN_180_CW", "PW_JUMP", "PW_SPIN_BS", "PW_SPIN_FS", "PW_FLIP_BWD", "PW_FLIP_FWD", "PW_MISTY_BS", "PW_MISTY_FS", "PW_RODEO_BS", "PW_RODEO_FS", "PW_RS_SPIN_BS", "PW_RS_SPIN_FS", "PW_RS_FLIP_BWD", "PW_RS_FLIP_FWD", "PW_RSBS", "PW_RSBS_SPIN_BS", "PW_RSBS_SPIN_FS", "PW_RSBS_FLIP_BWD", "PW_RSBS_FLIP_FWD", "PW_RSFS", "PW_RSFS_SPIN_BS", "PW_RSFS_SPIN_FS", "PW_RSFS_FLIP_BWD", "PW_RSFS_FLIP_FWD", "A_INTO_AIR", "A_INTO_SPIN_BS", "A_INTO_SPIN_FS", "A_INTO_FLIP_BWD", "A_INTO_FLIP_FWD", "A_INTO_MISTY_BS", "A_INTO_MISTY_FS", "A_INTO_RODEO_BS", "A_INTO_RODEO_FS", "A_INTO_RSBS_AIR", "A_INTO_RSBS_SPIN_BS", "A_INTO_RSBS_SPIN_FS", "A_INTO_RSBS_FLIP_BWD", "A_INTO_RSBS_FLIP_FWD", "A_INTO_RSFS_AIR", "A_INTO_RSFS_SPIN_BS", "A_INTO_RSFS_SPIN_FS", "A_INTO_RSFS_FLIP_BWD", "A_INTO_RSFS_FLIP_FWD", "A_CYC_1", "A_CYC_2", "A_SWITCH", "A_SPIN_BS_CYC", "A_SPIN_FS_CYC", "A_FLIP_BWD_CYC", "A_FLIP_FWD_CYC", "A_MISTY_BS_CYC", "A_MISTY_FS_CYC", "A_RODEO_BS_CYC", "A_RODEO_FS_CYC", "A_OUTOF_AIR", "A_OUTOF_SPIN_BS", "A_OUTOF_SPIN_FS", "A_OUTOF_FLIP_BWD", "A_OUTOF_FLIP_FWD", "A_OUTOF_MISTY_BS", "A_OUTOF_MISTY_FS", "A_OUTOF_RODEO_BS", "A_OUTOF_RODEO_FS", "AADJ_INTO_ROT_L", "AADJ_INTO_ROT_R", "AADJ_INTO_ROT_BWD", "AADJ_INTO_ROT_FWD", "AADJ_INTO_ROT_BWDL", "AADJ_INTO_ROT_BWDR", "AADJ_INTO_ROT_FWDL", "AADJ_INTO_ROT_FWDR", "AADJ_ROT_L_CYC", "AADJ_ROT_R_CYC", "AADJ_ROT_BWD_CYC", "AADJ_ROT_FWD_CYC", "AADJ_ROT_BWDL_CYC", "AADJ_ROT_BWDR_CYC", "AADJ_ROT_FWDL_CYC", "AADJ_ROT_FWDR_CYC", "G_CHICKEN_SALAD", "G_INDY", "G_LEIN", "G_MELANCHOLY", "G_METHOD", "G_MUTE", "G_NOSE_GRAB", "G_SEATBELT", "G_SHIFTY", "G_SPAGHETTI", "G_STALEFISH", "G_STALEMASKY", "G_STIFFY", "G_SWISS_CHEESE", "G_TAIL_GRAB", "G_INDY_CYC", "G_MUTE_CYC", "G_METHOD_CYC", "G_STALEFISH_CYC", "G_NOSE_GRAB_CYC", "G_TAIL_GRAB_CYC", "TW_CHICKEN_SALAD", "TW_INDY", "TW_LEIN", "TW_MELANCHOLY", "TW_METHOD", "TW_MUTE", "TW_NOSE_GRAB", "TW_SEATBELT", "TW_SHIFTY", "TW_SPAGHETTI", "TW_STALEFISH", "TW_STALEMASKY", "TW_STIFFY", "TW_SWISS_CHEESE", "TW_TAIL_GRAB", "TW_INDY_CYC", "TW_MUTE_CYC", "TW_METHOD_CYC", "TW_STALEFISH_CYC", "TW_NOSE_GRAB_CYC", "TW_TAIL_GRAB_CYC", "UBER_INDY_1_L1", "UBER_INDY_1_L2", "UBER_INDY_1_L3", "UBER_INDY_2_L1", "UBER_INDY_2_L2", "UBER_INDY_2_L3", "UBER_METHOD_1_L1", "UBER_METHOD_1_L2", "UBER_METHOD_1_L3", "UBER_METHOD_2_L1", "UBER_METHOD_2_L2", "UBER_METHOD_2_L3", "UBER_MUTE_1_L1", "UBER_MUTE_1_L2", "UBER_MUTE_1_L3", "UBER_MUTE_2_L1", "UBER_MUTE_2_L2", "UBER_MUTE_2_L3", "UBER_STALEFISH_1_L1", "UBER_STALEFISH_1_L2", "UBER_STALEFISH_1_L3", "UBER_STALEFISH_2_L1", "UBER_STALEFISH_2_L2", "UBER_STALEFISH_2_L3", "UBER_NOSEGRAB_1_L1", "UBER_NOSEGRAB_1_L2", "UBER_NOSEGRAB_1_L3", "UBER_NOSEGRAB_2_L1", "UBER_NOSEGRAB_2_L2", "UBER_NOSEGRAB_2_L3", "UBER_TAILGRAB_1_L1", "UBER_TAILGRAB_1_L2", "UBER_TAILGRAB_1_L3", "UBER_TAILGRAB_2_L1", "UBER_TAILGRAB_2_L2", "UBER_TAILGRAB_2_L3", "UBER_TAIL_MAC", "UBER_TAIL_GROMMET", "UBER_TAIL_ELISE", "UBER_TAIL_KAORI", "UBER_TAIL_PSYMON", "UBER_NOSE_DEITER", "UBER_NOSE_MOBY", "UBER_NOSE_AERIEL", "UBER_NOSE_ROCO", "UBER_NOSE_ZOE", "UBER_NOSE_SKELETON", "UBER_NOSE_STRETCH", "UBER_NOSE_BEAVER", "UBER_TAIL_SNOWMAN", "UBER_INDY_1_L1_CYC", "UBER_INDY_1_L2_CYC", "UBER_INDY_1_L3_CYC", "UBER_INDY_2_L1_CYC", "UBER_INDY_2_L2_CYC", "UBER_INDY_2_L3_CYC", "UBER_METHOD_1_L1_CYC", "UBER_METHOD_1_L2_CYC", "UBER_METHOD_1_L3_CYC", "UBER_METHOD_2_L1_CYC", "UBER_METHOD_2_L2_CYC", "UBER_METHOD_2_L3_CYC", "UBER_MUTE_1_L1_CYC", "UBER_MUTE_1_L2_CYC", "UBER_MUTE_1_L3_CYC", "UBER_MUTE_2_L1_CYC", "UBER_MUTE_2_L2_CYC", "UBER_MUTE_2_L3_CYC", "UBER_STALEFISH_1_L1_CYC", "UBER_STALEFISH_1_L2_CYC", "UBER_STALEFISH_1_L3_CYC", "UBER_STALEFISH_2_L1_CYC", "UBER_STALEFISH_2_L2_CYC", "UBER_STALEFISH_2_L3_CYC", "UBER_NOSEGRAB_1_L1_CYC", "UBER_NOSEGRAB_1_L2_CYC", "UBER_NOSEGRAB_1_L3_CYC", "UBER_NOSEGRAB_2_L1_CYC", "UBER_NOSEGRAB_2_L2_CYC", "UBER_NOSEGRAB_2_L3_CYC", "UBER_TAILGRAB_1_L1_CYC", "UBER_TAILGRAB_1_L2_CYC", "UBER_TAILGRAB_1_L3_CYC", "UBER_TAILGRAB_2_L1_CYC", "UBER_TAILGRAB_2_L2_CYC", "UBER_TAILGRAB_2_L3_CYC", "UBER_TAIL_MAC_CYC", "UBER_TAIL_GROMMET_CYC", "UBER_TAIL_ELISE_CYC", "UBER_TAIL_KAORI_CYC", "UBER_TAIL_PSYMON_CYC", "UBER_NOSE_DEITER_CYC", "UBER_NOSE_MOBY_CYC", "UBER_NOSE_AERIEL_CYC", "UBER_NOSE_ROCO_CYC", "UBER_NOSE_ZOE_CYC", "UBER_NOSE_SKELETON_CYC", "UBER_NOSE_STRETCH_CYC", "UBER_NOSE_BEAVER_CYC", "UBER_TAIL_SNOWMAN_CYC", "REACT_NEG", "REACT_NEG_2", "REACT_NEG_3", "REACT_NEG_4", "REACT_NEG_5", "REACT_POS", "REACT_POS_2", "REACT_POS_3", "REACT_POS_4", "REACT_POS_5", "HEADCHECK_HS", "HEADCHECK_TS", "BLOCK", "PUNCH_TS", "PUNCH_HS", "BLOCK_CYC", "PUNCH_TS_CYC", "PUNCH_HS_CYC", "TAUNT_BWD", "TAUNT_BWD_2", "TAUNT_BWD_3", "TAUNT_BWD_4", "TAUNT_HS", "TAUNT_HS_2", "TAUNT_HS_3", "TAUNT_HS_4", "TAUNT_TS", "TAUNT_TS_2", "TAUNT_TS_3", "TAUNT_TS_4", "HPTS_INTO", "HPTS_BAL_THROUGH", "HPTS_BAL_REFLECT", "HPTS_TRANS_REFLECT", "HPTS_EXITBAL_THROUGH", "HPTS_EXITBAL_REFLECT", "HPHS_INTO", "HPHS_BAL_THROUGH", "HPHS_BAL_REFLECT", "HPHS_TRANS_REFLECT", "HPHS_EXITBAL_THROUGH", "HPHS_EXITBAL_REFLECT", "RSBS_INTO_FS_GRIND1", "RSREG_INTO_FS_GRIND1", "RSFAKIE_INTO_FS_GRIND1", "RSFS_INTO_FS_GRIND1", "RSFS_GRIND1_CYC", "RSFS_GRIND1_BAL_L", "RSFS_GRIND1_BAL_R", "RSFS_GRIND1_LAND", "RSFS_OUTOF_GRIND1", "RSBS_INTO_FS_GRIND2", "RSREG_INTO_FS_GRIND2", "RSFAKIE_INTO_FS_GRIND2", "RSFS_INTO_FS_GRIND2", "RSFS_GRIND2_CYC", "RSFS_GRIND2_BAL_L", "RSFS_GRIND2_BAL_R", "RSFS_GRIND2_LAND", "RSFS_OUTOF_GRIND2", "RSBS_INTO_FS_GRIND3", "RSREG_INTO_FS_GRIND3", "RSFAKIE_INTO_FS_GRIND3", "RSFS_INTO_FS_GRIND3", "RSFS_GRIND3_CYC", "RSFS_GRIND3_BAL_L", "RSFS_GRIND3_BAL_R", "RSFS_GRIND3_LAND", "RSFS_OUTOF_GRIND3", "RSBS_INTO_FS_GRIND4", "RSREG_INTO_FS_GRIND4", "RSFAKIE_INTO_FS_GRIND4", "RSFS_INTO_FS_GRIND4", "RSFS_GRIND4_CYC", "RSFS_GRIND4_BAL_L", "RSFS_GRIND4_BAL_R", "RSFS_GRIND4_LAND", "RSFS_OUTOF_GRIND4", "WH_GRND_FROM_LEFT_TO_ROLL_RIGHT_SIDE", "WH_GRND_FROM_RIGHT_TO_ROLL_LEFT_SIDE", "WH_GRND_FROM_BACK_TO_ROLL_FWD", "WH_GRND_FROM_BACK_TO_FWD_FACE_DOWN", "WH_GRND_FROM_FRONT_LOW_TO_CARTWHEEL_FWD", "WH_GRND_FROM_FRONT_TO_CARTWHEEL_BWD", "WH_GRND_FROM_FRONT_TO_FWD_FACE_UP", "WH_GRND_FROM_FRONT_TO_BWD_FACE_UP", "WH_GRND_FROM_FRONT_TO_ROLL_BWD", "WH_GRND_FROM_FRONT_TO_BWD_FACE_DOWN", "WH_AIR_FROM_LEFT_TO_ROLL_RIGHT_SIDE", "WH_AIR_FROM_RIGHT_TO_ROLL_LEFT_SIDE", "WH_AIR_FROM_BACK_TO_ROLL_FWD", "WH_AIR_FROM_BACK_TO_FWD_FACE_DOWN", "WH_AIR_FROM_FRONT_LOW_TO_CARTWHEEL_FWD", "WH_AIR_FROM_FRONT_TO_BWD_FACE_UP", "WH_AIR_FROM_FRONT_TO_BWD_FACE_DOWN", "WH_AIR_FROM_FRONT_TO_ROLL_BWD", "WH_AIR_FROM_FRONT_TO_CARTWHEEL_BWD", "WH_AIR_FROM_FRONT_TO_FWD_FACE_UP", "WH_LAND_TILT_FWD_TO_FWD_FACE_DOWN", "WH_LAND_TILT_BWD_TO_BWD_FACE_DOWN", "WH_LAND_ON_HEAD_TO_ROLL_FWD", "WH_LAND_ON_FEET_TO_CARTWHEEL_FWD", "WH_LAND_ON_FEET_TO_BWD_FACE_UP", "WH_LAND_ON_FEET_TO_FWD_FACE_DOWN", "WH_LAND_ON_FACE_TO_FWD_FACE_DOWN", "WH_LAND_ON_BACK_TO_FWD_FACE_UP", "WH_LAND_ON_LEFT_TO_ROLL_LEFT_SIDE", "WH_LAND_ON_RIGHT_TO_ROLL_RIGHT_SIDE", "WH_BP_NOSE_FWD_TO_FWD_FACE_DOWN", "WH_BP_TAIL_BWD_TO_FWD_FACE_UP", "WH_LB_FROM_FRONT_LOW_TO_FWD_FACE_DOWN", "WH_NB_FWD_FACE_DOWN", "WG_ROLL_RIGHT_SIDE", "WG_ROLL_LEFT_SIDE", "WG_ROLL_FWD", "WG_ROLL_BWD", "WG_CARTWHEEL_FWD", "WG_CARTWHEEL_BWD", "WG_FWD_FACE_DOWN", "WG_BWD_FACE_DOWN", "WG_FWD_FACE_UP", "WG_BWD_FACE_UP", "WG_NB_FWD_FACE_DOWN", "WGI_FWD_FACE_DOWN", "WGI_BWD_FACE_DOWN", "WGI_FWD_FACE_UP", "WGI_BWD_FACE_UP", "WGI_NB_FWD_FACE_DOWN", "WA_ROLL_RIGHT_SIDE", "WA_ROLL_LEFT_SIDE", "WA_ROLL_FWD", "WA_ROLL_BWD", "WA_CARTWHEEL_FWD", "WA_CARTWHEEL_BWD", "WA_FWD_FACE_DOWN", "WA_FWD_FACE_UP", "WA_BWD_FACE_DOWN", "WA_BWD_FACE_UP", "WA_NB_FWD_FACE_DOWN", "WGR_FROM_ROLL_RIGHT_SIDE", "WGR_FROM_ROLL_LEFT_SIDE", "WGR_FROM_ROLL_FWD", "WGR_FROM_ROLL_BWD", "WGR_FROM_CARTWHEEL_FWD", "WGR_FROM_CARTWHEEL_BWD", "WGR_FROM_FWD_FACE_DOWN", "WGR_FROM_BWD_FACE_DOWN", "WGR_FROM_FWD_FACE_UP", "WGR_FROM_BWD_FACE_UP", "WAR_FROM_ROLL_RIGHT_SIDE", "WAR_FROM_ROLL_LEFT_SIDE", "WAR_FROM_ROLL_FWD", "WAR_FROM_ROLL_BWD", "WAR_FROM_CARTWHEEL_FWD", "WAR_FROM_CARTWHEEL_BWD", "WAR_FROM_FWD_FACE_DOWN", "WAR_FROM_FWD_FACE_UP", "WAR_FROM_BWD_FACE_DOWN", "WAR_FROM_BWD_FACE_UP", "WS_NB_FWD_FACE_DOWN", "WS_FWD_FACE_DOWN", "SH_STOP_CYC", "SH_UP_CYC", "SH_DOWN_CYC", "SH_LEFT_CYC", "SH_RIGHT_CYC", "SH_FWD_CYC", "SH_BWD_CYC", "ST_STOP_CYC", "ST_UP_CYC", "ST_DOWN_CYC", "ST_LEFT_CYC", "ST_RIGHT_CYC", "ST_FWD_CYC", "ST_BWD_CYC", "SL_STOP_CYC", "SL_UP_CYC", "SL_DOWN_CYC", "SL_LEFT_CYC", "SL_RIGHT_CYC", "SL_FWD_CYC", "SL_BWD_CYC", "FE_A_CYC", "FE_GEAR_ELISE_CYC", "FE_GEAR_MOBY_CYC", "FE_GEAR_MAC_CYC", "FE_GEAR_GROMMET_CYC", "FE_GEAR_ZOE_CYC", "FE_GEAR_KAORI_CYC", "FE_GEAR_ARIELLE_CYC", "FE_GEAR_PSYMON_CYC", "FE_GEAR_DEITER_CYC", "FE_GEAR_ROCCO_CYC", "FE_CHARSEL_ALLEGRA", "FE_CHARSEL_ELISE", "FE_CHARSEL_GRIFF", "FE_CHARSEL_KAORI", "FE_CHARSEL_MAC", "FE_CHARSEL_MOBY", "FE_CHARSEL_NATE", "FE_CHARSEL_PSYMON", "FE_CHARSEL_VIGGO", "FE_CHARSEL_ZOE"};

// Defined at the end of the file, after the functions that read it (the linked build takes it from the asm piece).
// The blend priority of each rider animation sequencer (tAIAnimSequencerID, kSEQR_Num of them).
extern const int kSequencerPriority[6] = {3, 2, 1, 0, 0, 0};

} // namespace ssx::online::ssx3::game
