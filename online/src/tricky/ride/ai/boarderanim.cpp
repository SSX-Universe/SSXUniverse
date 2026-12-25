// Copied from SSX Tricky's decomp (ai/boarderanim.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/motionstates.h"
#include "ai/boarder.h"
#include "outside.h"
#include "math/eamath.h"
#include "ai/boardersequence.h"
#include "bx/bxutil.h"
#include "ai/boarderanim.h"
#include "ai/gameanimdata.h"
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
extern int gAnimMapReady;

// The tables initAnimMap fills, by tAIAnimID; gRiderSequenceInfo[id].Kind says which one a sequence is in. Descriptive names.
static tRiderSequenceVariants gSequenceVariants[kAID_Num]; // KIND_RANDOM: its variants in gVariantAnims
static int gVariantAnims[49][3];                           // each variant's animation for each kind of board
static int gSequenceAnims[kAID_Num];                       // KIND_SINGLE: the animation
static int gBoardSequenceAnims[kAID_Num][3];               // KIND_BOARD: the animation for each kind of board
static int gRiderSequenceAnims[kAID_Num][RIDER_COUNT];     // KIND_RIDER: the animation for each rider

int mapAIDToGAD(int id, cBoarder* rider)
{
    tRiderSequenceKind kind = gRiderSequenceInfo[id].Kind;
    if (kind == KIND_BOARD) {
        return gBoardSequenceAnims[id][rider->BoardKind];
    } else if (kind == KIND_RIDER) {
        if (rider->Entry->AnimRider < RIDER_COUNT) {
            return gRiderSequenceAnims[id][rider->Entry->AnimRider];
        }
        return kGAD_Invalid;
    } else if (kind == KIND_RANDOM) {
        tRiderSequenceVariants variants = gSequenceVariants[id];
        int variant = variants.First + _AIrand() % variants.Count;
        return gVariantAnims[variant][rider->BoardKind];
    }
    return gSequenceAnims[id];
}

// Descriptive names: each of these three says which animation a sequence plays: the same one for every rider, one for each kind
// of board (BX, freestyle, alpine), or one for each rider.
#define SET_ANIM(id, animation) \
    { \
        gSequenceAnims[id] = animation; \
        gRiderSequenceInfo[id].Kind = KIND_SINGLE; \
    }
#define SET_BOARD_ANIMS(id, animation0, animation1, animation2) \
    { \
        gBoardSequenceAnims[id][0] = animation0; \
        gBoardSequenceAnims[id][1] = animation1; \
        gBoardSequenceAnims[id][2] = animation2; \
        gRiderSequenceInfo[id].Kind = KIND_BOARD; \
    }
#define SET_RIDER_ANIMS(id, animation0, animation1, animation2, animation3, animation4, animation5, animation6, animation7, \
                        animation8, animation9, animation10, animation11) \
    { \
        gRiderSequenceAnims[id][0] = animation0; \
        gRiderSequenceAnims[id][1] = animation1; \
        gRiderSequenceAnims[id][2] = animation2; \
        gRiderSequenceAnims[id][3] = animation3; \
        gRiderSequenceAnims[id][4] = animation4; \
        gRiderSequenceAnims[id][5] = animation5; \
        gRiderSequenceAnims[id][6] = animation6; \
        gRiderSequenceAnims[id][7] = animation7; \
        gRiderSequenceAnims[id][8] = animation8; \
        gRiderSequenceAnims[id][9] = animation9; \
        gRiderSequenceAnims[id][10] = animation10; \
        gRiderSequenceAnims[id][11] = animation11; \
        gRiderSequenceInfo[id].Kind = KIND_RIDER; \
    }

// Descriptive name: adds a variant to a sequence that has several.
#define ADD_VARIANT(variant, id, animation0, animation1, animation2) \
    { \
        gVariantAnims[variant][0] = animation0; \
        gVariantAnims[variant][1] = animation1; \
        gVariantAnims[variant][2] = animation2; \
        if (gSequenceVariants[id].Count == 0) { \
            gRiderSequenceInfo[id].Kind = KIND_RANDOM; \
            gSequenceVariants[id].First = variant; \
        } \
        gSequenceVariants[id].Count++; \
        variant++; \
    }

void initAnimMap()
{
    SET_ANIM(kAID_SG_FREERIDEAMBIENT, kGAD_cmSG_FREERIDEAMBIENT);
    SET_ANIM(kAID_FL_FINISHCYCLE, kGAD_cmFL_FINISHCYCLE);
    SET_ANIM(kAID_Mac_Vgari, kGAD_scrMac_Vgari);
    SET_ANIM(kAID_Mac_Vsnow, kGAD_scrMac_Vsnow);
    SET_ANIM(kAID_Mac_Velys, kGAD_scrMac_Velys);
    SET_ANIM(kAID_Mac_Vmesa, kGAD_scrMac_Vmesa);
    SET_ANIM(kAID_Mac_Vmerc, kGAD_scrMac_Vmerc);
    SET_ANIM(kAID_Mac_Vtoky, kGAD_scrMac_Vtoky);
    SET_ANIM(kAID_Mac_Valoh, kGAD_scrMac_Valoh);
    SET_ANIM(kAID_Mac_Valas, kGAD_scrMac_Valas);
    SET_ANIM(kAID_Mac_Vuntr, kGAD_scrMac_Vuntr);
    SET_ANIM(kAID_Mac_Vpipe, kGAD_scrMac_Vpipe);
    SET_ANIM(kAID_Edd_Vgari, kGAD_scrEdd_Vgari);
    SET_ANIM(kAID_Edd_Vsnow, kGAD_scrEdd_Vsnow);
    SET_ANIM(kAID_Edd_Velys, kGAD_scrEdd_Velys);
    SET_ANIM(kAID_Edd_Vmesa, kGAD_scrEdd_Vmesa);
    SET_ANIM(kAID_Edd_Vmerc, kGAD_scrEdd_Vmerc);
    SET_ANIM(kAID_Edd_Vtoky, kGAD_scrEdd_Vtoky);
    SET_ANIM(kAID_Edd_Valoh, kGAD_scrEdd_Valoh);
    SET_ANIM(kAID_Edd_Valas, kGAD_scrEdd_Valas);
    SET_ANIM(kAID_Edd_Vuntr, kGAD_scrEdd_Vuntr);
    SET_ANIM(kAID_Edd_Vpipe, kGAD_scrEdd_Vpipe);
    SET_ANIM(kAID_Psy_Vgari, kGAD_scrPsy_Vgari);
    SET_ANIM(kAID_Psy_Vsnow, kGAD_scrPsy_Vsnow);
    SET_ANIM(kAID_Psy_Velys, kGAD_scrPsy_Velys);
    SET_ANIM(kAID_Psy_Vmesa, kGAD_scrPsy_Vmesa);
    SET_ANIM(kAID_Psy_Vmerc, kGAD_scrPsy_Vmerc);
    SET_ANIM(kAID_Psy_Vtoky, kGAD_scrPsy_Vtoky);
    SET_ANIM(kAID_Psy_Valoh, kGAD_scrPsy_Valoh);
    SET_ANIM(kAID_Psy_Valas, kGAD_scrPsy_Valas);
    SET_ANIM(kAID_Psy_Vuntr, kGAD_scrPsy_Vuntr);
    SET_ANIM(kAID_Psy_Vpipe, kGAD_scrPsy_Vpipe);
    SET_ANIM(kAID_Mob_Vgari, kGAD_scrMob_Vgari);
    SET_ANIM(kAID_Mob_Vsnow, kGAD_scrMob_Vsnow);
    SET_ANIM(kAID_Mob_Velys, kGAD_scrMob_Velys);
    SET_ANIM(kAID_Mob_Vmesa, kGAD_scrMob_Vmesa);
    SET_ANIM(kAID_Mob_Vmerc, kGAD_scrMob_Vmerc);
    SET_ANIM(kAID_Mob_Vtoky, kGAD_scrMob_Vtoky);
    SET_ANIM(kAID_Mob_Valoh, kGAD_scrMob_Valoh);
    SET_ANIM(kAID_Mob_Valas, kGAD_scrMob_Valas);
    SET_ANIM(kAID_Mob_Vuntr, kGAD_scrMob_Vuntr);
    SET_ANIM(kAID_Mob_Vpipe, kGAD_scrMob_Vpipe);
    SET_ANIM(kAID_Mar_Vgari, kGAD_scrMar_Vgari);
    SET_ANIM(kAID_Mar_Vsnow, kGAD_scrMar_Vsnow);
    SET_ANIM(kAID_Mar_Velys, kGAD_scrMar_Velys);
    SET_ANIM(kAID_Mar_Vmesa, kGAD_scrMar_Vmesa);
    SET_ANIM(kAID_Mar_Vmerc, kGAD_scrMar_Vmerc);
    SET_ANIM(kAID_Mar_Vtoky, kGAD_scrMar_Vtoky);
    SET_ANIM(kAID_Mar_Valoh, kGAD_scrMar_Valoh);
    SET_ANIM(kAID_Mar_Valas, kGAD_scrMar_Valas);
    SET_ANIM(kAID_Mar_Vuntr, kGAD_scrMar_Vuntr);
    SET_ANIM(kAID_Mar_Vpipe, kGAD_scrMar_Vpipe);
    SET_ANIM(kAID_Eli_Vgari, kGAD_scrEli_Vgari);
    SET_ANIM(kAID_Eli_Vsnow, kGAD_scrEli_Vsnow);
    SET_ANIM(kAID_Eli_Velys, kGAD_scrEli_Velys);
    SET_ANIM(kAID_Eli_Vmesa, kGAD_scrEli_Vmesa);
    SET_ANIM(kAID_Eli_Vmerc, kGAD_scrEli_Vmerc);
    SET_ANIM(kAID_Eli_Vtoky, kGAD_scrEli_Vtoky);
    SET_ANIM(kAID_Eli_Valoh, kGAD_scrEli_Valoh);
    SET_ANIM(kAID_Eli_Valas, kGAD_scrEli_Valas);
    SET_ANIM(kAID_Eli_Vuntr, kGAD_scrEli_Vuntr);
    SET_ANIM(kAID_Eli_Vpipe, kGAD_scrEli_Vpipe);
    SET_ANIM(kAID_Kao_Vgari, kGAD_scrKao_Vgari);
    SET_ANIM(kAID_Kao_Vsnow, kGAD_scrKao_Vsnow);
    SET_ANIM(kAID_Kao_Velys, kGAD_scrKao_Velys);
    SET_ANIM(kAID_Kao_Vmesa, kGAD_scrKao_Vmesa);
    SET_ANIM(kAID_Kao_Vmerc, kGAD_scrKao_Vmerc);
    SET_ANIM(kAID_Kao_Vtoky, kGAD_scrKao_Vtoky);
    SET_ANIM(kAID_Kao_Valoh, kGAD_scrKao_Valoh);
    SET_ANIM(kAID_Kao_Valas, kGAD_scrKao_Valas);
    SET_ANIM(kAID_Kao_Vuntr, kGAD_scrKao_Vuntr);
    SET_ANIM(kAID_Kao_Vpipe, kGAD_scrKao_Vpipe);
    SET_ANIM(kAID_JP_Vgari, kGAD_scrJP_Vgari);
    SET_ANIM(kAID_JP_Vsnow, kGAD_scrJP_Vsnow);
    SET_ANIM(kAID_JP_Velys, kGAD_scrJP_Velys);
    SET_ANIM(kAID_JP_Vmesa, kGAD_scrJP_Vmesa);
    SET_ANIM(kAID_JP_Vmerc, kGAD_scrJP_Vmerc);
    SET_ANIM(kAID_JP_Vtoky, kGAD_scrJP_Vtoky);
    SET_ANIM(kAID_JP_Valoh, kGAD_scrJP_Valoh);
    SET_ANIM(kAID_JP_Valas, kGAD_scrJP_Valas);
    SET_ANIM(kAID_JP_Vuntr, kGAD_scrJP_Vuntr);
    SET_ANIM(kAID_JP_Vpipe, kGAD_scrJP_Vpipe);
    SET_ANIM(kAID_See_Vgari, kGAD_scrSee_Vgari);
    SET_ANIM(kAID_See_Vsnow, kGAD_scrSee_Vsnow);
    SET_ANIM(kAID_See_Velys, kGAD_scrSee_Velys);
    SET_ANIM(kAID_See_Vmesa, kGAD_scrSee_Vmesa);
    SET_ANIM(kAID_See_Vmerc, kGAD_scrSee_Vmerc);
    SET_ANIM(kAID_See_Vtoky, kGAD_scrSee_Vtoky);
    SET_ANIM(kAID_See_Valoh, kGAD_scrSee_Valoh);
    SET_ANIM(kAID_See_Valas, kGAD_scrSee_Valas);
    SET_ANIM(kAID_See_Vuntr, kGAD_scrSee_Vuntr);
    SET_ANIM(kAID_See_Vpipe, kGAD_scrSee_Vpipe);
    SET_ANIM(kAID_Bro_Vgari, kGAD_scrBro_Vgari);
    SET_ANIM(kAID_Bro_Vsnow, kGAD_scrBro_Vsnow);
    SET_ANIM(kAID_Bro_Velys, kGAD_scrBro_Velys);
    SET_ANIM(kAID_Bro_Vmesa, kGAD_scrBro_Vmesa);
    SET_ANIM(kAID_Bro_Vmerc, kGAD_scrBro_Vmerc);
    SET_ANIM(kAID_Bro_Vtoky, kGAD_scrBro_Vtoky);
    SET_ANIM(kAID_Bro_Valoh, kGAD_scrBro_Valoh);
    SET_ANIM(kAID_Bro_Valas, kGAD_scrBro_Valas);
    SET_ANIM(kAID_Bro_Vuntr, kGAD_scrBro_Vuntr);
    SET_ANIM(kAID_Bro_Vpipe, kGAD_scrBro_Vpipe);
    SET_ANIM(kAID_Zoe_Vgari, kGAD_scrZoe_Vgari);
    SET_ANIM(kAID_Zoe_Vsnow, kGAD_scrZoe_Vsnow);
    SET_ANIM(kAID_Zoe_Velys, kGAD_scrZoe_Velys);
    SET_ANIM(kAID_Zoe_Vmesa, kGAD_scrZoe_Vmesa);
    SET_ANIM(kAID_Zoe_Vmerc, kGAD_scrZoe_Vmerc);
    SET_ANIM(kAID_Zoe_Vtoky, kGAD_scrZoe_Vtoky);
    SET_ANIM(kAID_Zoe_Valoh, kGAD_scrZoe_Valoh);
    SET_ANIM(kAID_Zoe_Valas, kGAD_scrZoe_Valas);
    SET_ANIM(kAID_Zoe_Vuntr, kGAD_scrZoe_Vuntr);
    SET_ANIM(kAID_Zoe_Vpipe, kGAD_scrZoe_Vpipe);
    SET_ANIM(kAID_Lut_Vgari, kGAD_scrLut_Vgari);
    SET_ANIM(kAID_Lut_Vsnow, kGAD_scrLut_Vsnow);
    SET_ANIM(kAID_Lut_Velys, kGAD_scrLut_Velys);
    SET_ANIM(kAID_Lut_Vmesa, kGAD_scrLut_Vmesa);
    SET_ANIM(kAID_Lut_Vmerc, kGAD_scrLut_Vmerc);
    SET_ANIM(kAID_Lut_Vtoky, kGAD_scrLut_Vtoky);
    SET_ANIM(kAID_Lut_Valoh, kGAD_scrLut_Valoh);
    SET_ANIM(kAID_Lut_Valas, kGAD_scrLut_Valas);
    SET_ANIM(kAID_Lut_Vuntr, kGAD_scrLut_Vuntr);
    SET_ANIM(kAID_Lut_Vpipe, kGAD_scrLut_Vpipe);
    SET_ANIM(kAID_SG_GLIDE1, kGAD_scrSG_GLIDE1);
    SET_ANIM(kAID_SG_MAD, kGAD_scrSG_MAD);
    SET_ANIM(kAID_SG_POLISHBOARD, kGAD_scrSG_POLISHBOARD);
    SET_ANIM(kAID_SG_TALK1, kGAD_scrSG_TALK1);
    SET_ANIM(kAID_SG_SITLEGSTRETCH, kGAD_scrSG_SITLEGSTRETCH);
    SET_ANIM(kAID_SG_BINDING, kGAD_scrSG_BINDING);
    SET_ANIM(kAID_SG_CROUCHING, kGAD_scrSG_CROUCHING);
    SET_ANIM(kAID_SG_TALKA1, kGAD_scrSG_TALKA1);
    SET_ANIM(kAID_SG_TALKA2, kGAD_scrSG_TALKA2);
    SET_ANIM(kAID_SG_TOUCHTOES, kGAD_scrSG_TOUCHTOES);
    SET_ANIM(kAID_SG_WALLSTRETCH1, kGAD_scrSG_WALLSTRETCH1);
    SET_ANIM(kAID_SG_WEIGHTSHIFT, kGAD_scrSG_WEIGHTSHIFT);
    SET_ANIM(kAID_SG_CROUCHSTRETCH, kGAD_scrSG_CROUCHSTRETCH);
    SET_ANIM(kAID_SG_POLISHBOARDWALL, kGAD_scrSG_POLISHBOARDWALL);
    SET_ANIM(kAID_SG_TWIST, kGAD_scrSG_TWIST);
    SET_ANIM(kAID_SG_TALKB1, kGAD_scrSG_TALKB1);
    SET_ANIM(kAID_SG_TALKB2, kGAD_scrSG_TALKB2);
    SET_ANIM(kAID_SG_TALK4, kGAD_scrSG_TALK4);
    SET_ANIM(kAID_SG_GLIDE2, kGAD_scrSG_GLIDE2);
    SET_ANIM(kAID_SG_SITNERVOUS, kGAD_scrSG_SITNERVOUS);
    SET_ANIM(kAID_SG_SQUATSTRETCH, kGAD_scrSG_SQUATSTRETCH);
    SET_ANIM(kAID_SG_STRETCH1, kGAD_scrSG_STRETCH1);
    SET_ANIM(kAID_SG_TALKC1, kGAD_scrSG_TALKC1);
    SET_ANIM(kAID_SG_TALKC2, kGAD_scrSG_TALKC2);
    SET_ANIM(kAID_FL_Common1, kGAD_scrFL_Common1);
    SET_ANIM(kAID_FL_Common2, kGAD_scrFL_Common2);
    SET_ANIM(kAID_FL_Common3, kGAD_scrFL_Common3);
    SET_ANIM(kAID_FL_Common4, kGAD_scrFL_Common4);
    SET_ANIM(kAID_FL_Common5, kGAD_scrFL_Common5);
    SET_ANIM(kAID_GAT_6COM1a, kGAD_scrGAT_6COM1a);
    SET_ANIM(kAID_GAT_6COM1b, kGAD_scrGAT_6COM1b);
    SET_ANIM(kAID_GAT_6COM1c, kGAD_scrGAT_6COM1c);
    SET_ANIM(kAID_GAT_6COM1d, kGAD_scrGAT_6COM1d);
    SET_ANIM(kAID_GAT_6COM1e, kGAD_scrGAT_6COM1e);
    SET_ANIM(kAID_GAT_6COM1f, kGAD_scrGAT_6COM1f);
    SET_ANIM(kAID_GAT_6COM2a, kGAD_scrGAT_6COM2a);
    SET_ANIM(kAID_GAT_6COM2b, kGAD_scrGAT_6COM2b);
    SET_ANIM(kAID_GAT_6COM2c, kGAD_scrGAT_6COM2c);
    SET_ANIM(kAID_GAT_6COM2d, kGAD_scrGAT_6COM2d);
    SET_ANIM(kAID_GAT_6COM2e, kGAD_scrGAT_6COM2e);
    SET_ANIM(kAID_GAT_6COM2f, kGAD_scrGAT_6COM2f);
    SET_ANIM(kAID_GAT_6COM3a, kGAD_scrGAT_6COM3a);
    SET_ANIM(kAID_GAT_6COM3b, kGAD_scrGAT_6COM3b);
    SET_ANIM(kAID_GAT_6COM3c, kGAD_scrGAT_6COM3c);
    SET_ANIM(kAID_GAT_6COM3d, kGAD_scrGAT_6COM3d);
    SET_ANIM(kAID_GAT_6COM3e, kGAD_scrGAT_6COM3e);
    SET_ANIM(kAID_GAT_6COM3f, kGAD_scrGAT_6COM3f);
    SET_ANIM(kAID_GAT_6COM4a, kGAD_scrGAT_6COM4a);
    SET_ANIM(kAID_GAT_6COM4b, kGAD_scrGAT_6COM4b);
    SET_ANIM(kAID_GAT_6COM4c, kGAD_scrGAT_6COM4c);
    SET_ANIM(kAID_GAT_6COM4d, kGAD_scrGAT_6COM4d);
    SET_ANIM(kAID_GAT_6COM4e, kGAD_scrGAT_6COM4e);
    SET_ANIM(kAID_GAT_6COM4f, kGAD_scrGAT_6COM4f);
    SET_ANIM(kAID_GAT_5COM1a, kGAD_scrGAT_5COM1a);
    SET_ANIM(kAID_GAT_5COM1b, kGAD_scrGAT_5COM1b);
    SET_ANIM(kAID_GAT_5COM1c, kGAD_scrGAT_5COM1c);
    SET_ANIM(kAID_GAT_5COM1d, kGAD_scrGAT_5COM1d);
    SET_ANIM(kAID_GAT_5COM1e, kGAD_scrGAT_5COM1e);
    SET_ANIM(kAID_GAT_5COM2a, kGAD_scrGAT_5COM2a);
    SET_ANIM(kAID_GAT_5COM2b, kGAD_scrGAT_5COM2b);
    SET_ANIM(kAID_GAT_5COM2c, kGAD_scrGAT_5COM2c);
    SET_ANIM(kAID_GAT_5COM2d, kGAD_scrGAT_5COM2d);
    SET_ANIM(kAID_GAT_5COM2e, kGAD_scrGAT_5COM2e);
    SET_ANIM(kAID_GAT_4COM1a, kGAD_scrGAT_4COM1a);
    SET_ANIM(kAID_GAT_4COM1b, kGAD_scrGAT_4COM1b);
    SET_ANIM(kAID_GAT_4COM1c, kGAD_scrGAT_4COM1c);
    SET_ANIM(kAID_GAT_4COM1d, kGAD_scrGAT_4COM1d);
    SET_ANIM(kAID_GAT_4COM2a, kGAD_scrGAT_4COM2a);
    SET_ANIM(kAID_GAT_4COM2b, kGAD_scrGAT_4COM2b);
    SET_ANIM(kAID_GAT_4COM2c, kGAD_scrGAT_4COM2c);
    SET_ANIM(kAID_GAT_4COM2d, kGAD_scrGAT_4COM2d);
    SET_ANIM(kAID_GAT_4COM3a, kGAD_scrGAT_4COM3a);
    SET_ANIM(kAID_GAT_4COM3b, kGAD_scrGAT_4COM3b);
    SET_ANIM(kAID_GAT_4COM3c, kGAD_scrGAT_4COM3c);
    SET_ANIM(kAID_GAT_4COM3d, kGAD_scrGAT_4COM3d);
    SET_ANIM(kAID_Mac_MAC_B1, kGAD_scrMac_MAC_B1);
    SET_ANIM(kAID_Mob_MAC_B1, kGAD_scrMob_MAC_B1);
    SET_ANIM(kAID_Mac_MAC_B2, kGAD_scrMac_MAC_B2);
    SET_ANIM(kAID_Mob_MAC_B2, kGAD_scrMob_MAC_B2);
    SET_ANIM(kAID_Mac_MAC_B3, kGAD_scrMac_MAC_B3);
    SET_ANIM(kAID_Kao_MAC_B3, kGAD_scrKao_MAC_B3);
    SET_ANIM(kAID_Mac_MAC_B4, kGAD_scrMac_MAC_B4);
    SET_ANIM(kAID_Kao_MAC_B4, kGAD_scrKao_MAC_B4);
    SET_ANIM(kAID_Edd_EDD_B1, kGAD_scrEdd_EDD_B1);
    SET_ANIM(kAID_Lut_EDD_B1, kGAD_scrLut_EDD_B1);
    SET_ANIM(kAID_Edd_EDD_B2, kGAD_scrEdd_EDD_B2);
    SET_ANIM(kAID_Lut_EDD_B2, kGAD_scrLut_EDD_B2);
    SET_ANIM(kAID_Edd_EDD_B3, kGAD_scrEdd_EDD_B3);
    SET_ANIM(kAID_Eli_EDD_B3, kGAD_scrEli_EDD_B3);
    SET_ANIM(kAID_Edd_EDD_B4, kGAD_scrEdd_EDD_B4);
    SET_ANIM(kAID_Eli_EDD_B4, kGAD_scrEli_EDD_B4);
    SET_ANIM(kAID_Psy_PSY_B1, kGAD_scrPsy_PSY_B1);
    SET_ANIM(kAID_Kao_PSY_B1, kGAD_scrKao_PSY_B1);
    SET_ANIM(kAID_Psy_PSY_B2, kGAD_scrPsy_PSY_B2);
    SET_ANIM(kAID_Kao_PSY_B2, kGAD_scrKao_PSY_B2);
    SET_ANIM(kAID_Psy_PSY_B3, kGAD_scrPsy_PSY_B3);
    SET_ANIM(kAID_Zoe_PSY_B3, kGAD_scrZoe_PSY_B3);
    SET_ANIM(kAID_Psy_PSY_B4, kGAD_scrPsy_PSY_B4);
    SET_ANIM(kAID_Zoe_PSY_B4, kGAD_scrZoe_PSY_B4);
    SET_ANIM(kAID_Mob_MOB_B1, kGAD_scrMob_MOB_B1);
    SET_ANIM(kAID_JP_MOB_B1, kGAD_scrJP_MOB_B1);
    SET_ANIM(kAID_Mob_MOB_B2, kGAD_scrMob_MOB_B2);
    SET_ANIM(kAID_JP_MOB_B2, kGAD_scrJP_MOB_B2);
    SET_ANIM(kAID_Mob_MOB_B3, kGAD_scrMob_MOB_B3);
    SET_ANIM(kAID_Zoe_MOB_B3, kGAD_scrZoe_MOB_B3);
    SET_ANIM(kAID_Mob_MOB_B4, kGAD_scrMob_MOB_B4);
    SET_ANIM(kAID_Zoe_MOB_B4, kGAD_scrZoe_MOB_B4);
    SET_ANIM(kAID_Mar_MAR_B1, kGAD_scrMar_MAR_B1);
    SET_ANIM(kAID_Eli_MAR_B1, kGAD_scrEli_MAR_B1);
    SET_ANIM(kAID_Mar_MAR_B2, kGAD_scrMar_MAR_B2);
    SET_ANIM(kAID_Eli_MAR_B2, kGAD_scrEli_MAR_B2);
    SET_ANIM(kAID_Mar_MAR_B3, kGAD_scrMar_MAR_B3);
    SET_ANIM(kAID_See_MAR_B3, kGAD_scrSee_MAR_B3);
    SET_ANIM(kAID_Mar_MAR_B4, kGAD_scrMar_MAR_B4);
    SET_ANIM(kAID_See_MAR_B4, kGAD_scrSee_MAR_B4);
    SET_ANIM(kAID_Eli_ELI_B1, kGAD_scrEli_ELI_B1);
    SET_ANIM(kAID_Mar_ELI_B1, kGAD_scrMar_ELI_B1);
    SET_ANIM(kAID_Eli_ELI_B2, kGAD_scrEli_ELI_B2);
    SET_ANIM(kAID_Mar_ELI_B2, kGAD_scrMar_ELI_B2);
    SET_ANIM(kAID_Eli_ELI_B3, kGAD_scrEli_ELI_B3);
    SET_ANIM(kAID_Edd_ELI_B3, kGAD_scrEdd_ELI_B3);
    SET_ANIM(kAID_Eli_ELI_B4, kGAD_scrEli_ELI_B4);
    SET_ANIM(kAID_Edd_ELI_B4, kGAD_scrEdd_ELI_B4);
    SET_ANIM(kAID_Kao_KAO_B1, kGAD_scrKao_KAO_B1);
    SET_ANIM(kAID_Psy_KAO_B1, kGAD_scrPsy_KAO_B1);
    SET_ANIM(kAID_Kao_KAO_B2, kGAD_scrKao_KAO_B2);
    SET_ANIM(kAID_Psy_KAO_B2, kGAD_scrPsy_KAO_B2);
    SET_ANIM(kAID_Kao_KAO_B3, kGAD_scrKao_KAO_B3);
    SET_ANIM(kAID_Bro_KAO_B3, kGAD_scrBro_KAO_B3);
    SET_ANIM(kAID_Kao_KAO_B4, kGAD_scrKao_KAO_B4);
    SET_ANIM(kAID_Bro_KAO_B4, kGAD_scrBro_KAO_B4);
    SET_ANIM(kAID_JP_JP_B1, kGAD_scrJP_JP_B1);
    SET_ANIM(kAID_Bro_JP_B1, kGAD_scrBro_JP_B1);
    SET_ANIM(kAID_JP_JP_B2, kGAD_scrJP_JP_B2);
    SET_ANIM(kAID_Bro_JP_B2, kGAD_scrBro_JP_B2);
    SET_ANIM(kAID_JP_JP_B3, kGAD_scrJP_JP_B3);
    SET_ANIM(kAID_Lut_JP_B3, kGAD_scrLut_JP_B3);
    SET_ANIM(kAID_JP_JP_B4, kGAD_scrJP_JP_B4);
    SET_ANIM(kAID_Lut_JP_B4, kGAD_scrLut_JP_B4);
    SET_ANIM(kAID_See_SEE_B1, kGAD_scrSee_SEE_B1);
    SET_ANIM(kAID_Lut_SEE_B1, kGAD_scrLut_SEE_B1);
    SET_ANIM(kAID_See_SEE_B2, kGAD_scrSee_SEE_B2);
    SET_ANIM(kAID_Lut_SEE_B2, kGAD_scrLut_SEE_B2);
    SET_ANIM(kAID_See_SEE_B3, kGAD_scrSee_SEE_B3);
    SET_ANIM(kAID_Mar_SEE_B3, kGAD_scrMar_SEE_B3);
    SET_ANIM(kAID_See_SEE_B4, kGAD_scrSee_SEE_B4);
    SET_ANIM(kAID_Mar_SEE_B4, kGAD_scrMar_SEE_B4);
    SET_ANIM(kAID_Bro_BRO_B1, kGAD_scrBro_BRO_B1);
    SET_ANIM(kAID_Lut_BRO_B1, kGAD_scrLut_BRO_B1);
    SET_ANIM(kAID_Bro_BRO_B2, kGAD_scrBro_BRO_B2);
    SET_ANIM(kAID_Lut_BRO_B2, kGAD_scrLut_BRO_B2);
    SET_ANIM(kAID_Bro_BRO_B3, kGAD_scrBro_BRO_B3);
    SET_ANIM(kAID_Edd_BRO_B3, kGAD_scrEdd_BRO_B3);
    SET_ANIM(kAID_Bro_BRO_B4, kGAD_scrBro_BRO_B4);
    SET_ANIM(kAID_Edd_BRO_B4, kGAD_scrEdd_BRO_B4);
    SET_ANIM(kAID_Zoe_ZOE_B1, kGAD_scrZoe_ZOE_B1);
    SET_ANIM(kAID_JP_ZOE_B1, kGAD_scrJP_ZOE_B1);
    SET_ANIM(kAID_Zoe_ZOE_B2, kGAD_scrZoe_ZOE_B2);
    SET_ANIM(kAID_JP_ZOE_B2, kGAD_scrJP_ZOE_B2);
    SET_ANIM(kAID_Zoe_ZOE_B3, kGAD_scrZoe_ZOE_B3);
    SET_ANIM(kAID_Mob_ZOE_B3, kGAD_scrMob_ZOE_B3);
    SET_ANIM(kAID_Zoe_ZOE_B4, kGAD_scrZoe_ZOE_B4);
    SET_ANIM(kAID_Mob_ZOE_B4, kGAD_scrMob_ZOE_B4);
    SET_ANIM(kAID_Lut_LUT_B1, kGAD_scrLut_LUT_B1);
    SET_ANIM(kAID_Mac_LUT_B1, kGAD_scrMac_LUT_B1);
    SET_ANIM(kAID_Lut_LUT_B2, kGAD_scrLut_LUT_B2);
    SET_ANIM(kAID_Mac_LUT_B2, kGAD_scrMac_LUT_B2);
    SET_ANIM(kAID_Lut_LUT_B3, kGAD_scrLut_LUT_B3);
    SET_ANIM(kAID_JP_LUT_B3, kGAD_scrJP_LUT_B3);
    SET_ANIM(kAID_Lut_LUT_B4, kGAD_scrLut_LUT_B4);
    SET_ANIM(kAID_JP_LUT_B4, kGAD_scrJP_LUT_B4);
    SET_ANIM(kAID_Mac_LOS_1, kGAD_scrMac_LOS_1);
    SET_ANIM(kAID_Mac_LOS_2, kGAD_scrMac_LOS_2);
    SET_ANIM(kAID_Mac_LOS_3, kGAD_scrMac_LOS_3);
    SET_ANIM(kAID_Mac_LOS_4, kGAD_scrMac_LOS_4);
    SET_ANIM(kAID_Edd_LOS_1, kGAD_scrEdd_LOS_1);
    SET_ANIM(kAID_Edd_LOS_2, kGAD_scrEdd_LOS_2);
    SET_ANIM(kAID_Edd_LOS_3, kGAD_scrEdd_LOS_3);
    SET_ANIM(kAID_Edd_LOS_4, kGAD_scrEdd_LOS_4);
    SET_ANIM(kAID_Psy_LOS_1, kGAD_scrPsy_LOS_1);
    SET_ANIM(kAID_Psy_LOS_2, kGAD_scrPsy_LOS_2);
    SET_ANIM(kAID_Psy_LOS_3, kGAD_scrPsy_LOS_3);
    SET_ANIM(kAID_Psy_LOS_4, kGAD_scrPsy_LOS_4);
    SET_ANIM(kAID_Mob_LOS_1, kGAD_scrMob_LOS_1);
    SET_ANIM(kAID_Mob_LOS_2, kGAD_scrMob_LOS_2);
    SET_ANIM(kAID_Mob_LOS_3, kGAD_scrMob_LOS_3);
    SET_ANIM(kAID_Mob_LOS_4, kGAD_scrMob_LOS_4);
    SET_ANIM(kAID_Mar_LOS_1, kGAD_scrMar_LOS_1);
    SET_ANIM(kAID_Mar_LOS_2, kGAD_scrMar_LOS_2);
    SET_ANIM(kAID_Mar_LOS_3, kGAD_scrMar_LOS_3);
    SET_ANIM(kAID_Mar_LOS_4, kGAD_scrMar_LOS_4);
    SET_ANIM(kAID_Eli_LOS_1, kGAD_scrEli_LOS_1);
    SET_ANIM(kAID_Eli_LOS_2, kGAD_scrEli_LOS_2);
    SET_ANIM(kAID_Eli_LOS_3, kGAD_scrEli_LOS_3);
    SET_ANIM(kAID_Eli_LOS_4, kGAD_scrEli_LOS_4);
    SET_ANIM(kAID_Kao_LOS_1, kGAD_scrKao_LOS_1);
    SET_ANIM(kAID_Kao_LOS_2, kGAD_scrKao_LOS_2);
    SET_ANIM(kAID_Kao_LOS_3, kGAD_scrKao_LOS_3);
    SET_ANIM(kAID_Kao_LOS_4, kGAD_scrKao_LOS_4);
    SET_ANIM(kAID_JP_LOS_1, kGAD_scrJP_LOS_1);
    SET_ANIM(kAID_JP_LOS_2, kGAD_scrJP_LOS_2);
    SET_ANIM(kAID_JP_LOS_3, kGAD_scrJP_LOS_3);
    SET_ANIM(kAID_JP_LOS_4, kGAD_scrJP_LOS_4);
    SET_ANIM(kAID_See_LOS_1, kGAD_scrSee_LOS_1);
    SET_ANIM(kAID_See_LOS_2, kGAD_scrSee_LOS_2);
    SET_ANIM(kAID_See_LOS_3, kGAD_scrSee_LOS_3);
    SET_ANIM(kAID_See_LOS_4, kGAD_scrSee_LOS_4);
    SET_ANIM(kAID_Bro_LOS_1, kGAD_scrBro_LOS_1);
    SET_ANIM(kAID_Bro_LOS_2, kGAD_scrBro_LOS_2);
    SET_ANIM(kAID_Bro_LOS_3, kGAD_scrBro_LOS_3);
    SET_ANIM(kAID_Bro_LOS_4, kGAD_scrBro_LOS_4);
    SET_ANIM(kAID_Zoe_LOS_1, kGAD_scrZoe_LOS_1);
    SET_ANIM(kAID_Zoe_LOS_2, kGAD_scrZoe_LOS_2);
    SET_ANIM(kAID_Zoe_LOS_3, kGAD_scrZoe_LOS_3);
    SET_ANIM(kAID_Zoe_LOS_4, kGAD_scrZoe_LOS_4);
    SET_ANIM(kAID_Lut_LOS_1, kGAD_scrLut_LOS_1);
    SET_ANIM(kAID_Lut_LOS_2, kGAD_scrLut_LOS_2);
    SET_ANIM(kAID_Lut_LOS_3, kGAD_scrLut_LOS_3);
    SET_ANIM(kAID_Lut_LOS_4, kGAD_scrLut_LOS_4);
    SET_ANIM(kAID_Mac_WIN_1, kGAD_scrMac_WIN_1);
    SET_ANIM(kAID_Mac_WIN_2, kGAD_scrMac_WIN_2);
    SET_ANIM(kAID_Mac_WIN_3, kGAD_scrMac_WIN_3);
    SET_ANIM(kAID_Mac_WIN_4, kGAD_scrMac_WIN_4);
    SET_ANIM(kAID_Edd_WIN_1, kGAD_scrEdd_WIN_1);
    SET_ANIM(kAID_Edd_WIN_2, kGAD_scrEdd_WIN_2);
    SET_ANIM(kAID_Edd_WIN_3, kGAD_scrEdd_WIN_3);
    SET_ANIM(kAID_Edd_WIN_4, kGAD_scrEdd_WIN_4);
    SET_ANIM(kAID_Psy_WIN_1, kGAD_scrPsy_WIN_1);
    SET_ANIM(kAID_Psy_WIN_2, kGAD_scrPsy_WIN_2);
    SET_ANIM(kAID_Psy_WIN_3, kGAD_scrPsy_WIN_3);
    SET_ANIM(kAID_Psy_WIN_4, kGAD_scrPsy_WIN_4);
    SET_ANIM(kAID_Mob_WIN_1, kGAD_scrMob_WIN_1);
    SET_ANIM(kAID_Mob_WIN_2, kGAD_scrMob_WIN_2);
    SET_ANIM(kAID_Mob_WIN_3, kGAD_scrMob_WIN_3);
    SET_ANIM(kAID_Mob_WIN_4, kGAD_scrMob_WIN_4);
    SET_ANIM(kAID_Mar_WIN_1, kGAD_scrMar_WIN_1);
    SET_ANIM(kAID_Mar_WIN_2, kGAD_scrMar_WIN_2);
    SET_ANIM(kAID_Mar_WIN_3, kGAD_scrMar_WIN_3);
    SET_ANIM(kAID_Mar_WIN_4, kGAD_scrMar_WIN_4);
    SET_ANIM(kAID_Eli_WIN_1, kGAD_scrEli_WIN_1);
    SET_ANIM(kAID_Eli_WIN_2, kGAD_scrEli_WIN_2);
    SET_ANIM(kAID_Eli_WIN_3, kGAD_scrEli_WIN_3);
    SET_ANIM(kAID_Eli_WIN_4, kGAD_scrEli_WIN_4);
    SET_ANIM(kAID_Kao_WIN_1, kGAD_scrKao_WIN_1);
    SET_ANIM(kAID_Kao_WIN_2, kGAD_scrKao_WIN_2);
    SET_ANIM(kAID_Kao_WIN_3, kGAD_scrKao_WIN_3);
    SET_ANIM(kAID_Kao_WIN_4, kGAD_scrKao_WIN_4);
    SET_ANIM(kAID_JP_WIN_1, kGAD_scrJP_WIN_1);
    SET_ANIM(kAID_JP_WIN_2, kGAD_scrJP_WIN_2);
    SET_ANIM(kAID_JP_WIN_3, kGAD_scrJP_WIN_3);
    SET_ANIM(kAID_JP_WIN_4, kGAD_scrJP_WIN_4);
    SET_ANIM(kAID_See_WIN_1, kGAD_scrSee_WIN_1);
    SET_ANIM(kAID_See_WIN_2, kGAD_scrSee_WIN_2);
    SET_ANIM(kAID_See_WIN_3, kGAD_scrSee_WIN_3);
    SET_ANIM(kAID_See_WIN_4, kGAD_scrSee_WIN_4);
    SET_ANIM(kAID_Bro_WIN_1, kGAD_scrBro_WIN_1);
    SET_ANIM(kAID_Bro_WIN_2, kGAD_scrBro_WIN_2);
    SET_ANIM(kAID_Bro_WIN_3, kGAD_scrBro_WIN_3);
    SET_ANIM(kAID_Bro_WIN_4, kGAD_scrBro_WIN_4);
    SET_ANIM(kAID_Zoe_WIN_1, kGAD_scrZoe_WIN_1);
    SET_ANIM(kAID_Zoe_WIN_2, kGAD_scrZoe_WIN_2);
    SET_ANIM(kAID_Zoe_WIN_3, kGAD_scrZoe_WIN_3);
    SET_ANIM(kAID_Zoe_WIN_4, kGAD_scrZoe_WIN_4);
    SET_ANIM(kAID_Lut_WIN_1, kGAD_scrLut_WIN_1);
    SET_ANIM(kAID_Lut_WIN_2, kGAD_scrLut_WIN_2);
    SET_ANIM(kAID_Lut_WIN_3, kGAD_scrLut_WIN_3);
    SET_ANIM(kAID_Lut_WIN_4, kGAD_scrLut_WIN_4);
    SET_ANIM(kAID_Mac_CRD_1, kGAD_scrMac_CRD_1);
    SET_ANIM(kAID_Mac_CRD_2, kGAD_scrMac_CRD_2);
    SET_ANIM(kAID_Edd_CRD_1, kGAD_scrEdd_CRD_1);
    SET_ANIM(kAID_Edd_CRD_2, kGAD_scrEdd_CRD_2);
    SET_ANIM(kAID_Psy_CRD_1, kGAD_scrPsy_CRD_1);
    SET_ANIM(kAID_Psy_CRD_2, kGAD_scrPsy_CRD_2);
    SET_ANIM(kAID_Mob_CRD_1, kGAD_scrMob_CRD_1);
    SET_ANIM(kAID_Mob_CRD_2, kGAD_scrMob_CRD_2);
    SET_ANIM(kAID_Mar_CRD_1, kGAD_scrMar_CRD_1);
    SET_ANIM(kAID_Mar_CRD_2, kGAD_scrMar_CRD_2);
    SET_ANIM(kAID_Eli_CRD_1, kGAD_scrEli_CRD_1);
    SET_ANIM(kAID_Eli_CRD_2, kGAD_scrEli_CRD_2);
    SET_ANIM(kAID_Kao_CRD_1, kGAD_scrKao_CRD_1);
    SET_ANIM(kAID_Kao_CRD_2, kGAD_scrKao_CRD_2);
    SET_ANIM(kAID_JP_CRD_1, kGAD_scrJP_CRD_1);
    SET_ANIM(kAID_JP_CRD_2, kGAD_scrJP_CRD_2);
    SET_ANIM(kAID_See_CRD_1, kGAD_scrSee_CRD_1);
    SET_ANIM(kAID_See_CRD_2, kGAD_scrSee_CRD_2);
    SET_ANIM(kAID_Bro_CRD_1, kGAD_scrBro_CRD_1);
    SET_ANIM(kAID_Bro_CRD_2, kGAD_scrBro_CRD_2);
    SET_ANIM(kAID_Zoe_CRD_1, kGAD_scrZoe_CRD_1);
    SET_ANIM(kAID_Zoe_CRD_2, kGAD_scrZoe_CRD_2);
    SET_ANIM(kAID_Lut_CRD_1, kGAD_scrLut_CRD_1);
    SET_ANIM(kAID_Lut_CRD_2, kGAD_scrLut_CRD_2);
    SET_ANIM(kAID_Mac_CON_1, kGAD_scrMac_CON_1);
    SET_ANIM(kAID_Mac_CON_2, kGAD_scrMac_CON_2);
    SET_ANIM(kAID_Mac_CON_3, kGAD_scrMac_CON_3);
    SET_ANIM(kAID_Mac_CON_4, kGAD_scrMac_CON_4);
    SET_ANIM(kAID_Mac_RCON_1, kGAD_scrMac_RCON_1);
    SET_ANIM(kAID_Mac_RCON_2, kGAD_scrMac_RCON_2);
    SET_ANIM(kAID_Mac_RCON_3, kGAD_scrMac_RCON_3);
    SET_ANIM(kAID_Mac_RCON_4, kGAD_scrMac_RCON_4);
    SET_ANIM(kAID_Edd_CON_1, kGAD_scrEdd_CON_1);
    SET_ANIM(kAID_Edd_CON_2, kGAD_scrEdd_CON_2);
    SET_ANIM(kAID_Edd_CON_3, kGAD_scrEdd_CON_3);
    SET_ANIM(kAID_Edd_CON_4, kGAD_scrEdd_CON_4);
    SET_ANIM(kAID_Edd_RCON_1, kGAD_scrEdd_RCON_1);
    SET_ANIM(kAID_Edd_RCON_2, kGAD_scrEdd_RCON_2);
    SET_ANIM(kAID_Edd_RCON_3, kGAD_scrEdd_RCON_3);
    SET_ANIM(kAID_Edd_RCON_4, kGAD_scrEdd_RCON_4);
    SET_ANIM(kAID_Psy_CON_1, kGAD_scrPsy_CON_1);
    SET_ANIM(kAID_Psy_CON_2, kGAD_scrPsy_CON_2);
    SET_ANIM(kAID_Psy_CON_3, kGAD_scrPsy_CON_3);
    SET_ANIM(kAID_Psy_CON_4, kGAD_scrPsy_CON_4);
    SET_ANIM(kAID_Psy_RCON_1, kGAD_scrPsy_RCON_1);
    SET_ANIM(kAID_Psy_RCON_2, kGAD_scrPsy_RCON_2);
    SET_ANIM(kAID_Psy_RCON_3, kGAD_scrPsy_RCON_3);
    SET_ANIM(kAID_Psy_RCON_4, kGAD_scrPsy_RCON_4);
    SET_ANIM(kAID_Mob_CON_1, kGAD_scrMob_CON_1);
    SET_ANIM(kAID_Mob_CON_2, kGAD_scrMob_CON_2);
    SET_ANIM(kAID_Mob_CON_3, kGAD_scrMob_CON_3);
    SET_ANIM(kAID_Mob_CON_4, kGAD_scrMob_CON_4);
    SET_ANIM(kAID_Mob_RCON_1, kGAD_scrMob_RCON_1);
    SET_ANIM(kAID_Mob_RCON_2, kGAD_scrMob_RCON_2);
    SET_ANIM(kAID_Mob_RCON_3, kGAD_scrMob_RCON_3);
    SET_ANIM(kAID_Mob_RCON_4, kGAD_scrMob_RCON_4);
    SET_ANIM(kAID_Mar_CON_1, kGAD_scrMar_CON_1);
    SET_ANIM(kAID_Mar_CON_2, kGAD_scrMar_CON_2);
    SET_ANIM(kAID_Mar_CON_3, kGAD_scrMar_CON_3);
    SET_ANIM(kAID_Mar_CON_4, kGAD_scrMar_CON_4);
    SET_ANIM(kAID_Mar_RCON_1, kGAD_scrMar_RCON_1);
    SET_ANIM(kAID_Mar_RCON_2, kGAD_scrMar_RCON_2);
    SET_ANIM(kAID_Mar_RCON_3, kGAD_scrMar_RCON_3);
    SET_ANIM(kAID_Mar_RCON_4, kGAD_scrMar_RCON_4);
    SET_ANIM(kAID_Eli_CON_1, kGAD_scrEli_CON_1);
    SET_ANIM(kAID_Eli_CON_2, kGAD_scrEli_CON_2);
    SET_ANIM(kAID_Eli_CON_3, kGAD_scrEli_CON_3);
    SET_ANIM(kAID_Eli_CON_4, kGAD_scrEli_CON_4);
    SET_ANIM(kAID_Eli_RCON_1, kGAD_scrEli_RCON_1);
    SET_ANIM(kAID_Eli_RCON_2, kGAD_scrEli_RCON_2);
    SET_ANIM(kAID_Eli_RCON_3, kGAD_scrEli_RCON_3);
    SET_ANIM(kAID_Eli_RCON_4, kGAD_scrEli_RCON_4);
    SET_ANIM(kAID_Kao_CON_1, kGAD_scrKao_CON_1);
    SET_ANIM(kAID_Kao_CON_2, kGAD_scrKao_CON_2);
    SET_ANIM(kAID_Kao_CON_3, kGAD_scrKao_CON_3);
    SET_ANIM(kAID_Kao_CON_4, kGAD_scrKao_CON_4);
    SET_ANIM(kAID_Kao_RCON_1, kGAD_scrKao_RCON_1);
    SET_ANIM(kAID_Kao_RCON_2, kGAD_scrKao_RCON_2);
    SET_ANIM(kAID_Kao_RCON_3, kGAD_scrKao_RCON_3);
    SET_ANIM(kAID_Kao_RCON_4, kGAD_scrKao_RCON_4);
    SET_ANIM(kAID_JP_CON_1, kGAD_scrJP_CON_1);
    SET_ANIM(kAID_JP_CON_2, kGAD_scrJP_CON_2);
    SET_ANIM(kAID_JP_CON_3, kGAD_scrJP_CON_3);
    SET_ANIM(kAID_JP_CON_4, kGAD_scrJP_CON_4);
    SET_ANIM(kAID_JP_RCON_1, kGAD_scrJP_RCON_1);
    SET_ANIM(kAID_JP_RCON_2, kGAD_scrJP_RCON_2);
    SET_ANIM(kAID_JP_RCON_3, kGAD_scrJP_RCON_3);
    SET_ANIM(kAID_JP_RCON_4, kGAD_scrJP_RCON_4);
    SET_ANIM(kAID_See_CON_1, kGAD_scrSee_CON_1);
    SET_ANIM(kAID_See_CON_2, kGAD_scrSee_CON_2);
    SET_ANIM(kAID_See_CON_3, kGAD_scrSee_CON_3);
    SET_ANIM(kAID_See_CON_4, kGAD_scrSee_CON_4);
    SET_ANIM(kAID_See_RCON_1, kGAD_scrSee_RCON_1);
    SET_ANIM(kAID_See_RCON_2, kGAD_scrSee_RCON_2);
    SET_ANIM(kAID_See_RCON_3, kGAD_scrSee_RCON_3);
    SET_ANIM(kAID_See_RCON_4, kGAD_scrSee_RCON_4);
    SET_ANIM(kAID_Bro_CON_1, kGAD_scrBro_CON_1);
    SET_ANIM(kAID_Bro_CON_2, kGAD_scrBro_CON_2);
    SET_ANIM(kAID_Bro_CON_3, kGAD_scrBro_CON_3);
    SET_ANIM(kAID_Bro_CON_4, kGAD_scrBro_CON_4);
    SET_ANIM(kAID_Bro_RCON_1, kGAD_scrBro_RCON_1);
    SET_ANIM(kAID_Bro_RCON_2, kGAD_scrBro_RCON_2);
    SET_ANIM(kAID_Bro_RCON_3, kGAD_scrBro_RCON_3);
    SET_ANIM(kAID_Bro_RCON_4, kGAD_scrBro_RCON_4);
    SET_ANIM(kAID_Zoe_CON_1, kGAD_scrZoe_CON_1);
    SET_ANIM(kAID_Zoe_CON_2, kGAD_scrZoe_CON_2);
    SET_ANIM(kAID_Zoe_CON_3, kGAD_scrZoe_CON_3);
    SET_ANIM(kAID_Zoe_CON_4, kGAD_scrZoe_CON_4);
    SET_ANIM(kAID_Zoe_RCON_1, kGAD_scrZoe_RCON_1);
    SET_ANIM(kAID_Zoe_RCON_2, kGAD_scrZoe_RCON_2);
    SET_ANIM(kAID_Zoe_RCON_3, kGAD_scrZoe_RCON_3);
    SET_ANIM(kAID_Zoe_RCON_4, kGAD_scrZoe_RCON_4);
    SET_ANIM(kAID_Lut_CON_1, kGAD_scrLut_CON_1);
    SET_ANIM(kAID_Lut_CON_2, kGAD_scrLut_CON_2);
    SET_ANIM(kAID_Lut_CON_3, kGAD_scrLut_CON_3);
    SET_ANIM(kAID_Lut_CON_4, kGAD_scrLut_CON_4);
    SET_ANIM(kAID_Lut_RCON_1, kGAD_scrLut_RCON_1);
    SET_ANIM(kAID_Lut_RCON_2, kGAD_scrLut_RCON_2);
    SET_ANIM(kAID_Lut_RCON_3, kGAD_scrLut_RCON_3);
    SET_ANIM(kAID_Lut_RCON_4, kGAD_scrLut_RCON_4);
    SET_ANIM(kAID_CC_BUTTSLIDE, kGAD_cmCC_BUTTSLIDE);
    SET_ANIM(kAID_CC_FACESLIDE, kGAD_cmCC_FACESLIDE);
    SET_ANIM(kAID_F_FALLINGCYCLE, kGAD_cmF_FALLINGCYCLE);
    SET_ANIM(kAID_CC_CRUNCHCYCLE, kGAD_cmCC_CRUNCHCYCLE);
    SET_ANIM(kAID_CT_CRUNCH2STRETCH, kGAD_cmCT_CRUNCH2STRETCH);
    SET_ANIM(kAID_CI_BUTT, kGAD_cmCI_BUTT);
    SET_ANIM(kAID_CI_FACE, kGAD_cmCI_FACE);
    SET_ANIM(kAID_CI_FEET, kGAD_cmCI_FEET);
    SET_ANIM(kAID_CI_HEAD, kGAD_cmCI_HEAD);
    SET_ANIM(kAID_CI_LEFT, kGAD_cmCI_LEFT);
    SET_ANIM(kAID_CI_RIGHT, kGAD_cmCI_RIGHT);
    SET_ANIM(kAID_I_BUTT, kGAD_cmI_BUTT);
    SET_ANIM(kAID_I_FACE, kGAD_cmI_FACE);
    SET_ANIM(kAID_I_FEET, kGAD_cmI_FEET);
    SET_ANIM(kAID_I_HEAD, kGAD_cmI_HEAD);
    SET_ANIM(kAID_I_LEFT, kGAD_cmI_LEFT);
    SET_ANIM(kAID_I_RIGHT, kGAD_cmI_RIGHT);
    SET_ANIM(kAID_frUT_SIGEDD, kGAD_frUT_SIGEDD);
    SET_ANIM(kAID_frUT_SIGKAO, kGAD_frUT_SIGKAO);
    SET_ANIM(kAID_bxUT_SIGLUT, kGAD_bxUT_SIGLUT);
    SET_ANIM(kAID_frUT_SIGMAC, kGAD_frUT_SIGMAC);
    SET_ANIM(kAID_bxUT_SIGMOB, kGAD_bxUT_SIGMOB);
    SET_ANIM(kAID_bxUT_SIGZOE, kGAD_bxUT_SIGZOE);
    SET_ANIM(kAID_frUT_SIGJP, kGAD_frUT_SIGJP);
    SET_ANIM(kAID_bxUT_SIGELI, kGAD_bxUT_SIGELI);
    SET_ANIM(kAID_bxUT_SIGPSY, kGAD_bxUT_SIGPSY);
    SET_ANIM(kAID_frUT_SIGSEE, kGAD_frUT_SIGSEE);
    SET_ANIM(kAID_exUT_SIGBRO, kGAD_exUT_SIGBRO);
    SET_ANIM(kAID_exUT_SIGMAR, kGAD_exUT_SIGMAR);
    SET_ANIM(kAID_frUT_MTINDY, kGAD_frUT_MTINDY);
    SET_ANIM(kAID_frUT_MTMETHOD, kGAD_frUT_MTMETHOD);
    SET_ANIM(kAID_frUT_MTMUTE, kGAD_frUT_MTMUTE);
    SET_ANIM(kAID_frUT_MTSTALEFISH, kGAD_frUT_MTSTALEFISH);
    SET_ANIM(kAID_frUT_SKINDY, kGAD_frUT_SKINDY);
    SET_ANIM(kAID_frUT_SKMETHOD, kGAD_frUT_SKMETHOD);
    SET_ANIM(kAID_frUT_SKMUTE, kGAD_frUT_SKMUTE);
    SET_ANIM(kAID_frUT_SKSTALEFISH, kGAD_frUT_SKSTALEFISH);
    SET_ANIM(kAID_frUT_OTINDY, kGAD_frUT_OTINDY);
    SET_ANIM(kAID_frUT_OTMETHOD, kGAD_frUT_OTMETHOD);
    SET_ANIM(kAID_frUT_OTMUTE, kGAD_frUT_OTMUTE);
    SET_ANIM(kAID_frUT_OTSTALEFISH, kGAD_frUT_OTSTALEFISH);
    SET_ANIM(kAID_bxUT_MTINDY, kGAD_bxUT_MTINDY);
    SET_ANIM(kAID_bxUT_MTMETHOD, kGAD_bxUT_MTMETHOD);
    SET_ANIM(kAID_bxUT_MTMUTE, kGAD_bxUT_MTMUTE);
    SET_ANIM(kAID_bxUT_MTSTALEFISH, kGAD_bxUT_MTSTALEFISH);
    SET_ANIM(kAID_bxUT_SKINDY, kGAD_bxUT_SKINDY);
    SET_ANIM(kAID_bxUT_SKMETHOD, kGAD_bxUT_SKMETHOD);
    SET_ANIM(kAID_bxUT_SKMUTE, kGAD_bxUT_SKMUTE);
    SET_ANIM(kAID_bxUT_SKSTALEFISH, kGAD_bxUT_SKSTALEFISH);
    SET_ANIM(kAID_bxUT_OTINDY, kGAD_bxUT_OTINDY);
    SET_ANIM(kAID_bxUT_OTMETHOD, kGAD_bxUT_OTMETHOD);
    SET_ANIM(kAID_bxUT_OTMUTE, kGAD_bxUT_OTMUTE);
    SET_ANIM(kAID_bxUT_OTSTALEFISH, kGAD_bxUT_OTSTALEFISH);
    SET_ANIM(kAID_exUT_MTINDY, kGAD_exUT_MTINDY);
    SET_ANIM(kAID_exUT_MTMETHOD, kGAD_exUT_MTMETHOD);
    SET_ANIM(kAID_exUT_MTMUTE, kGAD_exUT_MTMUTE);
    SET_ANIM(kAID_exUT_MTSTALEFISH, kGAD_exUT_MTSTALEFISH);
    SET_ANIM(kAID_exUT_SKINDY, kGAD_exUT_SKINDY);
    SET_ANIM(kAID_exUT_SKMETHOD, kGAD_exUT_SKMETHOD);
    SET_ANIM(kAID_exUT_SKMUTE, kGAD_exUT_SKMUTE);
    SET_ANIM(kAID_exUT_SKSTALEFISH, kGAD_exUT_SKSTALEFISH);
    SET_ANIM(kAID_exUT_OTINDY, kGAD_exUT_OTINDY);
    SET_ANIM(kAID_exUT_OTMETHOD, kGAD_exUT_OTMETHOD);
    SET_ANIM(kAID_exUT_OTMUTE, kGAD_exUT_OTMUTE);
    SET_ANIM(kAID_exUT_OTSTALEFISH, kGAD_exUT_OTSTALEFISH);
    SET_BOARD_ANIMS(kAID_G_GATESTART, kGAD_bxG_GATESTART, kGAD_frG_GATESTART, kGAD_exG_GATESTART);
    SET_BOARD_ANIMS(kAID_G_GATE2BASE, kGAD_bxG_GATE2BASE, kGAD_frG_GATE2BASE, kGAD_exG_GATE2BASE);
    SET_BOARD_ANIMS(kAID_SG_FREERIDEGU, kGAD_bxSG_FREERIDEGU, kGAD_frSG_FREERIDEGU, kGAD_exSG_FREERIDEGU);
    SET_BOARD_ANIMS(kAID_RL_BASECYCLEFAST, kGAD_bxRL_BASECYCLEFAST, kGAD_frRL_BASECYCLEFAST, kGAD_exRL_BASECYCLEFAST);
    SET_BOARD_ANIMS(kAID_R_SWITCH, kGAD_bxR_SWITCH, kGAD_frR_SWITCH, kGAD_exR_SWITCH);
    SET_BOARD_ANIMS(kAID_R_UNSWITCH, kGAD_Invalid, kGAD_Invalid, kGAD_exR_UNSWITCH);
    SET_BOARD_ANIMS(kAID_R_FAKIECRUISE, kGAD_Invalid, kGAD_Invalid, kGAD_exR_FAKIECRUISE);
    SET_BOARD_ANIMS(kAID_R_SWITCH180HS, kGAD_Invalid, kGAD_Invalid, kGAD_exR_SWITCH180HS);
    SET_BOARD_ANIMS(kAID_R_SWITCH180TS, kGAD_Invalid, kGAD_Invalid, kGAD_exR_SWITCH180TS);
    SET_BOARD_ANIMS(kAID_R_BOBBLEL, kGAD_bxR_BOBBLEL, kGAD_frR_BOBBLEL, kGAD_exR_BOBBLEL);
    SET_BOARD_ANIMS(kAID_L_ARMS, kGAD_bxL_ARMS, kGAD_frL_ARMS, kGAD_exL_ARMS);
    SET_BOARD_ANIMS(kAID_L_TS, kGAD_bxL_TS, kGAD_frL_TS, kGAD_exL_TS);
    SET_BOARD_ANIMS(kAID_L_HS, kGAD_bxL_HS, kGAD_frL_HS, kGAD_exL_HS);
    SET_BOARD_ANIMS(kAID_R_HEADCHECKTS, kGAD_bxR_HEADCHECKTS, kGAD_frR_HEADCHECKTS, kGAD_exR_HEADCHECKTS);
    SET_BOARD_ANIMS(kAID_R_HEADCHECKHS, kGAD_bxR_HEADCHECKHS, kGAD_frR_HEADCHECKHS, kGAD_exR_HEADCHECKHS);
    SET_BOARD_ANIMS(kAID_A_LANDBOBBLE, kGAD_bxA_LANDBOBBLE, kGAD_frA_LANDBOBBLE, kGAD_exA_LANDBOBBLE);
    SET_BOARD_ANIMS(kAID_J_PWDFWD, kGAD_bxJ_PWDFWD, kGAD_frJ_PWDFWD, kGAD_exJ_PWFWD);
    SET_BOARD_ANIMS(kAID_J_TAKEOFF, kGAD_bxJ_TAKEOFF, kGAD_frJ_TAKEOFF, kGAD_exJ_TAKEOFF);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFFLIPBWD, kGAD_bxJ_TAKEOFFFLIPBWD, kGAD_frJ_TAKEOFFFLIPBWD, kGAD_exJ_TAKEOFFFLIPBWD);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFFLIPFWD, kGAD_bxJ_TAKEOFFFLIPFWD, kGAD_frJ_TAKEOFFFLIPFWD, kGAD_exJ_TAKEOFFFLIPFWD);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFMISTYBS, kGAD_bxJ_TAKEOFFMISTYBS, kGAD_frJ_TAKEOFFMISTYBS, kGAD_exJ_TAKEOFFMISTYBS);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFMISTYFS, kGAD_bxJ_TAKEOFFMISTYFS, kGAD_frJ_TAKEOFFMISTYFS, kGAD_exJ_TAKEOFFMISTYFS);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFRODEOBS, kGAD_bxJ_TAKEOFFRODEOBS, kGAD_frJ_TAKEOFFRODEOBS, kGAD_exJ_TAKEOFFRODEOBS);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFRODEOFS, kGAD_bxJ_TAKEOFFRODEOFS, kGAD_frJ_TAKEOFFRODEOFS, kGAD_exJ_TAKEOFFRODEOFS);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFSPINBS, kGAD_bxJ_TAKEOFFSPINBS, kGAD_frJ_TAKEOFFSPINBS, kGAD_exJ_TAKEOFFSPINBS);
    SET_BOARD_ANIMS(kAID_J_TAKEOFFSPINFS, kGAD_bxJ_TAKEOFFSPINFS, kGAD_frJ_TAKEOFFSPINFS, kGAD_exJ_TAKEOFFSPINFS);
    SET_BOARD_ANIMS(kAID_J_2GO, kGAD_bxJ_2GO, kGAD_frJ_2GO, kGAD_exJ_2GO);
    SET_BOARD_ANIMS(kAID_AA_BWD, kGAD_bxAA_BWD, kGAD_frAA_BWD, kGAD_exAA_BWD);
    SET_BOARD_ANIMS(kAID_J_AIRT2S, kGAD_bxJ_AIRT2S, kGAD_frJ_AIRT2S, kGAD_exJ_AIRT2S);
    SET_BOARD_ANIMS(kAID_A_FALLRECOVER, kGAD_bxA_FALLRECOVER, kGAD_frA_FALLRECOVER, kGAD_exA_FALLRECOVER);
    SET_BOARD_ANIMS(kAID_A_FAKIETOAIR, kGAD_bxA_FAKIETOAIR, kGAD_frA_FAKIETOAIR, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_A_INTOFLIPBWD, kGAD_bxA_INTOFLIPBWD, kGAD_frA_INTOFLIPBWD, kGAD_exA_INTOFLIPBWD);
    SET_BOARD_ANIMS(kAID_A_INTOFLIPFWD, kGAD_bxA_INTOFLIPFWD, kGAD_frA_INTOFLIPFWD, kGAD_exA_INTOFLIPFWD);
    SET_BOARD_ANIMS(kAID_A_INTOMISTYBS, kGAD_bxA_INTOMISTYBS, kGAD_frA_INTOMISTYBS, kGAD_exA_INTOMISTYBS);
    SET_BOARD_ANIMS(kAID_A_INTOMISTYFS, kGAD_bxA_INTOMISTYFS, kGAD_frA_INTOMISTYFS, kGAD_exA_INTOMISTYFS);
    SET_BOARD_ANIMS(kAID_A_INTORODEOBS, kGAD_bxA_INTORODEOBS, kGAD_frA_INTORODEOBS, kGAD_exA_INTORODEOBS);
    SET_BOARD_ANIMS(kAID_A_INTORODEOFS, kGAD_bxA_INTORODEOFS, kGAD_frA_INTORODEOFS, kGAD_exA_INTORODEOFS);
    SET_BOARD_ANIMS(kAID_A_INTOSPINBS, kGAD_bxA_INTOSPINBS, kGAD_frA_INTOSPINBS, kGAD_exA_INTOSPINBS);
    SET_BOARD_ANIMS(kAID_A_INTOSPINFS, kGAD_bxA_INTOSPINFS, kGAD_frA_INTOSPINFS, kGAD_exA_INTOSPINFS);
    SET_BOARD_ANIMS(kAID_A_FLIPCYCLEBWD, kGAD_bxA_FLIPCYCLEBWD, kGAD_frA_FLIPCYCLEBWD, kGAD_exA_FLIPCYCLEBWD);
    SET_BOARD_ANIMS(kAID_A_FLIPCYCLEFWD, kGAD_bxA_FLIPCYCLEFWD, kGAD_frA_FLIPCYCLEFWD, kGAD_exA_FLIPCYCLEFWD);
    SET_BOARD_ANIMS(kAID_A_MISTYCYCLEBS, kGAD_bxA_MISTYCYCLEBS, kGAD_frA_MISTYCYCLEBS, kGAD_exA_MISTYCYCLEBS);
    SET_BOARD_ANIMS(kAID_A_MISTYCYCLEFS, kGAD_bxA_MISTYCYCLEFS, kGAD_frA_MISTYCYCLEFS, kGAD_exA_MISTYCYCLEFS);
    SET_BOARD_ANIMS(kAID_A_RODEOCYCLEBS, kGAD_bxA_RODEOCYCLEBS, kGAD_frA_RODEOCYCLEBS, kGAD_exA_RODEOCYCLEBS);
    SET_BOARD_ANIMS(kAID_A_RODEOCYCLEFS, kGAD_bxA_RODEOCYCLEFS, kGAD_frA_RODEOCYCLEFS, kGAD_exA_RODEOCYCLEFS);
    SET_BOARD_ANIMS(kAID_A_SPINCYCLEBS, kGAD_bxA_SPINCYCLEBS, kGAD_frA_SPINCYCLEBS, kGAD_exA_SPINCYCLEBS);
    SET_BOARD_ANIMS(kAID_A_SPINCYCLEFS, kGAD_bxA_SPINCYCLEFS, kGAD_frA_SPINCYCLEFS, kGAD_exA_SPINCYCLEFS);
    SET_BOARD_ANIMS(kAID_A_OUTOFFLIPBWD, kGAD_bxA_OUTOFFLIPBWD, kGAD_frA_OUTOFFLIPBWD, kGAD_exA_OUTOFFLIPBWD);
    SET_BOARD_ANIMS(kAID_A_OUTOFFLIPFWD, kGAD_bxA_OUTOFFLIPFWD, kGAD_frA_OUTOFFLIPFWD, kGAD_exA_OUTOFFLIPFWD);
    SET_BOARD_ANIMS(kAID_A_OUTOFMISTYBS, kGAD_bxA_OUTOFMISTYBS, kGAD_frA_OUTOFMISTYBS, kGAD_exA_OUTOFMISTYBS);
    SET_BOARD_ANIMS(kAID_A_OUTOFMISTYFS, kGAD_bxA_OUTOFMISTYFS, kGAD_frA_OUTOFMISTYFS, kGAD_exA_OUTOFMISTYFS);
    SET_BOARD_ANIMS(kAID_A_OUTOFRODEOBS, kGAD_bxA_OUTOFRODEOBS, kGAD_frA_OUTOFRODEOBS, kGAD_exA_OUTOFRODEOBS);
    SET_BOARD_ANIMS(kAID_A_OUTOFRODEOFS, kGAD_bxA_OUTOFRODEOFS, kGAD_frA_OUTOFRODEOFS, kGAD_exA_OUTOFRODEOFS);
    SET_BOARD_ANIMS(kAID_A_OUTOFSPINBS, kGAD_bxA_OUTOFSPINBS, kGAD_frA_OUTOFSPINBS, kGAD_exA_OUTOFSPINBS);
    SET_BOARD_ANIMS(kAID_A_OUTOFSPINFS, kGAD_bxA_OUTOFSPINFS, kGAD_frA_OUTOFSPINFS, kGAD_exA_OUTOFSPINFS);
    SET_BOARD_ANIMS(kAID_L_NORMAL, kGAD_bxL_NORMAL, kGAD_frL_NORMAL, kGAD_exL_NORMAL);
    SET_BOARD_ANIMS(kAID_L_TAIL, kGAD_bxL_TAIL, kGAD_frL_TAIL, kGAD_exL_TAIL);
    SET_BOARD_ANIMS(kAID_L_ATOMICBWD, kGAD_bxL_ATOMICBWD, kGAD_frL_ATOMICBWD, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_L_TAILBWD, kGAD_bxL_TAILBWD, kGAD_frL_TAILBWD, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_L_FAKIE, kGAD_Invalid, kGAD_Invalid, kGAD_exL_FAKIE);
    SET_BOARD_ANIMS(kAID_B_BWD, kGAD_bxB_BWD, kGAD_frB_BWD, kGAD_exB_BWD);
    SET_BOARD_ANIMS(kAID_B_FWD, kGAD_bxB_FWD, kGAD_frB_FWD, kGAD_exB_FWD);
    SET_BOARD_ANIMS(kAID_B_HS, kGAD_bxB_HS, kGAD_frB_HS, kGAD_exB_HS);
    SET_BOARD_ANIMS(kAID_B_TS, kGAD_bxB_TS, kGAD_frB_TS, kGAD_exB_TS);
    SET_BOARD_ANIMS(kAID_B_HS2, kGAD_bxB_HS2, kGAD_frB_HS2, kGAD_exB_HS2);
    SET_BOARD_ANIMS(kAID_B_TS2, kGAD_bxB_TS2, kGAD_frB_TS2, kGAD_exB_TS2);
    SET_BOARD_ANIMS(kAID_CT_ROLLBWD2BASE, kGAD_bxCT_ROLLBWD2BASE, kGAD_frCT_ROLLBWD2BASE, kGAD_exCT_ROLLBWD2BASE);
    SET_BOARD_ANIMS(kAID_GU_FROMBUTTFWD, kGAD_bxGU_FROMBUTTFWD, kGAD_frGU_FROMBUTTFWD, kGAD_exGU_FROMBUTTFWD);
    SET_BOARD_ANIMS(kAID_GU_FROMBUTTRIGHT, kGAD_bxGU_FROMBUTTRIGHT, kGAD_frGU_FROMBUTTRIGHT, kGAD_exGU_FROMBUTTRIGHT);
    SET_BOARD_ANIMS(kAID_GU_FROMFACEBWD, kGAD_bxGU_FROMFACEBWD, kGAD_frGU_FROMFACEBWD, kGAD_exGU_FROMFACEBWD);
    SET_BOARD_ANIMS(kAID_GU_FROMFACEFWD, kGAD_bxGU_FROMFACEFWD, kGAD_frGU_FROMFACEFWD, kGAD_exGU_FROMFACEFWD);
    SET_BOARD_ANIMS(kAID_GU_FROMFACERIGHT, kGAD_bxGU_FROMFACERIGHT, kGAD_frGU_FROMFACERIGHT, kGAD_exGU_FROMFACERIGHT);
    SET_BOARD_ANIMS(kAID_CT_CRUNCH2BASE, kGAD_bxCT_CRUNCH2BASE, kGAD_frCT_CRUNCH2BASE, kGAD_exCT_CRUNCH2BASE);
    SET_BOARD_ANIMS(kAID_CT_STRETCH2BASE, kGAD_bxCT_STRETCH2BASE, kGAD_frCT_STRETCH2BASE, kGAD_exCT_STRETCH2BASE);
    SET_BOARD_ANIMS(kAID_GU_FROMBUTTRIGHT2FAKIE, kGAD_Invalid, kGAD_Invalid, kGAD_exGU_FROMBUTTRIGHT2FAKIE);
    SET_BOARD_ANIMS(kAID_GU_FROMFACERIGHT2FAKIE, kGAD_Invalid, kGAD_Invalid, kGAD_exGU_FROMFACERIGHT2FAKIE);
    SET_BOARD_ANIMS(kAID_RS_CYCLEBASE, kGAD_bxRS_CYCLEBASE, kGAD_frRS_CYCLEBASE, kGAD_exRS_CYCLEBASE);
    SET_BOARD_ANIMS(kAID_RS_FAKIE, kGAD_bxRS_CYCLEBASE, kGAD_frRS_CYCLEBASE, kGAD_exRS_FAKIE);
    SET_BOARD_ANIMS(kAID_RS_FSANTIC, kGAD_bxRS_FSANTIC, kGAD_frRS_FSANTIC, kGAD_exRS_FSANTIC);
    SET_BOARD_ANIMS(kAID_RS_BSANTIC, kGAD_bxRS_BSANTIC, kGAD_frRS_BSANTIC, kGAD_exRS_BSANTIC);
    SET_BOARD_ANIMS(kAID_RSR_REG2FS, kGAD_bxRSR_REG2FS, kGAD_frRSR_REG2FS, kGAD_exRSR_REG2FS);
    SET_BOARD_ANIMS(kAID_RSR_FAKIE2FS, kGAD_bxRSR_FAKIE2FS, kGAD_frRSR_FAKIE2FS, kGAD_exRSR_FAKIE2FS);
    SET_BOARD_ANIMS(kAID_RSR_REG2BS, kGAD_bxRSR_REG2BS, kGAD_frRSR_REG2BS, kGAD_exRSR_REG2BS);
    SET_BOARD_ANIMS(kAID_RSR_FAKIE2BS, kGAD_bxRSR_FAKIE2BS, kGAD_frRSR_FAKIE2BS, kGAD_exRSR_FAKIE2BS);
    SET_BOARD_ANIMS(kAID_RSR_FS2REG, kGAD_bxRSR_FS2REG, kGAD_frRSR_FS2REG, kGAD_exRSR_FS2REG);
    SET_BOARD_ANIMS(kAID_RSR_FS2FAKIE, kGAD_bxRSR_FS2FAKIE, kGAD_frRSR_FS2FAKIE, kGAD_exRSR_FS2FAKIE);
    SET_BOARD_ANIMS(kAID_RSR_BS2REG, kGAD_bxRSR_BS2REG, kGAD_frRSR_BS2REG, kGAD_exRSR_BS2REG);
    SET_BOARD_ANIMS(kAID_RSR_BS2FAKIE, kGAD_bxRSR_BS2FAKIE, kGAD_frRSR_BS2FAKIE, kGAD_exRSR_BS2FAKIE);
    SET_BOARD_ANIMS(kAID_RSJ_BSTAKEOFF, kGAD_bxRSJ_BSTAKEOFF, kGAD_frRSJ_BSTAKEOFF, kGAD_exRSJ_BSTAKEOFF);
    SET_BOARD_ANIMS(kAID_RSJ_FSTAKEOFF, kGAD_bxRSJ_FSTAKEOFF, kGAD_frRSJ_FSTAKEOFF, kGAD_exRSJ_FSTAKEOFF);
    SET_BOARD_ANIMS(kAID_RSJ_TOFSROT, kGAD_bxRSJ_TOFSROT, kGAD_frRSJ_TOFSROT, kGAD_exRSJ_TOFSROT);
    SET_BOARD_ANIMS(kAID_RSJ_TOBSROT, kGAD_bxRSJ_TOBSROT, kGAD_frRSJ_TOBSROT, kGAD_exRSJ_TOBSROT);
    SET_BOARD_ANIMS(kAID_RSJ_TOFLIPFWD, kGAD_bxRSJ_TOFLIPFWD, kGAD_frRSJ_TOFLIPFWD, kGAD_exRSJ_TOFLIPFWD);
    SET_BOARD_ANIMS(kAID_RSJ_TOFLIPBWD, kGAD_bxRSJ_TOFLIPBWD, kGAD_frRSJ_TOFLIPBWD, kGAD_exRSJ_TOFLIPBWD);
    SET_BOARD_ANIMS(kAID_RSJ_FS_TOFLIPFWD, kGAD_bxRSJ_FS_TOFLIPFWD, kGAD_frRSJ_FS_TOFLIPFWD, kGAD_exRSJ_FS_TOFLIPFWD);
    SET_BOARD_ANIMS(kAID_RSJ_FS_TOFLIPBWD, kGAD_bxRSJ_FS_TOFLIPBWD, kGAD_frRSJ_FS_TOFLIPBWD, kGAD_exRSJ_FS_TOFLIPBWD);
    SET_BOARD_ANIMS(kAID_RSJ_FS_TOFSROT, kGAD_bxRSJ_FS_TOFSROT, kGAD_frRSJ_FS_TOFSROT, kGAD_exRSJ_FS_TOFSROT);
    SET_BOARD_ANIMS(kAID_RSJ_FS_TOBSROT, kGAD_bxRSJ_FS_TOBSROT, kGAD_frRSJ_FS_TOBSROT, kGAD_exRSJ_FS_TOBSROT);
    SET_BOARD_ANIMS(kAID_RSJ_BS_TOFLIPFWD, kGAD_bxRSJ_BS_TOFLIPFWD, kGAD_frRSJ_BS_TOFLIPFWD, kGAD_exRSJ_BS_TOFLIPFWD);
    SET_BOARD_ANIMS(kAID_RSJ_BS_TOFLIPBWD, kGAD_bxRSJ_BS_TOFLIPBWD, kGAD_frRSJ_BS_TOFLIPBWD, kGAD_exRSJ_BS_TOFLIPBWD);
    SET_BOARD_ANIMS(kAID_RSJ_BS_TOFSROT, kGAD_bxRSJ_BS_TOFSROT, kGAD_frRSJ_BS_TOFSROT, kGAD_exRSJ_BS_TOFSROT);
    SET_BOARD_ANIMS(kAID_RSJ_BS_TOBSROT, kGAD_bxRSJ_BS_TOBSROT, kGAD_frRSJ_BS_TOBSROT, kGAD_exRSJ_BS_TOBSROT);
    SET_BOARD_ANIMS(kAID_RSA_INTOFSAIR, kGAD_bxRSA_INTOFSAIR, kGAD_frRSA_INTOFSAIR, kGAD_exRSA_INTOFSAIR);
    SET_BOARD_ANIMS(kAID_RSA_INTOBSAIR, kGAD_bxRSA_INTOBSAIR, kGAD_frRSA_INTOBSAIR, kGAD_exRSA_INTOBSAIR);
    SET_BOARD_ANIMS(kAID_RSA_FS_INTOFSROT, kGAD_bxRSA_FS_INTOFSROT, kGAD_frRSA_FS_INTOFSROT, kGAD_exRSA_FS_INTOFSROT);
    SET_BOARD_ANIMS(kAID_RSA_FS_INTOBSROT, kGAD_bxRSA_FS_INTOBSROT, kGAD_frRSA_FS_INTOBSROT, kGAD_exRSA_FS_INTOBSROT);
    SET_BOARD_ANIMS(kAID_RSA_FS_INTOFLIPFWD, kGAD_bxRSA_FS_INTOFLIPFWD, kGAD_frRSA_FS_INTOFLIPFWD, kGAD_exRSA_FS_INTOFLIPFWD);
    SET_BOARD_ANIMS(kAID_RSA_FS_INTOFLIPBWD, kGAD_bxRSA_FS_INTOFLIPBWD, kGAD_frRSA_FS_INTOFLIPBWD, kGAD_exRSA_FS_INTOFLIPBWD);
    SET_BOARD_ANIMS(kAID_RSA_BS_INTOFSROT, kGAD_bxRSA_BS_INTOFSROT, kGAD_frRSA_BS_INTOFSROT, kGAD_exRSA_BS_INTOFSROT);
    SET_BOARD_ANIMS(kAID_RSA_BS_INTOBSROT, kGAD_bxRSA_BS_INTOBSROT, kGAD_frRSA_BS_INTOBSROT, kGAD_exRSA_BS_INTOBSROT);
    SET_BOARD_ANIMS(kAID_RSA_BS_INTOFLIPFWD, kGAD_bxRSA_BS_INTOFLIPFWD, kGAD_frRSA_BS_INTOFLIPFWD, kGAD_exRSA_BS_INTOFLIPFWD);
    SET_BOARD_ANIMS(kAID_RSA_BS_INTOFLIPBWD, kGAD_bxRSA_BS_INTOFLIPBWD, kGAD_frRSA_BS_INTOFLIPBWD, kGAD_exRSA_BS_INTOFLIPBWD);
    SET_BOARD_ANIMS(kAID_T_CANADIAN, kGAD_bxT_CANADIAN, kGAD_frT_CANADIAN, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_CHICKENSALAD, kGAD_bxT_CHICKENSALAD, kGAD_frT_CHICKENSALAD, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_MELANCHOLY, kGAD_bxT_MELANCHOLY, kGAD_frT_MELANCHOLY, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_ROASTBEEF, kGAD_bxT_ROASTBEEF, kGAD_frT_ROASTBEEF, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_SEATBELTAIR, kGAD_bxT_SEATBELTAIR, kGAD_frT_SEATBELTAIR, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_SLOBAIR, kGAD_bxT_SLOBAIR, kGAD_frT_SLOBAIR, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_SPAGHETTI, kGAD_bxT_SPAGHETTI, kGAD_frT_SPAGHETTI, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_STALEMASKY, kGAD_bxT_STALEMASKY, kGAD_frT_STALEMASKY, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_SWISSCHEESE, kGAD_bxT_SWISSCHEESE, kGAD_frT_SWISSCHEESE, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_T_CRAIL, kGAD_bxT_CRAIL, kGAD_frT_CRAIL, kGAD_exT_CRAIL);
    SET_BOARD_ANIMS(kAID_T_FLYINGSQUIRREL, kGAD_bxT_FLYINGSQUIRREL, kGAD_frT_FLYINGSQUIRREL, kGAD_exT_FLYINGSQUIRREL);
    SET_BOARD_ANIMS(kAID_T_IGUANA, kGAD_bxT_IGUANA, kGAD_frT_IGUANA, kGAD_exT_IGUANA);
    SET_BOARD_ANIMS(kAID_T_INDY, kGAD_bxT_INDY, kGAD_frT_INDY, kGAD_exT_INDY);
    SET_BOARD_ANIMS(kAID_T_JAPAN, kGAD_bxT_JAPAN, kGAD_frT_JAPAN, kGAD_exT_JAPAN);
    SET_BOARD_ANIMS(kAID_T_LEIN, kGAD_bxT_LEIN, kGAD_frT_LEIN, kGAD_exT_LEIN);
    SET_BOARD_ANIMS(kAID_T_METHOD, kGAD_bxT_METHOD, kGAD_frT_METHOD, kGAD_exT_METHOD);
    SET_BOARD_ANIMS(kAID_T_MUTE, kGAD_bxT_MUTE, kGAD_frT_MUTE, kGAD_exT_MUTE);
    SET_BOARD_ANIMS(kAID_T_NOSEGRAB, kGAD_bxT_NOSEGRAB, kGAD_frT_NOSEGRAB, kGAD_exT_NOSEGRAB);
    SET_BOARD_ANIMS(kAID_T_NUCLEAR, kGAD_bxT_NUCLEAR, kGAD_frT_NUCLEAR, kGAD_exT_NUCLEAR);
    SET_BOARD_ANIMS(kAID_T_ROCKET, kGAD_bxT_ROCKET, kGAD_frT_ROCKET, kGAD_exT_ROCKET);
    SET_BOARD_ANIMS(kAID_T_STALEFISH, kGAD_bxT_STALEFISH, kGAD_frT_STALEFISH, kGAD_exT_STALEFISH);
    SET_BOARD_ANIMS(kAID_T_STIFFY, kGAD_bxT_STIFFY, kGAD_frT_STIFFY, kGAD_exT_STIFFY);
    SET_BOARD_ANIMS(kAID_T_TAILGRAB, kGAD_bxT_TAILGRAB, kGAD_frT_TAILGRAB, kGAD_exT_TAILGRAB);
    SET_BOARD_ANIMS(kAID_T_EXPERIMENT, kGAD_bxT_EXPERIMENT, kGAD_frT_EXPERIMENT, kGAD_exT_EXPERIMENT);
    SET_BOARD_ANIMS(kAID_T_CROSS, kGAD_Invalid, kGAD_Invalid, kGAD_exT_CROSS);
    SET_BOARD_ANIMS(kAID_T_SKUNK, kGAD_Invalid, kGAD_Invalid, kGAD_exT_SKUNK);
    SET_BOARD_ANIMS(kAID_TW_CANADIAN, kGAD_bxTW_CANADIAN, kGAD_frTW_CANADIAN, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_CHICKENSALAD, kGAD_bxTW_CHICKENSALAD, kGAD_frTW_CHICKENSALAD, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_MELANCHOLY, kGAD_bxTW_MELANCHOLY, kGAD_frTW_MELANCHOLY, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_ROASTBEEF, kGAD_bxTW_ROASTBEEF, kGAD_frTW_ROASTBEEF, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_SEATBELTAIR, kGAD_bxTW_SEATBELTAIR, kGAD_frTW_SEATBELTAIR, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_SLOBAIR, kGAD_bxTW_SLOBAIR, kGAD_frTW_SLOBAIR, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_SPAGHETTI, kGAD_bxTW_SPAGHETTI, kGAD_frTW_SPAGHETTI, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_STALEMASKY, kGAD_bxTW_STALEMASKY, kGAD_frTW_STALEMASKY, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_SWISSCHEESE, kGAD_bxTW_SWISSCHEESE, kGAD_frTW_SWISSCHEESE, kGAD_Invalid);
    SET_BOARD_ANIMS(kAID_TW_CRAIL, kGAD_bxTW_CRAIL, kGAD_frTW_CRAIL, kGAD_exTW_CRAIL);
    SET_BOARD_ANIMS(kAID_TW_FLYINGSQUIRREL, kGAD_bxTW_FLYINGSQUIRREL, kGAD_frTW_FLYINGSQUIRREL, kGAD_exTW_FLYINGSQUIRREL);
    SET_BOARD_ANIMS(kAID_TW_IGUANA, kGAD_bxTW_IGUANA, kGAD_frTW_IGUANA, kGAD_exTW_IGUANA);
    SET_BOARD_ANIMS(kAID_TW_INDY, kGAD_bxTW_INDY, kGAD_frTW_INDY, kGAD_exTW_INDY);
    SET_BOARD_ANIMS(kAID_TW_JAPAN, kGAD_bxTW_JAPAN, kGAD_frTW_JAPAN, kGAD_exTW_JAPAN);
    SET_BOARD_ANIMS(kAID_TW_LEIN, kGAD_bxTW_LEIN, kGAD_frTW_LEIN, kGAD_exTW_LEIN);
    SET_BOARD_ANIMS(kAID_TW_METHOD, kGAD_bxTW_METHOD, kGAD_frTW_METHOD, kGAD_exTW_METHOD);
    SET_BOARD_ANIMS(kAID_TW_MUTE, kGAD_bxTW_MUTE, kGAD_frTW_MUTE, kGAD_exTW_MUTE);
    SET_BOARD_ANIMS(kAID_TW_NOSEGRAB, kGAD_bxTW_NOSEGRAB, kGAD_frTW_NOSEGRAB, kGAD_exTW_NOSEGRAB);
    SET_BOARD_ANIMS(kAID_TW_NUCLEAR, kGAD_bxTW_NUCLEAR, kGAD_frTW_NUCLEAR, kGAD_exTW_NUCLEAR);
    SET_BOARD_ANIMS(kAID_TW_ROCKET, kGAD_bxTW_ROCKET, kGAD_frTW_ROCKET, kGAD_exTW_ROCKET);
    SET_BOARD_ANIMS(kAID_TW_STALEFISH, kGAD_bxTW_STALEFISH, kGAD_frTW_STALEFISH, kGAD_exTW_STALEFISH);
    SET_BOARD_ANIMS(kAID_TW_STIFFY, kGAD_bxTW_STIFFY, kGAD_frTW_STIFFY, kGAD_exTW_STIFFY);
    SET_BOARD_ANIMS(kAID_TW_TAILGRAB, kGAD_bxTW_TAILGRAB, kGAD_frTW_TAILGRAB, kGAD_exTW_TAILGRAB);
    SET_BOARD_ANIMS(kAID_TW_EXPERIMENT, kGAD_bxTW_EXPERIMENT, kGAD_frTW_EXPERIMENT, kGAD_exTW_EXPERIMENT);
    SET_BOARD_ANIMS(kAID_TW_CROSS, kGAD_Invalid, kGAD_Invalid, kGAD_exTW_CROSS);
    SET_BOARD_ANIMS(kAID_TW_SKUNK, kGAD_Invalid, kGAD_Invalid, kGAD_exTW_SKUNK);
    SET_BOARD_ANIMS(kAID_R_CRUISE2FINISH, kGAD_bxR_CRUISE2FINISH, kGAD_frR_CRUISE2FINISH, kGAD_exR_CRUISE2FINISH);
    SET_BOARD_ANIMS(kAID_B_CRUISE2CRASH, kGAD_frB_CRUISE2CRASH, kGAD_frB_CRUISE2CRASH, kGAD_frB_CRUISE2CRASH);
    SET_RIDER_ANIMS(kAID_CYCLESTILL,
        kGAD_ed2ED_CYCLESTILL, kGAD_kr2KS_CYCLESTILL, kGAD_lu2LS_CYCLESTILL, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_Invalid, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid, kGAD_mr2MS_CYCLESTILL);
    SET_RIDER_ANIMS(kAID_CYCLEBWD,
        kGAD_ed2ED_CYCLEBWD, kGAD_kr2KS_CYCLEBWD, kGAD_lu2LS_CYCLEBWDFAST, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEBWDFAST);
    SET_RIDER_ANIMS(kAID_CYCLEBWDFAST,
        kGAD_ed2ED_CYCLEBWDFAST, kGAD_kr2KS_CYCLEBWDFAST, kGAD_lu2LS_CYCLEBWDFAST, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEBWDFAST);
    SET_RIDER_ANIMS(kAID_CYCLEDOWN,
        kGAD_ed2ED_CYCLEDOWN, kGAD_kr2KS_CYCLEDOWN, kGAD_lu2LS_CYCLEDOWN, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEDOWN);
    SET_RIDER_ANIMS(kAID_CYCLEFWD,
        kGAD_ed2ED_CYCLEFWD, kGAD_kr2KS_CYCLEFWD, kGAD_lu2LS_CYCLEFWDFAST, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEFWDFAST);
    SET_RIDER_ANIMS(kAID_CYCLEFWDFAST,
        kGAD_ed2ED_CYCLEFWDFAST, kGAD_kr2KS_CYCLEFWDFAST, kGAD_lu2LS_CYCLEFWDFAST, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEFWDFAST);
    SET_RIDER_ANIMS(kAID_CYCLELEFT,
        kGAD_ed2ED_CYCLELEFT, kGAD_kr2KS_CYCLELEFT, kGAD_lu2LS_CYCLEBWDFAST, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEBWDFAST);
    SET_RIDER_ANIMS(kAID_CYCLERIGHT,
        kGAD_ed2ED_CYCLERIGHT, kGAD_kr2KS_CYCLERIGHT, kGAD_lu2LS_CYCLERIGHT, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLERIGHT);
    SET_RIDER_ANIMS(kAID_CYCLEUP,
        kGAD_ed2ED_CYCLEUP, kGAD_kr2KS_CYCLEUP, kGAD_lu2LS_CYCLEUP, kGAD_Invalid, kGAD_Invalid, kGAD_Invalid,
        kGAD_jp2JS_CYCLEFWDFAST, kGAD_Invalid, kGAD_ps2PS_CYCLEFWDFAST, kGAD_Invalid, kGAD_br2BS_CYCLEFWDFAST,
        kGAD_mr2MS_CYCLEUP);
    SET_RIDER_ANIMS(kAID_FEINIT,
        kGAD_feEDFEINIT, kGAD_feKAFEINIT, kGAD_feLUFEINIT, kGAD_feMAFEINIT, kGAD_feMOFEINIT, kGAD_feZOFEINIT, kGAD_feJPFEINIT,
        kGAD_feELFEINIT, kGAD_fePSFEINIT, kGAD_feSEFEINIT, kGAD_feBRFEINIT, kGAD_feMRFEINIT);
    SET_RIDER_ANIMS(kAID_FE_TRANS1,
        kGAD_feEDFE_TRANS1, kGAD_feKAFE_TRANS1, kGAD_feLUFE_TRANS1, kGAD_feMAFE_TRANS1, kGAD_feMOFE_TRANS1,
        kGAD_feZOFE_TRANS1, kGAD_feJPFE_TRANS1, kGAD_feELFE_TRANS1, kGAD_fePSFE_TRANS1, kGAD_feSEFE_TRANS1,
        kGAD_feBRFE_TRANS1, kGAD_feMRFE_TRANS1);
    SET_RIDER_ANIMS(kAID_FE_TRANS2,
        kGAD_feEDFE_TRANS2, kGAD_feKAFE_TRANS2, kGAD_feLUFE_TRANS2, kGAD_feMAFE_TRANS2, kGAD_feMOFE_TRANS2,
        kGAD_feZOFE_TRANS2, kGAD_feJPFE_TRANS2, kGAD_feELFE_TRANS2, kGAD_fePSFE_TRANS2, kGAD_feSEFE_TRANS2,
        kGAD_feBRFE_TRANS2, kGAD_feMRFE_TRANS2);
    SET_RIDER_ANIMS(kAID_FE_TRANS3,
        kGAD_feEDFE_TRANS3, kGAD_feKAFE_TRANS3, kGAD_feLUFE_TRANS3, kGAD_feMAFE_TRANS3, kGAD_feMOFE_TRANS3,
        kGAD_feZOFE_TRANS3, kGAD_feJPFE_TRANS3, kGAD_feELFE_TRANS3, kGAD_fePSFE_TRANS3, kGAD_feSEFE_TRANS3,
        kGAD_feBRFE_TRANS3, kGAD_feMRFE_TRANS3);
    SET_RIDER_ANIMS(kAID_FE_TRANS4,
        kGAD_feEDFE_TRANS4, kGAD_feKAFE_TRANS4, kGAD_feLUFE_TRANS4, kGAD_feMAFE_TRANS4, kGAD_feMOFE_TRANS4,
        kGAD_feZOFE_TRANS4, kGAD_feJPFE_TRANS4, kGAD_feELFE_TRANS4, kGAD_fePSFE_TRANS4, kGAD_feSEFE_TRANS4,
        kGAD_feBRFE_TRANS4, kGAD_feMRFE_TRANS4);
    SET_RIDER_ANIMS(kAID_FE_CYCLE,
        kGAD_feEDFE_CYCLE, kGAD_feKAFE_CYCLE, kGAD_feLUFE_CYCLE, kGAD_feMAFE_CYCLE, kGAD_feMOFE_CYCLE, kGAD_feZOFE_CYCLE,
        kGAD_feJPFE_CYCLE, kGAD_feELFE_CYCLE, kGAD_fePSFE_CYCLE, kGAD_feSEFE_CYCLE, kGAD_feBRFE_CYCLE, kGAD_feMRFE_CYCLE);

    int variant = 0;
    for (int i = 0; i < kAID_Num; i++) {
        gSequenceVariants[i].Count = 0;
    }
    ADD_VARIANT(variant, kAID_R_PUSHTS, kGAD_bxR_PUSHTS, kGAD_frR_PUSHTS, kGAD_exR_PUSHTS);
    ADD_VARIANT(variant, kAID_R_PUSHTS, kGAD_bxR_PUSHTS2, kGAD_frR_PUSHTS2, kGAD_exR_PUSHTS2);
    ADD_VARIANT(variant, kAID_R_PUSHTS, kGAD_bxR_PUSHTS3, kGAD_frR_PUSHTS3, kGAD_exR_PUSHTS3);
    ADD_VARIANT(variant, kAID_R_ELBOWHS, kGAD_bxR_ELBOWHS, kGAD_frR_ELBOWHS, kGAD_exR_ELBOWHS);
    ADD_VARIANT(variant, kAID_R_ELBOWHS, kGAD_bxR_ELBOWHS2, kGAD_frR_ELBOWHS2, kGAD_exR_ELBOWHS2);
    ADD_VARIANT(variant, kAID_R_ELBOWHS, kGAD_bxR_ELBOWHS3, kGAD_frR_ELBOWHS3, kGAD_exR_ELBOWHS3);
    ADD_VARIANT(variant, kAID_R_COMBATFWD, kGAD_bxR_COMBATFWD1, kGAD_frR_COMBATFWD1, kGAD_exR_COMBATFWD1);
    ADD_VARIANT(variant, kAID_R_COMBATBWD, kGAD_bxR_COMBATBWD1, kGAD_frR_COMBATBWD1, kGAD_exR_COMBATBWD1);
    ADD_VARIANT(variant, kAID_R_BOBBLESM, kGAD_bxR_BOBBLESM1, kGAD_frR_BOBBLESM1, kGAD_exR_BOBBLESM1);
    ADD_VARIANT(variant, kAID_R_BOBBLESM, kGAD_bxR_BOBBLESM2, kGAD_frR_BOBBLESM2, kGAD_exR_BOBBLESM2);
    ADD_VARIANT(variant, kAID_R_BOBBLEM, kGAD_bxR_BOBBLEM1, kGAD_frR_BOBBLEM1, kGAD_exR_BOBBLEM1);
    ADD_VARIANT(variant, kAID_R_BOBBLEM, kGAD_bxR_BOBBLEM2, kGAD_frR_BOBBLEM2, kGAD_exR_BOBBLEM2);
    ADD_VARIANT(variant, kAID_L_ATOMIC, kGAD_bxL_ATOMIC, kGAD_frL_ATOMIC, kGAD_exL_ATOMIC);
    ADD_VARIANT(variant, kAID_L_ATOMIC, kGAD_bxL_ATOMIC2, kGAD_frL_ATOMIC2, kGAD_exL_ATOMIC2);
    ADD_VARIANT(variant, kAID_L_ATOMIC, kGAD_bxL_ATOMIC3, kGAD_frL_ATOMIC3, kGAD_exL_ATOMIC3);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS1, kGAD_frRR_POS1, kGAD_exRR_POS1);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS2, kGAD_frRR_POS2, kGAD_exRR_POS2);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS3, kGAD_frRR_POS3, kGAD_exRR_POS3);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS4, kGAD_frRR_POS4, kGAD_exRR_POS4);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS5, kGAD_frRR_POS5, kGAD_exRR_POS5);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS6, kGAD_frRR_POS6, kGAD_exRR_POS6);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS7, kGAD_frRR_POS7, kGAD_exRR_POS7);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS8, kGAD_frRR_POS8, kGAD_exRR_POS8);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS9, kGAD_frRR_POS9, kGAD_exRR_POS9);
    ADD_VARIANT(variant, kAID_RR_POS, kGAD_bxRR_POS10, kGAD_frRR_POS10, kGAD_exRR_POS10);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG1, kGAD_frRR_NEG1, kGAD_exRR_NEG1);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG2, kGAD_frRR_NEG2, kGAD_exRR_NEG2);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG3, kGAD_frRR_NEG3, kGAD_exRR_NEG3);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG4, kGAD_frRR_NEG4, kGAD_exRR_NEG4);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG5, kGAD_frRR_NEG5, kGAD_exRR_NEG5);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG6, kGAD_frRR_NEG6, kGAD_exRR_NEG6);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG7, kGAD_frRR_NEG7, kGAD_exRR_NEG7);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG8, kGAD_frRR_NEG8, kGAD_exRR_NEG8);
    ADD_VARIANT(variant, kAID_RR_NEG, kGAD_bxRR_NEG9, kGAD_frRR_NEG9, kGAD_exRR_NEG9);
    ADD_VARIANT(variant, kAID_RT_AITAUNT, kGAD_bxRT_AITAUNT1, kGAD_frRT_AITAUNT1, kGAD_exRT_AITAUNT1);
    ADD_VARIANT(variant, kAID_RT_AITAUNT, kGAD_bxRT_AITAUNT2, kGAD_frRT_AITAUNT2, kGAD_exRT_AITAUNT2);
    ADD_VARIANT(variant, kAID_RT_AITAUNT, kGAD_bxRT_AITAUNT3, kGAD_frRT_AITAUNT3, kGAD_exRT_AITAUNT3);
    ADD_VARIANT(variant, kAID_RT_AITAUNT, kGAD_bxRT_AITAUNT4, kGAD_frRT_AITAUNT4, kGAD_exRT_AITAUNT4);
    ADD_VARIANT(variant, kAID_RT_AITAUNT, kGAD_bxRT_AITAUNT5, kGAD_frRT_AITAUNT5, kGAD_exRT_AITAUNT5);
    ADD_VARIANT(variant, kAID_RT_TAUNTHS, kGAD_bxRT_TAUNTHS1, kGAD_frRT_TAUNTHS1, kGAD_exRT_TAUNTHS1);
    ADD_VARIANT(variant, kAID_RT_TAUNTHS, kGAD_bxRT_TAUNTHS2, kGAD_frRT_TAUNTHS2, kGAD_exRT_TAUNTHS2);
    ADD_VARIANT(variant, kAID_RT_TAUNTHS, kGAD_bxRT_TAUNTHS3, kGAD_frRT_TAUNTHS3, kGAD_exRT_TAUNTHS3);
    ADD_VARIANT(variant, kAID_RT_TAUNTHS, kGAD_bxRT_TAUNTHS4, kGAD_frRT_TAUNTHS4, kGAD_exRT_TAUNTHS4);
    ADD_VARIANT(variant, kAID_RT_TAUNTHS, kGAD_bxRT_TAUNTHS5, kGAD_frRT_TAUNTHS5, kGAD_exRT_TAUNTHS5);
    ADD_VARIANT(variant, kAID_RT_TAUNTTS, kGAD_bxRT_TAUNTTS1, kGAD_frRT_TAUNTTS1, kGAD_exRT_TAUNTTS1);
    ADD_VARIANT(variant, kAID_RT_TAUNTTS, kGAD_bxRT_TAUNTTS2, kGAD_frRT_TAUNTTS2, kGAD_exRT_TAUNTTS2);
    ADD_VARIANT(variant, kAID_RT_TAUNTTS, kGAD_bxRT_TAUNTTS3, kGAD_frRT_TAUNTTS3, kGAD_exRT_TAUNTTS3);
    ADD_VARIANT(variant, kAID_RT_TAUNTTS, kGAD_bxRT_TAUNTTS4, kGAD_frRT_TAUNTTS4, kGAD_exRT_TAUNTTS4);
    ADD_VARIANT(variant, kAID_RT_TAUNTTS, kGAD_bxRT_TAUNTTS5, kGAD_frRT_TAUNTTS5, kGAD_exRT_TAUNTTS5);
}
#undef SET_ANIM
#undef SET_BOARD_ANIMS
#undef SET_RIDER_ANIMS
#undef ADD_VARIANT

cBoarderAnim::cBoarderAnim()
{
    if (!gAnimMapReady) {
        initAnimMap();
        gAnimMapReady = 1;
    }
    reset();
}

void cBoarderAnim::reset()
{
    for (int i = 0; i < kSEQR_Num; i++) {
        Layers[i].clear();
        CurrentAnimID[i] = kAID_Invalid;
    }
    HeadingOffset = 0.0f;
    GraftingMask = ALL_JOINTS;
    FrameRateFactor = 1.0f;
    IsFlipped = false;
}

int cBoarderAnim::getCurrentAnimCategory(int layer)
{
    if (CurrentAnimID[layer] == kAID_Invalid) {
        return kANCAT_None;
    }
    return gRiderSequenceInfo[CurrentAnimID[layer]].AnimCategory;
}

void cBoarderAnim::changeHeadingOffset(float delta)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        Layers[i].changeHeadingOffset(delta);
    }
}

void cBoarderAnim::changeIsFlipped(bool isFlipped)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        Layers[i].setIsFlipped(isFlipped);
    }
}

// Descriptive names: the first sequence of a layer, and the node that ends the list.
static inline cSkelSequence* getHead(tSkelSequenceList* list) { return list->Head.Next; }
static inline cSkelSequence* getTail(tSkelSequenceList* list) { return &list->Tail; }

void cBoarderAnim::stopKind(int category)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = getTail(&Layers[i]);
        for (cBoarderSequence* sequence = static_cast<cBoarderSequence*>(getHead(&Layers[i])); sequence != end;
             sequence = static_cast<cBoarderSequence*>(sequence->Next)) {
            int id = sequence->Id;
            if (category == kANCAT_All || gRiderSequenceInfo[id].AnimCategory == category) {
                sequence->clearHoldFrame();
            }
        }
    }
}

void cBoarderAnim::removeAll()
{
    Layers[kSEQR_Graft].clear();
    CurrentAnimID[kSEQR_Graft] = kAID_Invalid;
}

void cBoarderAnim::blendOutAll()
{
    Layers[kSEQR_Graft].fadeOutAll(10);
}

// The animations that are mixed by what the rider does, for each kind of board. They stand further down.
// The names of the tables and of their columns are descriptive; the columns are named after the animations in them.
// The way the rider pushes in the air.
enum tAirDirection {
    AIR_BS, AIR_FS, AIR_FWD, AIR_BWD, AIR_STILL,
};
extern const int kAirDirectionAnims[][5];

// Turning to the toe or heel side: upright, crouched or half crouched. Half crouched is only for alpine boards.
enum tTurnAnim {
    TURN_TS, TURN_HS, TURN_CROUCHED_TS, TURN_CROUCHED_HS, TURN_NONE, TURN_NONE_CROUCHED, TURN_SLIDE_FS, TURN_SLIDE_BS,
    TURN_HALF_CROUCHED_TS, TURN_HALF_CROUCHED_HS,
};
extern const int kTurnAnims[][10];

// Winding up: upright, crouched, then the way the rider pushes, clockwise from the left.
enum tPrewindAnim {
    PREWIND_NONE, PREWIND_CROUCHED, PREWIND_LEFT, PREWIND_MISTY_FS, PREWIND_FWD, PREWIND_MISTY_BS, PREWIND_RIGHT,
    PREWIND_RODEO_BS, PREWIND_BWD, PREWIND_RODEO_FS,
};
extern const int kPrewindAnims[][10][5]; // the last index is an eRailslideMode

// Leaning on a rail.
enum tRailTurnAnim {
    RAIL_RIGHT, RAIL_CROUCHED_RIGHT, RAIL_LEFT, RAIL_CROUCHED_LEFT, RAIL_STRAIGHT, RAIL_CROUCHED_STRAIGHT,
};
extern const int kRailTurnAnims[][6][5]; // the last index is an eRailslideMode

extern const int kAirCycleAnims[]; // being in the air without a trick

// Changing to switch.
enum tSwitchAnim {
    SWITCH_UPRIGHT, SWITCH_CROUCHED,
};
extern const int kSwitchAnims[][2];

// Descriptive name. Not bracket of math/eamath.h, which has other branches.
static inline float clamp(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

int cBoarderAnim::startSequence(cBoarderSequence* sequence, tSkelSequenceList* list, int id, int offset, int start)
{
    int animation = mapAIDToGAD(id, Rider);
    if (animation == kGAD_Invalid) {
        sequence->destroy();
        return kAID_Invalid;
    }
    tRiderSequenceInfo* info = &gRiderSequenceInfo[id];
    sequence->HasExpireRule = true;
    sequence->setId(id);
    sequence->Unknown28 = 1;
    setAnimID(sequence, 0, animation);
    sequence->IsFlipped = IsFlipped;
    sequence->HeadingOffset = HeadingOffset;
    sequence->setCount(1);
    sequence->GraftingMask = GraftingMask;
    int frame = 0;
    switch (start) {
    case PLAY_FROM_MARK_1:
        if (sequence->getMark(0) != tSequenceFrames::kNone) {
            frame = sequence->getMark(0);
        }
        break;
    case PLAY_FROM_MARK_2:
        if (sequence->getMark(1) != tSequenceFrames::kNone) {
            frame = sequence->getMark(1);
        }
        break;
    case PLAY_FROM_MARK_3:
        if (sequence->getMark(2) != tSequenceFrames::kNone) {
            frame = sequence->getMark(2);
        }
        break;
    case PLAY_FROM_MARK_4:
        if (sequence->getMark(3) != tSequenceFrames::kNone) {
            frame = sequence->getMark(3);
        }
        break;
    case PLAY_FROM_END:
        frame = sequence->getNumFrames() - 1;
        break;
    case PLAY_FROM_START:
        break;
    }
    frame += offset;
    sequence->setFrame(0, frame);
    sequence->FrameRateFactor = FrameRateFactor;
    switch (info->UpdateRule) {
    case UPDATE_HOLD_MARK:
        sequence->HoldFrame = sequence->getMark(1);
        break;
    case UPDATE_HOLD_LAST:
        sequence->HoldFrame = sequence->getNumFrames() - 1;
        break;
    case UPDATE_CYCLE:
        sequence->IsLooping = true;
        break;
    }
    sequence->Weight = 1.0f;
    sequence->setFadeOutFrame(info->FadeOutFrames);
    int frames = info->FadeInFrames;
    if (frames == 0) {
        list->clear();
        removeAll();
    } else if (list == &Layers[kSEQR_Graft] || list->Head.Next != &list->Tail) {
        list->clearExpireRules();
        list->fadeOutAll(frames);
        sequence->Weight = 0.0f;
        sequence->fadeIn(frames);
    }
    list->addHead(sequence);
    return id;
}

void cBoarderAnim::checkForSoundEvents(cBoarderSequence* sequence)
{
    for (int i = 0; i < 4; i++) {
        if (sequence->isSoundJustPassed(i)) {
            gpBXAudio->PlayScriptEvent(Rider, sequence->getSound(i));
        }
    }
}

void cBoarderAnim::updateAnimation(float timeWarp)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = &(Layers + i)->Tail;
        for (cSkelSequence* node = (Layers + i)->Head.Next; node != end; node = node->Next) {
            updateRule(static_cast<cBoarderSequence*>(node), timeWarp);
        }
    }
    setupAnimation();
}

void cBoarderAnim::updateRule(cBoarderSequence* sequence, float timeWarp)
{
    switch (gRiderSequenceInfo[sequence->Id].UpdateRule) {
    case UPDATE_FWD:
        onUpdateFWD(sequence, timeWarp);
        break;
    case UPDATE_HOLD_MARK:
        updateHoldMark(sequence, timeWarp);
        break;
    case UPDATE_HOLD_LAST:
        onUpdateHOLD_LAST(sequence, timeWarp);
        break;
    case UPDATE_CYCLE:
        onUpdateCYCLE(sequence, timeWarp);
        break;
    case UPDATE_TURN:
        updateTurn(sequence, timeWarp);
        break;
    case UPDATE_SWITCH:
        updateSwitch(sequence, timeWarp);
        break;
    case UPDATE_TAKEOFF:
        updateTakeoff(sequence);
        break;
    case UPDATE_RAIL:
        onUpdateASYNC_RAIL(sequence, timeWarp);
        break;
    case UPDATE_AIR_CYCLE:
        updateAirCycle(sequence);
        break;
    case UPDATE_AIR_ADJ:
        onUpdateASYNC_AIR_ADJ(sequence);
        break;
    case UPDATE_PREWIND:
        onUpdateASYNC_PREWIND(sequence);
        break;
    case UPDATE_GATEROCK:
        onUpdateASYNC_GATEROCK(sequence);
        break;
    }
    checkForSoundEvents(sequence);
    sequence->update();
}

void cBoarderAnim::expireRule(cBoarderSequence* sequence)
{
    int id = sequence->Id;
    int layer = gRiderSequenceInfo[id].SequencerID;
    if (sequence->HasExpireRule) {
        switch (gRiderSequenceInfo[id].ExpireRule) {
        case EXPIRE_NOP:
            CurrentAnimID[layer] = onExpireNOP(sequence, id);
            break;
        case EXPIRE_INTO_CRUISE:
            CurrentAnimID[layer] = onExpireINTO_CRUISE(sequence);
            break;
        case EXPIRE_INTO_AIR:
            CurrentAnimID[layer] = onExpireINTO_AIR(sequence);
            break;
        case EXPIRE_INTO_FAKIE_CRUISE:
            CurrentAnimID[layer] = expireIntoFakieCruise(sequence);
            break;
        case EXPIRE_INTO_SPIN_CYCLE:
            CurrentAnimID[layer] = onExpireINTO_SPIN_CYC(sequence);
            break;
        case EXPIRE_INTO_CRUNCH_CYCLE:
            CurrentAnimID[layer] = expireIntoCrunchCycle(sequence);
            break;
        case EXPIRE_INTO_FALLING_CYCLE:
            CurrentAnimID[layer] = expireIntoFallingCycle(sequence);
            break;
        case EXPIRE_SWITCH:
            CurrentAnimID[layer] = expireSwitch(sequence);
            break;
        }
    } else {
        Layers[layer].expire(sequence);
    }
}

void cBoarderAnim::expireAnimation()
{
    cBoarderSequence* ended[12];
    int count = 0;
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = getTail(&Layers[i]);
        for (cSkelSequence* node = getHead(&Layers[i]); node != end; node = node->Next) {
            if (node->HasExpired) {
                ended[count++] = static_cast<cBoarderSequence*>(node);
            }
        }
    }
    for (int j = 0; j < count; j++) {
        expireRule(ended[j]);
    }
}

void cBoarderAnim::setupAnimation()
{
    cBoarderSequence* sequences[12];
    cBoarderSequence* sequence;
    int count = 0;
    for (int i = 0; i < kSEQR_Num; i++) {
        cSkelSequence* end = getTail(&Layers[i]);
        for (sequence = static_cast<cBoarderSequence*>(getHead(&Layers[i])); sequence != end;
             sequence = static_cast<cBoarderSequence*>(sequence->Next)) {
            if (sequence->Weight > 0.0f) {
                sequences[count++] = sequence;
            }
        }
    }
    for (int i = 0; i < Rider->Model.getNumSkeletons(); i++) {
        cBoarderSkeleton* skeleton = Rider->Model.getSkeleton(i);
        int partId = skeleton->PartId;
        skeleton->reset();
        for (int j = 0; j < count; j++) {
            sequence = sequences[j];
            for (int k = 0; k < sequence->Count; k++) {
                tSequenceAnim* anim = sequence->Animations[k];
                if (sequence->Weights[k] != 0.0f) {
                    for (int m = 0; m < anim->Frames->ChildCount; m++) {
                        tSequenceAnim* child = anim->Children[m];
                        if (child->Frames->PartId == partId) {
                            skeleton->addAnim(child, sequence->Frames[k], sequence->Weights[k] * sequence->Weight,
                                              sequence->HeadingOffset, sequence->IsFlipped, sequence->GraftingMask);
                        }
                    }
                }
            }
        }
        skeleton->mixAnimations();
    }
}

t4Vector cBoarderAnim::getCurrentAnimPosition(int layer)
{
    int animation = mapAIDToGAD(CurrentAnimID[layer], Rider);
    tAnimKey key = gAnimBankMan.getKey(animation);
    t4Vector position;
    gAnimBankMan.getPosition(key, position);
    position *= Rider->Entry->Scale;
    return position;
}

int cBoarderAnim::getAnimSoundFrame(int id)
{
    int animation = mapAIDToGAD(id, Rider);
    tAnimKey key = gAnimBankMan.getKey(animation);
    for (int i = 0; i < 4; i++) {
        int frame = gAnimBankMan.getSoundFrame(key, i);
        if (frame >= 0) {
            return frame;
        }
    }
    return -1;
}

void cBoarderAnim::setAnimSound(int id, int sound)
{
    int animation = mapAIDToGAD(id, Rider);
    tAnimKey key = gAnimBankMan.getKey(animation);
    for (int i = 0; i < 4; i++) {
        if (gAnimBankMan.getSoundFrame(key, i) >= 0) {
            gAnimBankMan.setSound(key, i, sound);
            break;
        }
    }
    if (sound == -1) {
        for (int i = 0; i < 4; i++) {
            gAnimBankMan.setSound(key, i, -1);
        }
    }
}

int cBoarderAnim::play(int id, int offset, int start)
{
    int layer = gRiderSequenceInfo[id].SequencerID;
    tSkelSequenceList* list = &Layers[layer];
    CurrentAnimID[layer] = startSequence(list->newSequence(), list, id, offset, start);
    gpBXAudio->OnAnimStarted(getCurrentAnimCategory(layer));
    return CurrentAnimID[layer];
}

int cBoarderAnim::getCurrentAnimID(int layer)
{
    return CurrentAnimID[layer];
}

float cBoarderAnim::getCurrentAnimMarkTime(int mark, int layer)
{
    int animation = mapAIDToGAD(CurrentAnimID[layer], Rider);
    tAnimKey key = gAnimBankMan.getKey(animation);
    return gAnimBankMan.getMarkTime(key, mark - 1);
}

float cBoarderAnim::getCurrentAnimFramePercent(int layer)
{
    cBoarderSequence* sequence = Layers[layer].getSequence(CurrentAnimID[layer]);
    if (!sequence) {
        return 1.0f;
    }
    return sequence->getProgress();
}

float cBoarderAnim::getCurrentAnimDuration(int layer)
{
    cBoarderSequence* sequence = Layers[layer].getSequence(CurrentAnimID[layer]);
    if (!sequence) {
        return 0.0f;
    }
    return sequence->getNumFrames() / (sequence->FrameRateFactor * 30.0f);
}

int cBoarderAnim::isCurrentAnimEndFlag(int layer)
{
    cBoarderSequence* sequence = Layers[layer].getSequence(CurrentAnimID[layer]);
    if (sequence) {
        return sequence->hasEnded();
    }
    return 0;
}

int cBoarderAnim::isCurrentAnimEventSet(int mark, int layer)
{
    cBoarderSequence* sequence = Layers[layer].getSequence(CurrentAnimID[layer]);
    return sequence->isEventSet(mark - 1);
}

int cBoarderAnim::isCurrentAnimEventJustSet(int mark, int layer)
{
    cBoarderSequence* sequence = Layers[layer].getSequence(CurrentAnimID[layer]);
    return sequence->isEventJustSet(mark - 1);
}

void cBoarderAnim::updateAirCycle(cBoarderSequence* sequence)
{
    float progress = Rider->AirCycle.X;
    setAnimID(sequence, 0, kAirCycleAnims[Rider->BoardKind]);
    sequence->setWeight(0, 1.0f);
    sequence->setCount(1);
    sequence->setProgress(0, progress);
}

void cBoarderAnim::onUpdateASYNC_AIR_ADJ(cBoarderSequence* sequence)
{
    float x = Rider->AirAdjRotLR;
    int board = Rider->BoardKind;
    float y = Rider->AirAdjRotFB;
    if (x == 0.0f && y == 0.0f) {
        setAnimID(sequence, 0, kAirDirectionAnims[board][AIR_STILL]);
        sequence->setFrame(0, 0.0f);
        sequence->setWeight(0, 1.0f);
        sequence->setCount(1);
        return;
    }
    // The two animations next to the direction are mixed; the four directions are 90 degrees (1.5707964) apart.
    float angle = Rider->IsRidingFakie ? EA::Math::fATan2(-y, -x) : EA::Math::fATan2(y, x);
    float rest = 0.0f;
    if (angle >= EA::Math::kPi / 2.0f) {
        rest = angle - EA::Math::kPi / 2.0f;
        setAnimID(sequence, 0, kAirDirectionAnims[board][AIR_BS]);
        setAnimID(sequence, 1, kAirDirectionAnims[board][AIR_FWD]);
    } else if (angle >= 0.0f) {
        rest = angle - 0.0f;
        setAnimID(sequence, 0, kAirDirectionAnims[board][AIR_FWD]);
        setAnimID(sequence, 1, kAirDirectionAnims[board][AIR_FS]);
    } else if (angle <= -EA::Math::kPi / 2.0f) {
        rest = angle - (-EA::Math::kPi / 2.0f);
        setAnimID(sequence, 0, kAirDirectionAnims[board][AIR_BS]);
        setAnimID(sequence, 1, kAirDirectionAnims[board][AIR_BWD]);
    } else {
        rest = angle - 0.0f;
        setAnimID(sequence, 0, kAirDirectionAnims[board][AIR_BWD]);
        setAnimID(sequence, 1, kAirDirectionAnims[board][AIR_FS]);
    }
    float length = EA::Math::fSqrt(y * y + x * x);
    length = clamp(length, 0.0f, 1.0f);
    float weight = EA::Math::fAbs(rest) * 0.63661977f; // 1 / 90 degrees
    sequence->setCount(2);
    sequence->setWeight(0, weight);
    sequence->setWeight(1, 1.0f - weight);
    sequence->setProgress(0, length);
    sequence->setProgress(1, length);
}

void cBoarderAnim::updateSwitch(cBoarderSequence* sequence, float timeWarp)
{
    int board = Rider->BoardKind;
    float crouch = Rider->Crouch.X;
    setAnimID(sequence, 0, kSwitchAnims[board][SWITCH_UPRIGHT]);
    sequence->setCount(1);
    sequence->setWeight(0, 1.0f - crouch);
    sequence->updateFrames(timeWarp);
    setAnimID(sequence, 1, kSwitchAnims[board][SWITCH_CROUCHED]);
    sequence->setWeight(1, crouch);
    float progress = sequence->getProgress();
    sequence->setCount(2);
    sequence->setProgress(1, progress);
}

void cBoarderAnim::updateTurn(cBoarderSequence* sequence, float timeWarp)
{
    float lean = Rider->AnimLean.X;
    float leanAmount = EA::Math::fAbs(lean);
    float brake = Rider->Brake.X;
    float brakeAmount = EA::Math::fAbs(brake);
    float crouch = Rider->Crouch.X;
    int board = Rider->BoardKind;
    if (Rider->IsRidingFakie) {
        brake = -brake;
        lean = -lean;
    }
    // Straight on: a loop, upright and crouched mixed.
    if (lean == 0.0f && brakeAmount == 0.0f && (board != kBoard_Alpine || crouch == 1.0f || crouch == 0.0f)) {
        sequence->setCount(2);
        sequence->setWeight(0, 1.0f - crouch);
        sequence->setWeight(1, crouch);
        setAnimID(sequence, 0, kTurnAnims[board][TURN_NONE]);
        setAnimID(sequence, 1, kTurnAnims[board][TURN_NONE_CROUCHED]);
        sequence->IsLooping = true;
        sequence->updateFrames(timeWarp);
        return;
    }
    // A turn: how far into the animation goes by how far the rider leans. The alpine boards have a third one between upright
    // and crouched. While braking the turn is mixed with the slide instead.
    if (brakeAmount == 0.0f) {
        if (board == kBoard_Alpine) {
            float twice = crouch * 2.0f;
            if (crouch < 0.5f) {
                sequence->setWeight(0, 1.0f - twice);
                sequence->setWeight(1, twice);
                if (lean > 0.0f) {
                    setAnimID(sequence, 0, kTurnAnims[kBoard_Alpine][TURN_HS]);
                    setAnimID(sequence, 1, kTurnAnims[kBoard_Alpine][TURN_HALF_CROUCHED_HS]);
                } else {
                    setAnimID(sequence, 0, kTurnAnims[kBoard_Alpine][TURN_TS]);
                    setAnimID(sequence, 1, kTurnAnims[kBoard_Alpine][TURN_HALF_CROUCHED_TS]);
                }
            } else {
                sequence->setWeight(0, 2.0f - twice);
                sequence->setWeight(1, twice - 1.0f);
                if (lean > 0.0f) {
                    setAnimID(sequence, 0, kTurnAnims[kBoard_Alpine][TURN_HALF_CROUCHED_HS]);
                    setAnimID(sequence, 1, kTurnAnims[kBoard_Alpine][TURN_CROUCHED_HS]);
                } else {
                    setAnimID(sequence, 0, kTurnAnims[kBoard_Alpine][TURN_HALF_CROUCHED_TS]);
                    setAnimID(sequence, 1, kTurnAnims[kBoard_Alpine][TURN_CROUCHED_TS]);
                }
            }
        } else {
            sequence->setWeight(0, 1.0f - crouch);
            sequence->setWeight(1, crouch);
            if (lean > 0.0f) {
                setAnimID(sequence, 0, kTurnAnims[board][TURN_HS]);
                setAnimID(sequence, 1, kTurnAnims[board][TURN_CROUCHED_HS]);
            } else {
                setAnimID(sequence, 0, kTurnAnims[board][TURN_TS]);
                setAnimID(sequence, 1, kTurnAnims[board][TURN_CROUCHED_TS]);
            }
        }
        sequence->setCount(2);
        sequence->setProgress(0, leanAmount);
        sequence->setProgress(1, leanAmount);
    } else {
        sequence->setCount(2);
        sequence->setWeight(0, 1.0f - brakeAmount);
        sequence->setWeight(1, brakeAmount);
        if (lean > 0.0f) {
            setAnimID(sequence, 0, kTurnAnims[board][TURN_HS]);
        } else {
            setAnimID(sequence, 0, kTurnAnims[board][TURN_TS]);
        }
        if (brake > 0.0f) {
            setAnimID(sequence, 1, kTurnAnims[board][TURN_SLIDE_FS]);
        } else {
            setAnimID(sequence, 1, kTurnAnims[board][TURN_SLIDE_BS]);
        }
        sequence->setProgress(0, leanAmount);
        sequence->setProgress(1, brakeAmount);
    }
}

void cBoarderAnim::onUpdateASYNC_GATEROCK(cBoarderSequence* sequence)
{
    sequence->setProgress(0, Rider->GateRock.X);
}

void cBoarderAnim::onUpdateASYNC_PREWIND(cBoarderSequence* sequence)
{
    float spin = Rider->PrewindSpin.X;
    int mode = Rider->RailslideMode;
    float crouch = Rider->Crouch.X;
    float flip = Rider->PrewindFlip.X;
    int board = Rider->BoardKind;
    if (spin == 0.0f && flip == 0.0f) {
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_NONE][mode]);
        sequence->setFrame(0, 0.0f);
        sequence->setWeight(0, 1.0f - crouch);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_CROUCHED][mode]);
        sequence->setCount(2);
        sequence->setWeight(1, crouch);
        sequence->setProgress(1, crouch);
        return;
    }
    // The two animations next to the direction are mixed; the eight directions are 45 degrees (0.7853982) apart. Upright,
    // the rider doesn't wind up, so the crouch weighs them too.
    float angle = Rider->IsRidingFakie ? EA::Math::fATan2(-flip, -spin) : EA::Math::fATan2(flip, spin);
    float rest = 0.0f;
    if (angle >= deg2rad(135)) {
        rest = angle - deg2rad(135);
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_LEFT][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_MISTY_FS][mode]);
    } else if (angle >= EA::Math::kPi / 2.0f) {
        rest = angle - EA::Math::kPi / 2.0f;
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_MISTY_FS][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_FWD][mode]);
    } else if (angle >= deg2rad(45)) {
        rest = angle - deg2rad(45);
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_FWD][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_MISTY_BS][mode]);
    } else if (angle >= 0.0f) {
        rest = angle - 0.0f;
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_MISTY_BS][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_RIGHT][mode]);
    } else if (angle <= deg2rad(-135)) {
        rest = angle - deg2rad(-135);
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_LEFT][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_RODEO_FS][mode]);
    } else if (angle <= -EA::Math::kPi / 2.0f) {
        rest = angle - (-EA::Math::kPi / 2.0f);
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_RODEO_FS][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_BWD][mode]);
    } else if (angle <= deg2rad(-45)) {
        rest = angle - deg2rad(-45);
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_BWD][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_RODEO_BS][mode]);
    } else {
        rest = angle - 0.0f;
        setAnimID(sequence, 0, kPrewindAnims[board][PREWIND_RODEO_BS][mode]);
        setAnimID(sequence, 1, kPrewindAnims[board][PREWIND_RIGHT][mode]);
    }
    float length = EA::Math::fSqrt(flip * flip + spin * spin);
    length = clamp(length, 0.0f, 1.0f);
    float weight = EA::Math::fAbs(rest) * 1.2732395f; // 1 / 45 degrees
    sequence->setProgress(0, length);
    sequence->setWeight(0, crouch * weight);
    sequence->setProgress(1, length);
    sequence->setWeight(1, crouch * (1.0f - weight));
    setAnimID(sequence, 2, kPrewindAnims[board][PREWIND_NONE][mode]);
    sequence->setCount(3);
    sequence->setFrame(2, 0.0f);
    sequence->setWeight(2, 1.0f - crouch);
}

void cBoarderAnim::onUpdateASYNC_RAIL(cBoarderSequence* sequence, float timeWarp)
{
    float crouch = Rider->Crouch.X;
    float lean = Rider->Lean.X;
    float amount = EA::Math::fAbs(lean);
    int mode = Rider->RailslideMode;
    int board = Rider->getBoardKind();
    sequence->setCount(2);
    sequence->setWeight(0, 1.0f - crouch);
    sequence->setWeight(1, crouch);
    if (amount == 0.0f || mode == kRSM_Riding || mode == kRSM_Fakie) {
        setAnimID(sequence, 0, kRailTurnAnims[board][RAIL_STRAIGHT][mode]);
        setAnimID(sequence, 1, kRailTurnAnims[board][RAIL_CROUCHED_STRAIGHT][mode]);
        sequence->IsLooping = true;
        sequence->updateFrames(timeWarp);
        return;
    }
    if (lean > 0.0f) {
        setAnimID(sequence, 0, kRailTurnAnims[board][RAIL_RIGHT][mode]);
        setAnimID(sequence, 1, kRailTurnAnims[board][RAIL_CROUCHED_RIGHT][mode]);
    } else {
        setAnimID(sequence, 0, kRailTurnAnims[board][RAIL_LEFT][mode]);
        setAnimID(sequence, 1, kRailTurnAnims[board][RAIL_CROUCHED_LEFT][mode]);
    }
    sequence->setProgress(0, amount);
    sequence->setProgress(1, amount);
}

void cBoarderAnim::updateTakeoff(cBoarderSequence* sequence)
{
    sequence->setProgress(0, 1.0f - Rider->Crouch.X);
}

void cBoarderAnim::onUpdateFWD(cBoarderSequence* sequence, float timeWarp)
{
    sequence->updateFrames(timeWarp);
}

void cBoarderAnim::updateHoldMark(cBoarderSequence* sequence, float timeWarp)
{
    sequence->updateFrames(timeWarp);
}

void cBoarderAnim::onUpdateHOLD_LAST(cBoarderSequence* sequence, float timeWarp)
{
    sequence->updateFrames(timeWarp);
}

void cBoarderAnim::onUpdateCYCLE(cBoarderSequence* sequence, float timeWarp)
{
    sequence->updateFrames(timeWarp);
}

int cBoarderAnim::expireIntoFakieCruise(cBoarderSequence* sequence)
{
    Layers[kSEQR_Body].expire(sequence);
    return play(kAID_R_FAKIECRUISE, 0, PLAY_FROM_START);
}

int cBoarderAnim::onExpireINTO_CRUISE(cBoarderSequence* sequence)
{
    Layers[kSEQR_Body].expire(sequence);
    cBoarder* rider = Rider;
    rider->Brake.clear();
    rider->Crouch.clear();
    return play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
}

// By kind of board (see above).
extern const int kAirCycleAnims[4] = {
    kGAD_bxJ_AIRT2S, kGAD_frJ_AIRT2S, kGAD_exJ_AIRT2S,
};

// By kind of board (see above).
extern const int kAirDirectionAnims[3][5] = {
    { kGAD_bxAA_BS, kGAD_bxAA_FS, kGAD_bxAA_FWD, kGAD_bxAA_BWD, kGAD_bxJ_AIRT2S },
    { kGAD_frAA_BS, kGAD_frAA_FS, kGAD_frAA_FWD, kGAD_frAA_BWD, kGAD_frJ_AIRT2S },
    { kGAD_exAA_BS, kGAD_exAA_FS, kGAD_exAA_FWD, kGAD_exAA_BWD, kGAD_exJ_AIRT2S },
};

// By kind of board (see above).
extern const int kSwitchAnims[3][2] = {
    { kGAD_bxR_SWITCH, kGAD_bxRC_SWITCH },
    { kGAD_frR_SWITCH, kGAD_frRC_SWITCH },
    { kGAD_exR_SWITCH, kGAD_exR_SWITCH },
};

// By kind of board (see above).
extern const int kTurnAnims[3][10] = {
    {
        kGAD_bxR_TURNTS, kGAD_bxR_TURNHS, kGAD_bxRC_TURNTS, kGAD_bxRC_TURNHS, kGAD_bxRL_BASECYCLEFAST, kGAD_bxRL_CROUCHCYCLE,
        kGAD_bxR_INTOSIDESLIDEFS, kGAD_bxR_INTOSIDESLIDEBS, kGAD_Invalid, kGAD_Invalid,
    },
    {
        kGAD_frR_TURNTS, kGAD_frR_TURNHS, kGAD_frRC_TURNTS, kGAD_frRC_TURNHS, kGAD_frRL_BASECYCLEFAST, kGAD_frRL_CROUCHCYCLE,
        kGAD_frR_INTOSIDESLIDEFS, kGAD_frR_INTOSIDESLIDEBS, kGAD_Invalid, kGAD_Invalid,
    },
    {
        kGAD_exR_TURNTS, kGAD_exR_TURNHS, kGAD_exRC_TURNTS, kGAD_exRC_TURNHS, kGAD_exRL_BASECYCLEFAST, kGAD_exRL_CROUCHCYCLE,
        kGAD_exR_INTOSIDESLIDEFS, kGAD_exR_INTOSIDESLIDEBS, kGAD_exR50_TURNTS, kGAD_exR50_TURNHS,
    },
};

// By kind of board (see above).
extern const int kPrewindAnims[3][10][5] = {
    {
        { kGAD_bxR_TURNTS, kGAD_bxR_TURNTS, kGAD_bxR_TURNTS, kGAD_bxRS_FSANTIC, kGAD_bxRS_BSANTIC },
        { kGAD_bxC_ANTIC, kGAD_bxC_ANTIC, kGAD_bxC_ANTIC, kGAD_bxRS_FSANTIC, kGAD_bxRS_BSANTIC },
        { kGAD_bxJ_PWDLEFT, kGAD_bxJ_PWDLEFT, kGAD_bxJ_PWDLEFT, kGAD_bxRSJ_FS_PWFSROT, kGAD_bxRSJ_BS_PWFSROT },
        { kGAD_bxJ_PWDMISTYFS, kGAD_bxJ_PWDMISTYFS, kGAD_bxJ_PWDMISTYFS, kGAD_bxRSJ_FS_PWFSROT, kGAD_bxRSJ_BS_PWFSROT },
        { kGAD_bxJ_PWDFWD, kGAD_bxJ_PWDFWD, kGAD_bxJ_PWDFWD, kGAD_bxRSJ_FS_PWFWD, kGAD_bxRSJ_BS_PWBWD },
        { kGAD_bxJ_PWDMISTYBS, kGAD_bxJ_PWDMISTYBS, kGAD_bxJ_PWDMISTYBS, kGAD_bxRSJ_FS_PWBSROT, kGAD_bxRSJ_BS_PWBSROT },
        { kGAD_bxJ_PWDRIGHT, kGAD_bxJ_PWDRIGHT, kGAD_bxJ_PWDRIGHT, kGAD_bxRSJ_FS_PWBSROT, kGAD_bxRSJ_BS_PWBSROT },
        { kGAD_bxJ_PWDRODEOBS, kGAD_bxJ_PWDRODEOBS, kGAD_bxJ_PWDRODEOBS, kGAD_bxRSJ_FS_PWBSROT, kGAD_bxRSJ_BS_PWBSROT },
        { kGAD_bxJ_PWDBWD, kGAD_bxJ_PWDBWD, kGAD_bxJ_PWDBWD, kGAD_bxRSJ_FS_PWBWD, kGAD_bxRSJ_BS_PWFWD },
        { kGAD_bxJ_PWDRODEOFS, kGAD_bxJ_PWDRODEOFS, kGAD_bxJ_PWDRODEOFS, kGAD_bxRSJ_FS_PWFSROT, kGAD_bxRSJ_BS_PWFSROT },
    },
    {
        { kGAD_frR_TURNTS, kGAD_frR_TURNTS, kGAD_frR_TURNTS, kGAD_frRS_FSANTIC, kGAD_frRS_BSANTIC },
        { kGAD_frC_ANTIC, kGAD_frC_ANTIC, kGAD_frC_ANTIC, kGAD_frRS_FSANTIC, kGAD_frRS_BSANTIC },
        { kGAD_frJ_PWDLEFT, kGAD_frJ_PWDLEFT, kGAD_frJ_PWDLEFT, kGAD_frRSJ_FS_PWFSROT, kGAD_frRSJ_BS_PWFSROT },
        { kGAD_frJ_PWDMISTYFS, kGAD_frJ_PWDMISTYFS, kGAD_frJ_PWDMISTYFS, kGAD_frRSJ_FS_PWFSROT, kGAD_frRSJ_BS_PWFSROT },
        { kGAD_frJ_PWDFWD, kGAD_frJ_PWDFWD, kGAD_frJ_PWDFWD, kGAD_frRSJ_FS_PWFWD, kGAD_frRSJ_BS_PWBWD },
        { kGAD_frJ_PWDMISTYBS, kGAD_frJ_PWDMISTYBS, kGAD_frJ_PWDMISTYBS, kGAD_frRSJ_FS_PWBSROT, kGAD_frRSJ_BS_PWBSROT },
        { kGAD_frJ_PWDRIGHT, kGAD_frJ_PWDRIGHT, kGAD_frJ_PWDRIGHT, kGAD_frRSJ_FS_PWBSROT, kGAD_frRSJ_BS_PWBSROT },
        { kGAD_frJ_PWDRODEOBS, kGAD_frJ_PWDRODEOBS, kGAD_frJ_PWDRODEOBS, kGAD_frRSJ_FS_PWBSROT, kGAD_frRSJ_BS_PWBSROT },
        { kGAD_frJ_PWDBWD, kGAD_frJ_PWDBWD, kGAD_frJ_PWDBWD, kGAD_frRSJ_FS_PWBWD, kGAD_frRSJ_BS_PWFWD },
        { kGAD_frJ_PWDRODEOFS, kGAD_frJ_PWDRODEOFS, kGAD_frJ_PWDRODEOFS, kGAD_frRSJ_FS_PWFSROT, kGAD_frRSJ_BS_PWFSROT },
    },
    {
        { kGAD_exR_TURNTS, kGAD_exR_TURNTS, kGAD_exR_TURNTS, kGAD_exRS_FSANTIC, kGAD_exRS_BSANTIC },
        { kGAD_exC_ANTIC, kGAD_exC_ANTIC, kGAD_exC_ANTIC, kGAD_exRS_FSANTIC, kGAD_exRS_BSANTIC },
        { kGAD_exJ_PWLEFT, kGAD_exJ_PWLEFT, kGAD_exJ_PWLEFT, kGAD_exRSJ_FS_PWFSROT, kGAD_exRSJ_BS_PWFSROT },
        { kGAD_exJ_PWMISTYFS, kGAD_exJ_PWMISTYFS, kGAD_exJ_PWMISTYFS, kGAD_exRSJ_FS_PWFSROT, kGAD_exRSJ_BS_PWFSROT },
        { kGAD_exJ_PWFWD, kGAD_exJ_PWFWD, kGAD_exJ_PWFWD, kGAD_exRSJ_FS_PWFWD, kGAD_exRSJ_BS_PWBWD },
        { kGAD_exJ_PWMISTYBS, kGAD_exJ_PWMISTYBS, kGAD_exJ_PWMISTYBS, kGAD_exRSJ_FS_PWBSROT, kGAD_exRSJ_BS_PWBSROT },
        { kGAD_exJ_PWRIGHT, kGAD_exJ_PWRIGHT, kGAD_exJ_PWRIGHT, kGAD_exRSJ_FS_PWBSROT, kGAD_exRSJ_BS_PWBSROT },
        { kGAD_exJ_PWRODEOBS, kGAD_exJ_PWRODEOBS, kGAD_exJ_PWRODEOBS, kGAD_exRSJ_FS_PWBSROT, kGAD_exRSJ_BS_PWBSROT },
        { kGAD_exJ_PWBWD, kGAD_exJ_PWBWD, kGAD_exJ_PWBWD, kGAD_exRSJ_FS_PWBWD, kGAD_exRSJ_BS_PWFWD },
        { kGAD_exJ_PWRODEOFS, kGAD_exJ_PWRODEOFS, kGAD_exJ_PWRODEOFS, kGAD_exRSJ_FS_PWFSROT, kGAD_exRSJ_BS_PWFSROT },
    },
};

// By kind of board (see above).
extern const int kRailTurnAnims[3][6][5] = {
    {
        { kGAD_bxR_TURNHS, kGAD_bxRS_CYCLEBASE, kGAD_bxRS_CYCLEBASE, kGAD_bxRS_FSRIGHT, kGAD_bxRS_BSRIGHT },
        { kGAD_bxRC_TURNHS, kGAD_bxRSC_CYCLE, kGAD_bxRSC_CYCLE, kGAD_bxRSC_FSRIGHT, kGAD_bxRSC_BSRIGHT },
        { kGAD_bxR_TURNTS, kGAD_bxRS_CYCLEBASE, kGAD_bxRS_CYCLEBASE, kGAD_bxRS_FSLEFT, kGAD_bxRS_BSLEFT },
        { kGAD_bxRC_TURNTS, kGAD_bxRSC_CYCLE, kGAD_bxRSC_CYCLE, kGAD_bxRSC_FSLEFT, kGAD_bxRSC_BSLEFT },
        { kGAD_bxR_TURNTS, kGAD_bxRS_CYCLEBASE, kGAD_bxRS_CYCLEBASE, kGAD_bxRS_CYCLEFS, kGAD_bxRS_CYCLEBS },
        { kGAD_bxRC_TURNTS, kGAD_bxRSC_CYCLE, kGAD_bxRSC_CYCLE, kGAD_bxRSC_CYCLEFS, kGAD_bxRSC_CYCLEBS },
    },
    {
        { kGAD_frR_TURNHS, kGAD_frRS_CYCLEBASE, kGAD_frRS_CYCLEBASE, kGAD_frRS_FSRIGHT, kGAD_frRS_BSRIGHT },
        { kGAD_frRC_TURNHS, kGAD_frRSC_CYCLE, kGAD_frRSC_CYCLE, kGAD_frRSC_FSRIGHT, kGAD_frRSC_BSRIGHT },
        { kGAD_frR_TURNTS, kGAD_frRS_CYCLEBASE, kGAD_frRS_CYCLEBASE, kGAD_frRS_FSLEFT, kGAD_frRS_BSLEFT },
        { kGAD_frRC_TURNTS, kGAD_frRSC_CYCLE, kGAD_frRSC_CYCLE, kGAD_frRSC_FSLEFT, kGAD_frRSC_BSLEFT },
        { kGAD_frR_TURNTS, kGAD_frRS_CYCLEBASE, kGAD_frRS_CYCLEBASE, kGAD_frRS_CYCLEFS, kGAD_frRS_CYCLEBS },
        { kGAD_frRC_TURNTS, kGAD_frRSC_CYCLE, kGAD_frRSC_CYCLE, kGAD_frRSC_CYCLEFS, kGAD_frRSC_CYCLEBS },
    },
    {
        { kGAD_exR_TURNHS, kGAD_exRS_CYCLEBASE, kGAD_exRS_CYCLEBASE, kGAD_exRS_FSRIGHT, kGAD_exRS_BSRIGHT },
        { kGAD_exRC_TURNHS, kGAD_exRSC_CYCLE, kGAD_exRSC_CYCLE, kGAD_exRSC_FSRIGHT, kGAD_exRSC_BSRIGHT },
        { kGAD_exR_TURNTS, kGAD_exRS_CYCLEBASE, kGAD_exRS_CYCLEBASE, kGAD_exRS_FSLEFT, kGAD_exRS_BSLEFT },
        { kGAD_exRC_TURNTS, kGAD_exRSC_CYCLE, kGAD_exRSC_CYCLE, kGAD_exRSC_FSLEFT, kGAD_exRSC_BSLEFT },
        { kGAD_exR_TURNTS, kGAD_exRS_CYCLEBASE, kGAD_exRS_FAKIE, kGAD_exRS_CYCLEFS, kGAD_exRS_CYCLEBS },
        { kGAD_exRC_TURNTS, kGAD_exRSC_CYCLE, kGAD_exRS_FAKIE, kGAD_exRSC_CYCLEFS, kGAD_exRSC_CYCLEBS },
    },
};

// Descriptive name: the animation that starts a spin or a flip, and the one that then goes round and round.
#define FOLLOW_WITH_CYCLE(startAnim, cycleAnim)      \
    case startAnim:                                  \
        id = play(cycleAnim, 0, PLAY_FROM_START);    \
        break;

int cBoarderAnim::onExpireINTO_SPIN_CYC(cBoarderSequence* sequence)
{
    int id = sequence->Id;
    Layers[kSEQR_Body].expire(sequence);
    switch (id) {
    FOLLOW_WITH_CYCLE(kAID_A_INTOFLIPBWD, kAID_A_FLIPCYCLEBWD)
    FOLLOW_WITH_CYCLE(kAID_A_INTOMISTYBS, kAID_A_MISTYCYCLEBS)
    FOLLOW_WITH_CYCLE(kAID_A_INTOMISTYFS, kAID_A_MISTYCYCLEFS)
    FOLLOW_WITH_CYCLE(kAID_A_INTORODEOBS, kAID_A_RODEOCYCLEBS)
    FOLLOW_WITH_CYCLE(kAID_A_INTORODEOFS, kAID_A_RODEOCYCLEFS)
    FOLLOW_WITH_CYCLE(kAID_A_INTOSPINBS, kAID_A_SPINCYCLEBS)
    FOLLOW_WITH_CYCLE(kAID_A_INTOSPINFS, kAID_A_SPINCYCLEFS)
    FOLLOW_WITH_CYCLE(kAID_RSA_FS_INTOBSROT, kAID_A_SPINCYCLEBS)
    FOLLOW_WITH_CYCLE(kAID_RSA_FS_INTOFSROT, kAID_A_SPINCYCLEFS)
    FOLLOW_WITH_CYCLE(kAID_RSA_FS_INTOFLIPBWD, kAID_A_FLIPCYCLEBWD)
    FOLLOW_WITH_CYCLE(kAID_RSA_BS_INTOBSROT, kAID_A_SPINCYCLEBS)
    FOLLOW_WITH_CYCLE(kAID_RSA_BS_INTOFSROT, kAID_A_SPINCYCLEFS)
    case kAID_A_INTOFLIPFWD:
    case kAID_RSA_FS_INTOFLIPFWD:
    FOLLOW_WITH_CYCLE(kAID_RSA_BS_INTOFLIPFWD, kAID_A_FLIPCYCLEFWD)
    FOLLOW_WITH_CYCLE(kAID_RSA_BS_INTOFLIPBWD, kAID_A_FLIPCYCLEFWD)
    }
    return id;
}

int cBoarderAnim::onExpireINTO_AIR(cBoarderSequence* sequence)
{
    Layers[kSEQR_Body].expire(sequence);
    return play(kAID_J_AIRT2S, 0, PLAY_FROM_START);
}

int cBoarderAnim::expireIntoCrunchCycle(cBoarderSequence* sequence)
{
    Layers[kSEQR_Body].expire(sequence);
    return play(kAID_CC_CRUNCHCYCLE, 0, PLAY_FROM_START);
}

int cBoarderAnim::expireIntoFallingCycle(cBoarderSequence* sequence)
{
    Layers[kSEQR_Body].expire(sequence);
    return play(kAID_F_FALLINGCYCLE, 0, PLAY_FROM_START);
}

int cBoarderAnim::expireSwitch(cBoarderSequence* sequence)
{
    Layers[kSEQR_Body].expire(sequence);
    if (Rider->BoardKind == kBoard_Alpine) {
        return play(kAID_R_FAKIECRUISE, 0, PLAY_FROM_START);
    }
    return play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
}

// Ends a sequence; the result is the id that follows, kAID_Invalid if it's the same one.
int cBoarderAnim::onExpireNOP(cBoarderSequence* sequence, int id)
{
    int next = kAID_Invalid;
    if (id != sequence->Id) {
        next = id;
    }
    Layers[gRiderSequenceInfo[id].SequencerID].expire(sequence);
    return next;
}

// The data stands after the functions, so that the file's start function is named after a function.
#include "ai/boarderanim_data.inc"

} // namespace ssx::online::tricky::ride
