// Copied from SSX Tricky's decomp (ai/boarderanim.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDERANIM_H
#define RIDE_AI_BOARDERANIM_H

#include "riding.h"
#include "math/eamath.h"
#include "math/vector.h"
#include "ai/skelsequencelist.h"
#include "ai/boardersequence.h"

namespace ssx::online::tricky::ride {
// Descriptive file name. The animation sequences of a rider, apart from ai/ai.h because ai/boarder.h needs them.

class cBoarder;
class cBxReplayFrame;

// The rider's animation sequences: the number play is called with. The type's name and the prefix are SSX 3's; the names are
// those of the animations the game plays for each (kAnimationNames by the tables initAnimMap fills), without the letters
// that say which board they are for. TS and HS are toe and heel side, FS and BS front and back side, T a grab, TW its tweak
// and UT an uber trick. 1 to 507 are scenes that are only reached by calculation: one for each rider and track, then the
// gate, fight, losing, winning, credits and continue scenes. kAID_CYCLE... moves a rider's hair, kAID_FE... is for the menus.
enum tAIAnimID {
    kAID_SG_FREERIDEAMBIENT = 0, kAID_Mac_Vgari, kAID_Mac_Vsnow, kAID_Mac_Velys, kAID_Mac_Vmesa, kAID_Mac_Vmerc,
    kAID_Mac_Vtoky, kAID_Mac_Valoh, kAID_Mac_Valas, kAID_Mac_Vuntr, kAID_Mac_Vpipe, kAID_Edd_Vgari, kAID_Edd_Vsnow,
    kAID_Edd_Velys, kAID_Edd_Vmesa, kAID_Edd_Vmerc, kAID_Edd_Vtoky, kAID_Edd_Valoh, kAID_Edd_Valas, kAID_Edd_Vuntr,
    kAID_Edd_Vpipe, kAID_Psy_Vgari, kAID_Psy_Vsnow, kAID_Psy_Velys, kAID_Psy_Vmesa, kAID_Psy_Vmerc, kAID_Psy_Vtoky,
    kAID_Psy_Valoh, kAID_Psy_Valas, kAID_Psy_Vuntr, kAID_Psy_Vpipe, kAID_Mob_Vgari, kAID_Mob_Vsnow, kAID_Mob_Velys,
    kAID_Mob_Vmesa, kAID_Mob_Vmerc, kAID_Mob_Vtoky, kAID_Mob_Valoh, kAID_Mob_Valas, kAID_Mob_Vuntr, kAID_Mob_Vpipe,
    kAID_Mar_Vgari, kAID_Mar_Vsnow, kAID_Mar_Velys, kAID_Mar_Vmesa, kAID_Mar_Vmerc, kAID_Mar_Vtoky, kAID_Mar_Valoh,
    kAID_Mar_Valas, kAID_Mar_Vuntr, kAID_Mar_Vpipe, kAID_Eli_Vgari, kAID_Eli_Vsnow, kAID_Eli_Velys, kAID_Eli_Vmesa,
    kAID_Eli_Vmerc, kAID_Eli_Vtoky, kAID_Eli_Valoh, kAID_Eli_Valas, kAID_Eli_Vuntr, kAID_Eli_Vpipe, kAID_Kao_Vgari,
    kAID_Kao_Vsnow, kAID_Kao_Velys, kAID_Kao_Vmesa, kAID_Kao_Vmerc, kAID_Kao_Vtoky, kAID_Kao_Valoh, kAID_Kao_Valas,
    kAID_Kao_Vuntr, kAID_Kao_Vpipe, kAID_JP_Vgari, kAID_JP_Vsnow, kAID_JP_Velys, kAID_JP_Vmesa, kAID_JP_Vmerc, kAID_JP_Vtoky,
    kAID_JP_Valoh, kAID_JP_Valas, kAID_JP_Vuntr, kAID_JP_Vpipe, kAID_See_Vgari, kAID_See_Vsnow, kAID_See_Velys,
    kAID_See_Vmesa, kAID_See_Vmerc, kAID_See_Vtoky, kAID_See_Valoh, kAID_See_Valas, kAID_See_Vuntr, kAID_See_Vpipe,
    kAID_Bro_Vgari, kAID_Bro_Vsnow, kAID_Bro_Velys, kAID_Bro_Vmesa, kAID_Bro_Vmerc, kAID_Bro_Vtoky, kAID_Bro_Valoh,
    kAID_Bro_Valas, kAID_Bro_Vuntr, kAID_Bro_Vpipe, kAID_Zoe_Vgari, kAID_Zoe_Vsnow, kAID_Zoe_Velys, kAID_Zoe_Vmesa,
    kAID_Zoe_Vmerc, kAID_Zoe_Vtoky, kAID_Zoe_Valoh, kAID_Zoe_Valas, kAID_Zoe_Vuntr, kAID_Zoe_Vpipe, kAID_Lut_Vgari,
    kAID_Lut_Vsnow, kAID_Lut_Velys, kAID_Lut_Vmesa, kAID_Lut_Vmerc, kAID_Lut_Vtoky, kAID_Lut_Valoh, kAID_Lut_Valas,
    kAID_Lut_Vuntr, kAID_Lut_Vpipe, kAID_SG_GLIDE1, kAID_SG_MAD, kAID_SG_POLISHBOARD, kAID_SG_TALK1, kAID_SG_SITLEGSTRETCH,
    kAID_SG_BINDING, kAID_SG_CROUCHING, kAID_SG_TALKA1, kAID_SG_TALKA2, kAID_SG_TOUCHTOES, kAID_SG_WALLSTRETCH1,
    kAID_SG_WEIGHTSHIFT, kAID_SG_CROUCHSTRETCH, kAID_SG_POLISHBOARDWALL, kAID_SG_TWIST, kAID_SG_TALKB1, kAID_SG_TALKB2,
    kAID_SG_TALK4, kAID_SG_GLIDE2, kAID_SG_SITNERVOUS, kAID_SG_SQUATSTRETCH, kAID_SG_STRETCH1, kAID_SG_TALKC1, kAID_SG_TALKC2,
    kAID_FL_Common1, kAID_FL_Common2, kAID_FL_Common3, kAID_FL_Common4, kAID_FL_Common5, kAID_GAT_6COM1a, kAID_GAT_6COM1b,
    kAID_GAT_6COM1c, kAID_GAT_6COM1d, kAID_GAT_6COM1e, kAID_GAT_6COM1f, kAID_GAT_6COM2a, kAID_GAT_6COM2b, kAID_GAT_6COM2c,
    kAID_GAT_6COM2d, kAID_GAT_6COM2e, kAID_GAT_6COM2f, kAID_GAT_6COM3a, kAID_GAT_6COM3b, kAID_GAT_6COM3c, kAID_GAT_6COM3d,
    kAID_GAT_6COM3e, kAID_GAT_6COM3f, kAID_GAT_6COM4a, kAID_GAT_6COM4b, kAID_GAT_6COM4c, kAID_GAT_6COM4d, kAID_GAT_6COM4e,
    kAID_GAT_6COM4f, kAID_GAT_5COM1a, kAID_GAT_5COM1b, kAID_GAT_5COM1c, kAID_GAT_5COM1d, kAID_GAT_5COM1e, kAID_GAT_5COM2a,
    kAID_GAT_5COM2b, kAID_GAT_5COM2c, kAID_GAT_5COM2d, kAID_GAT_5COM2e, kAID_GAT_4COM1a, kAID_GAT_4COM1b, kAID_GAT_4COM1c,
    kAID_GAT_4COM1d, kAID_GAT_4COM2a, kAID_GAT_4COM2b, kAID_GAT_4COM2c, kAID_GAT_4COM2d, kAID_GAT_4COM3a, kAID_GAT_4COM3b,
    kAID_GAT_4COM3c, kAID_GAT_4COM3d, kAID_Mac_MAC_B1, kAID_Mob_MAC_B1, kAID_Mac_MAC_B2, kAID_Mob_MAC_B2, kAID_Mac_MAC_B3,
    kAID_Kao_MAC_B3, kAID_Mac_MAC_B4, kAID_Kao_MAC_B4, kAID_Edd_EDD_B1, kAID_Lut_EDD_B1, kAID_Edd_EDD_B2, kAID_Lut_EDD_B2,
    kAID_Edd_EDD_B3, kAID_Eli_EDD_B3, kAID_Edd_EDD_B4, kAID_Eli_EDD_B4, kAID_Psy_PSY_B1, kAID_Kao_PSY_B1, kAID_Psy_PSY_B2,
    kAID_Kao_PSY_B2, kAID_Psy_PSY_B3, kAID_Zoe_PSY_B3, kAID_Psy_PSY_B4, kAID_Zoe_PSY_B4, kAID_Mob_MOB_B1, kAID_JP_MOB_B1,
    kAID_Mob_MOB_B2, kAID_JP_MOB_B2, kAID_Mob_MOB_B3, kAID_Zoe_MOB_B3, kAID_Mob_MOB_B4, kAID_Zoe_MOB_B4, kAID_Mar_MAR_B1,
    kAID_Eli_MAR_B1, kAID_Mar_MAR_B2, kAID_Eli_MAR_B2, kAID_Mar_MAR_B3, kAID_See_MAR_B3, kAID_Mar_MAR_B4, kAID_See_MAR_B4,
    kAID_Eli_ELI_B1, kAID_Mar_ELI_B1, kAID_Eli_ELI_B2, kAID_Mar_ELI_B2, kAID_Eli_ELI_B3, kAID_Edd_ELI_B3, kAID_Eli_ELI_B4,
    kAID_Edd_ELI_B4, kAID_Kao_KAO_B1, kAID_Psy_KAO_B1, kAID_Kao_KAO_B2, kAID_Psy_KAO_B2, kAID_Kao_KAO_B3, kAID_Bro_KAO_B3,
    kAID_Kao_KAO_B4, kAID_Bro_KAO_B4, kAID_JP_JP_B1, kAID_Bro_JP_B1, kAID_JP_JP_B2, kAID_Bro_JP_B2, kAID_JP_JP_B3,
    kAID_Lut_JP_B3, kAID_JP_JP_B4, kAID_Lut_JP_B4, kAID_See_SEE_B1, kAID_Lut_SEE_B1, kAID_See_SEE_B2, kAID_Lut_SEE_B2,
    kAID_See_SEE_B3, kAID_Mar_SEE_B3, kAID_See_SEE_B4, kAID_Mar_SEE_B4, kAID_Bro_BRO_B1, kAID_Lut_BRO_B1, kAID_Bro_BRO_B2,
    kAID_Lut_BRO_B2, kAID_Bro_BRO_B3, kAID_Edd_BRO_B3, kAID_Bro_BRO_B4, kAID_Edd_BRO_B4, kAID_Zoe_ZOE_B1, kAID_JP_ZOE_B1,
    kAID_Zoe_ZOE_B2, kAID_JP_ZOE_B2, kAID_Zoe_ZOE_B3, kAID_Mob_ZOE_B3, kAID_Zoe_ZOE_B4, kAID_Mob_ZOE_B4, kAID_Lut_LUT_B1,
    kAID_Mac_LUT_B1, kAID_Lut_LUT_B2, kAID_Mac_LUT_B2, kAID_Lut_LUT_B3, kAID_JP_LUT_B3, kAID_Lut_LUT_B4, kAID_JP_LUT_B4,
    kAID_Mac_LOS_1, kAID_Mac_LOS_2, kAID_Mac_LOS_3, kAID_Mac_LOS_4, kAID_Edd_LOS_1, kAID_Edd_LOS_2, kAID_Edd_LOS_3,
    kAID_Edd_LOS_4, kAID_Psy_LOS_1, kAID_Psy_LOS_2, kAID_Psy_LOS_3, kAID_Psy_LOS_4, kAID_Mob_LOS_1, kAID_Mob_LOS_2,
    kAID_Mob_LOS_3, kAID_Mob_LOS_4, kAID_Mar_LOS_1, kAID_Mar_LOS_2, kAID_Mar_LOS_3, kAID_Mar_LOS_4, kAID_Eli_LOS_1,
    kAID_Eli_LOS_2, kAID_Eli_LOS_3, kAID_Eli_LOS_4, kAID_Kao_LOS_1, kAID_Kao_LOS_2, kAID_Kao_LOS_3, kAID_Kao_LOS_4,
    kAID_JP_LOS_1, kAID_JP_LOS_2, kAID_JP_LOS_3, kAID_JP_LOS_4, kAID_See_LOS_1, kAID_See_LOS_2, kAID_See_LOS_3,
    kAID_See_LOS_4, kAID_Bro_LOS_1, kAID_Bro_LOS_2, kAID_Bro_LOS_3, kAID_Bro_LOS_4, kAID_Zoe_LOS_1, kAID_Zoe_LOS_2,
    kAID_Zoe_LOS_3, kAID_Zoe_LOS_4, kAID_Lut_LOS_1, kAID_Lut_LOS_2, kAID_Lut_LOS_3, kAID_Lut_LOS_4, kAID_Mac_WIN_1,
    kAID_Mac_WIN_2, kAID_Mac_WIN_3, kAID_Mac_WIN_4, kAID_Edd_WIN_1, kAID_Edd_WIN_2, kAID_Edd_WIN_3, kAID_Edd_WIN_4,
    kAID_Psy_WIN_1, kAID_Psy_WIN_2, kAID_Psy_WIN_3, kAID_Psy_WIN_4, kAID_Mob_WIN_1, kAID_Mob_WIN_2, kAID_Mob_WIN_3,
    kAID_Mob_WIN_4, kAID_Mar_WIN_1, kAID_Mar_WIN_2, kAID_Mar_WIN_3, kAID_Mar_WIN_4, kAID_Eli_WIN_1, kAID_Eli_WIN_2,
    kAID_Eli_WIN_3, kAID_Eli_WIN_4, kAID_Kao_WIN_1, kAID_Kao_WIN_2, kAID_Kao_WIN_3, kAID_Kao_WIN_4, kAID_JP_WIN_1,
    kAID_JP_WIN_2, kAID_JP_WIN_3, kAID_JP_WIN_4, kAID_See_WIN_1, kAID_See_WIN_2, kAID_See_WIN_3, kAID_See_WIN_4,
    kAID_Bro_WIN_1, kAID_Bro_WIN_2, kAID_Bro_WIN_3, kAID_Bro_WIN_4, kAID_Zoe_WIN_1, kAID_Zoe_WIN_2, kAID_Zoe_WIN_3,
    kAID_Zoe_WIN_4, kAID_Lut_WIN_1, kAID_Lut_WIN_2, kAID_Lut_WIN_3, kAID_Lut_WIN_4, kAID_Mac_CRD_1, kAID_Mac_CRD_2,
    kAID_Edd_CRD_1, kAID_Edd_CRD_2, kAID_Psy_CRD_1, kAID_Psy_CRD_2, kAID_Mob_CRD_1, kAID_Mob_CRD_2, kAID_Mar_CRD_1,
    kAID_Mar_CRD_2, kAID_Eli_CRD_1, kAID_Eli_CRD_2, kAID_Kao_CRD_1, kAID_Kao_CRD_2, kAID_JP_CRD_1, kAID_JP_CRD_2,
    kAID_See_CRD_1, kAID_See_CRD_2, kAID_Bro_CRD_1, kAID_Bro_CRD_2, kAID_Zoe_CRD_1, kAID_Zoe_CRD_2, kAID_Lut_CRD_1,
    kAID_Lut_CRD_2, kAID_Mac_CON_1, kAID_Mac_CON_2, kAID_Mac_CON_3, kAID_Mac_CON_4, kAID_Mac_RCON_1, kAID_Mac_RCON_2,
    kAID_Mac_RCON_3, kAID_Mac_RCON_4, kAID_Edd_CON_1, kAID_Edd_CON_2, kAID_Edd_CON_3, kAID_Edd_CON_4, kAID_Edd_RCON_1,
    kAID_Edd_RCON_2, kAID_Edd_RCON_3, kAID_Edd_RCON_4, kAID_Psy_CON_1, kAID_Psy_CON_2, kAID_Psy_CON_3, kAID_Psy_CON_4,
    kAID_Psy_RCON_1, kAID_Psy_RCON_2, kAID_Psy_RCON_3, kAID_Psy_RCON_4, kAID_Mob_CON_1, kAID_Mob_CON_2, kAID_Mob_CON_3,
    kAID_Mob_CON_4, kAID_Mob_RCON_1, kAID_Mob_RCON_2, kAID_Mob_RCON_3, kAID_Mob_RCON_4, kAID_Mar_CON_1, kAID_Mar_CON_2,
    kAID_Mar_CON_3, kAID_Mar_CON_4, kAID_Mar_RCON_1, kAID_Mar_RCON_2, kAID_Mar_RCON_3, kAID_Mar_RCON_4, kAID_Eli_CON_1,
    kAID_Eli_CON_2, kAID_Eli_CON_3, kAID_Eli_CON_4, kAID_Eli_RCON_1, kAID_Eli_RCON_2, kAID_Eli_RCON_3, kAID_Eli_RCON_4,
    kAID_Kao_CON_1, kAID_Kao_CON_2, kAID_Kao_CON_3, kAID_Kao_CON_4, kAID_Kao_RCON_1, kAID_Kao_RCON_2, kAID_Kao_RCON_3,
    kAID_Kao_RCON_4, kAID_JP_CON_1, kAID_JP_CON_2, kAID_JP_CON_3, kAID_JP_CON_4, kAID_JP_RCON_1, kAID_JP_RCON_2,
    kAID_JP_RCON_3, kAID_JP_RCON_4, kAID_See_CON_1, kAID_See_CON_2, kAID_See_CON_3, kAID_See_CON_4, kAID_See_RCON_1,
    kAID_See_RCON_2, kAID_See_RCON_3, kAID_See_RCON_4, kAID_Bro_CON_1, kAID_Bro_CON_2, kAID_Bro_CON_3, kAID_Bro_CON_4,
    kAID_Bro_RCON_1, kAID_Bro_RCON_2, kAID_Bro_RCON_3, kAID_Bro_RCON_4, kAID_Zoe_CON_1, kAID_Zoe_CON_2, kAID_Zoe_CON_3,
    kAID_Zoe_CON_4, kAID_Zoe_RCON_1, kAID_Zoe_RCON_2, kAID_Zoe_RCON_3, kAID_Zoe_RCON_4, kAID_Lut_CON_1, kAID_Lut_CON_2,
    kAID_Lut_CON_3, kAID_Lut_CON_4, kAID_Lut_RCON_1, kAID_Lut_RCON_2, kAID_Lut_RCON_3, kAID_Lut_RCON_4, kAID_G_GATESTART,
    kAID_G_GATE2BASE, kAID_SG_FREERIDEGU, kAID_RL_BASECYCLEFAST, kAID_R_SWITCH, kAID_R_UNSWITCH, kAID_R_FAKIECRUISE,
    kAID_R_SWITCH180HS, kAID_R_SWITCH180TS, kAID_R_PUSHTS, kAID_R_ELBOWHS, kAID_R_COMBATFWD, kAID_R_COMBATBWD,
    kAID_R_BOBBLESM, kAID_R_BOBBLEM, kAID_R_BOBBLEL, kAID_L_ARMS, kAID_L_TS, kAID_L_HS, kAID_R_HEADCHECKTS,
    kAID_R_HEADCHECKHS, kAID_RT_AITAUNT, kAID_RT_TAUNTTS, kAID_RT_TAUNTHS, kAID_RR_POS, kAID_RR_NEG, kAID_A_LANDBOBBLE,
    kAID_J_PWDFWD, kAID_J_TAKEOFF, kAID_J_TAKEOFFFLIPBWD, kAID_J_TAKEOFFFLIPFWD, kAID_J_TAKEOFFMISTYBS, kAID_J_TAKEOFFMISTYFS,
    kAID_J_TAKEOFFRODEOBS, kAID_J_TAKEOFFRODEOFS, kAID_J_TAKEOFFSPINBS, kAID_J_TAKEOFFSPINFS, kAID_J_2GO, kAID_AA_BWD,
    kAID_J_AIRT2S, kAID_A_FALLRECOVER, kAID_A_FAKIETOAIR, kAID_A_INTOFLIPBWD, kAID_A_INTOFLIPFWD, kAID_A_INTOMISTYBS,
    kAID_A_INTOMISTYFS, kAID_A_INTORODEOBS, kAID_A_INTORODEOFS, kAID_A_INTOSPINBS, kAID_A_INTOSPINFS, kAID_A_FLIPCYCLEBWD,
    kAID_A_FLIPCYCLEFWD, kAID_A_MISTYCYCLEBS, kAID_A_MISTYCYCLEFS, kAID_A_RODEOCYCLEBS, kAID_A_RODEOCYCLEFS,
    kAID_A_SPINCYCLEBS, kAID_A_SPINCYCLEFS, kAID_A_OUTOFFLIPBWD, kAID_A_OUTOFFLIPFWD, kAID_A_OUTOFMISTYBS,
    kAID_A_OUTOFMISTYFS, kAID_A_OUTOFRODEOBS, kAID_A_OUTOFRODEOFS, kAID_A_OUTOFSPINBS, kAID_A_OUTOFSPINFS, kAID_L_ATOMIC,
    kAID_L_ATOMICBWD, kAID_L_FAKIE, kAID_L_NORMAL, kAID_L_TAIL, kAID_L_TAILBWD, kAID_B_BWD, kAID_B_FWD, kAID_B_HS, kAID_B_TS,
    kAID_B_HS2, kAID_B_TS2, kAID_CT_ROLLBWD2BASE, kAID_GU_FROMBUTTFWD, kAID_GU_FROMBUTTRIGHT, kAID_GU_FROMFACEBWD,
    kAID_GU_FROMFACEFWD, kAID_GU_FROMFACERIGHT, kAID_CT_CRUNCH2BASE, kAID_CT_STRETCH2BASE, kAID_GU_FROMBUTTRIGHT2FAKIE,
    kAID_GU_FROMFACERIGHT2FAKIE, kAID_RS_CYCLEBASE, kAID_RS_FAKIE, kAID_RS_FSANTIC, kAID_RS_BSANTIC, kAID_RSR_REG2FS,
    kAID_RSR_FAKIE2FS, kAID_RSR_REG2BS, kAID_RSR_FAKIE2BS, kAID_RSR_FS2REG, kAID_RSR_FS2FAKIE, kAID_RSR_BS2REG,
    kAID_RSR_BS2FAKIE, kAID_RSJ_BSTAKEOFF, kAID_RSJ_FSTAKEOFF, kAID_RSJ_TOFSROT, kAID_RSJ_TOBSROT, kAID_RSJ_TOFLIPFWD,
    kAID_RSJ_TOFLIPBWD, kAID_RSJ_FS_TOFLIPFWD, kAID_RSJ_FS_TOFLIPBWD, kAID_RSJ_FS_TOFSROT, kAID_RSJ_FS_TOBSROT,
    kAID_RSJ_BS_TOFLIPFWD, kAID_RSJ_BS_TOFLIPBWD, kAID_RSJ_BS_TOFSROT, kAID_RSJ_BS_TOBSROT, kAID_RSA_INTOFSAIR,
    kAID_RSA_INTOBSAIR, kAID_RSA_FS_INTOFSROT, kAID_RSA_FS_INTOBSROT, kAID_RSA_FS_INTOFLIPFWD, kAID_RSA_FS_INTOFLIPBWD,
    kAID_RSA_BS_INTOFSROT, kAID_RSA_BS_INTOBSROT, kAID_RSA_BS_INTOFLIPFWD, kAID_RSA_BS_INTOFLIPBWD, kAID_T_CANADIAN,
    kAID_T_CHICKENSALAD, kAID_T_CRAIL, kAID_T_CROSS, kAID_T_FLYINGSQUIRREL, kAID_T_IGUANA, kAID_T_INDY, kAID_T_JAPAN,
    kAID_T_LEIN, kAID_T_MELANCHOLY, kAID_T_METHOD, kAID_T_MUTE, kAID_T_NOSEGRAB, kAID_T_NUCLEAR, kAID_T_ROASTBEEF,
    kAID_T_ROCKET, kAID_T_SEATBELTAIR, kAID_T_SKUNK, kAID_T_SLOBAIR, kAID_T_SPAGHETTI, kAID_T_STALEFISH, kAID_T_STALEMASKY,
    kAID_T_STIFFY, kAID_T_SWISSCHEESE, kAID_T_TAILGRAB, kAID_T_EXPERIMENT, kAID_TW_CANADIAN, kAID_TW_CHICKENSALAD,
    kAID_TW_CRAIL, kAID_TW_CROSS, kAID_TW_FLYINGSQUIRREL, kAID_TW_IGUANA, kAID_TW_INDY, kAID_TW_JAPAN, kAID_TW_LEIN,
    kAID_TW_MELANCHOLY, kAID_TW_METHOD, kAID_TW_MUTE, kAID_TW_NOSEGRAB, kAID_TW_NUCLEAR, kAID_TW_ROASTBEEF, kAID_TW_ROCKET,
    kAID_TW_SEATBELTAIR, kAID_TW_SKUNK, kAID_TW_SLOBAIR, kAID_TW_SPAGHETTI, kAID_TW_STALEFISH, kAID_TW_STALEMASKY,
    kAID_TW_STIFFY, kAID_TW_SWISSCHEESE, kAID_TW_TAILGRAB, kAID_TW_EXPERIMENT, kAID_frUT_MTINDY, kAID_frUT_MTMETHOD,
    kAID_frUT_MTMUTE, kAID_frUT_MTSTALEFISH, kAID_frUT_SKINDY, kAID_frUT_SKMETHOD, kAID_frUT_SKMUTE, kAID_frUT_SKSTALEFISH,
    kAID_frUT_OTINDY, kAID_frUT_OTMETHOD, kAID_frUT_OTMUTE, kAID_frUT_OTSTALEFISH, kAID_bxUT_MTINDY, kAID_bxUT_MTMETHOD,
    kAID_bxUT_MTMUTE, kAID_bxUT_MTSTALEFISH, kAID_bxUT_SKINDY, kAID_bxUT_SKMETHOD, kAID_bxUT_SKMUTE, kAID_bxUT_SKSTALEFISH,
    kAID_bxUT_OTINDY, kAID_bxUT_OTMETHOD, kAID_bxUT_OTMUTE, kAID_bxUT_OTSTALEFISH, kAID_exUT_MTINDY, kAID_exUT_MTMETHOD,
    kAID_exUT_MTMUTE, kAID_exUT_MTSTALEFISH, kAID_exUT_SKINDY, kAID_exUT_SKMETHOD, kAID_exUT_SKMUTE, kAID_exUT_SKSTALEFISH,
    kAID_exUT_OTINDY, kAID_exUT_OTMETHOD, kAID_exUT_OTMUTE, kAID_exUT_OTSTALEFISH, kAID_frUT_SIGEDD, kAID_frUT_SIGKAO,
    kAID_bxUT_SIGLUT, kAID_frUT_SIGMAC, kAID_bxUT_SIGMOB, kAID_bxUT_SIGZOE, kAID_frUT_SIGJP, kAID_bxUT_SIGELI,
    kAID_bxUT_SIGPSY, kAID_frUT_SIGSEE, kAID_exUT_SIGBRO, kAID_exUT_SIGMAR, kAID_CC_BUTTSLIDE, kAID_CC_FACESLIDE,
    kAID_F_FALLINGCYCLE, kAID_CC_CRUNCHCYCLE, kAID_CT_CRUNCH2STRETCH, kAID_CI_BUTT, kAID_CI_FACE, kAID_CI_FEET, kAID_CI_HEAD,
    kAID_CI_LEFT, kAID_CI_RIGHT, kAID_B_CRUISE2CRASH, kAID_I_BUTT, kAID_I_FACE, kAID_I_FEET, kAID_I_HEAD, kAID_I_LEFT,
    kAID_I_RIGHT, kAID_R_CRUISE2FINISH, kAID_FL_FINISHCYCLE, kAID_CYCLESTILL, kAID_CYCLEBWD, kAID_CYCLEBWDFAST,
    kAID_CYCLEDOWN, kAID_CYCLEFWD, kAID_CYCLEFWDFAST, kAID_CYCLELEFT, kAID_CYCLERIGHT, kAID_CYCLEUP, kAID_FEINIT,
    kAID_FE_TRANS1, kAID_FE_TRANS2, kAID_FE_TRANS3, kAID_FE_TRANS4, kAID_FE_CYCLE,
    kAID_Num, // 767
    kAID_Invalid, // no sequence
};

// What a sequence shows, by the animations each group holds. The type's name, the prefix and the names AirCycle, Bump, Cruise,
// Land, None, Railslide, RailSpin, Grab, Tweak, Uber, Bobble, Punch, Taunt, Num and All are SSX 3's; the others are descriptive.
enum tAIAnimCategoryID {
    kANCAT_AirCycle = 0, // in the air without a trick
    kANCAT_Bump = 1, // hit by something from one side
    kANCAT_Cruise = 2,
    kANCAT_Finish = 3,
    kANCAT_FrontEnd = 4, // the menus
    kANCAT_GetUp = 5,
    kANCAT_Jump = 6, // winding up and taking off
    kANCAT_Land = 7,
    kANCAT_None = 8,
    kANCAT_Railslide = 9,
    kANCAT_RailSpin = 10, // turning on a rail
    kANCAT_SpinChange = 11, // into and out of a spin or flip
    kANCAT_SpinCycle = 12,
    kANCAT_Scene = 13, // a scene before or after the race
    kANCAT_Grab = 14,
    kANCAT_Tweak = 15,
    kANCAT_Uber = 16,
    kANCAT_WCrunched = 17, // a wipeout, rolled up
    kANCAT_WStretched = 18, // a wipeout, stretched out
    kANCAT_Hair = 19,
    kANCAT_Bobble = 20,
    kANCAT_Punch = 21,
    kANCAT_GoodReaction = 22,
    kANCAT_BadReaction = 23,
    kANCAT_HeadCheck = 24,
    kANCAT_Taunt = 25,
    kANCAT_LandBobble = 26,
    kANCAT_Num = 27,
    kANCAT_All = 28, // only for stopKind
};

// The layers of animation a rider has; each plays its own sequences. The type's name and the first two are SSX 3's.
enum tAIAnimSequencerID {
    kSEQR_Body,
    kSEQR_Graft, // plays over the body, on the bones of the grafting mask only
    kSEQR_Hair,  // descriptive name: the hair of the riders who have long hair
    kSEQR_Num,
};

// Descriptive names: where in an animation play starts it. Marks are the frames an animation has marked.
enum tAnimStart {
    PLAY_FROM_MARK_1 = 1,
    PLAY_FROM_MARK_2 = 2,
    PLAY_FROM_MARK_3 = 3,
    PLAY_FROM_MARK_4 = 4,
    PLAY_FROM_START = 5,
    PLAY_FROM_END = 6,
};

// Descriptive names: how a sequence moves on (cBoarderAnim::updateRule).
enum tAnimUpdateRule {
    UPDATE_FWD,       // plays once
    UPDATE_HOLD_MARK, // plays up to its second mark and stays there
    UPDATE_HOLD_LAST, // plays to its last frame and stays there
    UPDATE_CYCLE,     // starts again when it has ended
    UPDATE_TURN,      // the rest mix animations by what the rider does
    UPDATE_SWITCH,
    UPDATE_TAKEOFF,
    UPDATE_RAIL,
    UPDATE_AIR_CYCLE,
    UPDATE_AIR_ADJ,
    UPDATE_PREWIND,
    UPDATE_GATEROCK,
};

// Descriptive names: what follows when a sequence has ended (cBoarderAnim::expireRule).
enum tAnimExpireRule {
    EXPIRE_NOP,
    EXPIRE_INTO_CRUISE,
    EXPIRE_INTO_AIR,
    EXPIRE_INTO_FAKIE_CRUISE,
    EXPIRE_INTO_SPIN_CYCLE,
    EXPIRE_INTO_CRUNCH_CYCLE,
    EXPIRE_INTO_FALLING_CYCLE,
    EXPIRE_SWITCH,
};

// Plays a rider's animations. Descriptive name, after cBoarder and SSX 3's cRiderAnim, which has the same functions; where
// nothing else is said, a function's name is SSX 3's.
class cBoarderAnim {
public:
    cBoarderAnim();
    void setGraftingMask(unsigned int mask) { GraftingMask = mask; }
    void setFrameRateFactor(float factor) { FrameRateFactor = factor; }
    void setHeadingOffset(float angle) { HeadingOffset = minradian(angle); }
    void setIsFlipped(bool flipped) { IsFlipped = flipped; }
    void clearGraftingMask() { GraftingMask = 0xFFFFFFFF; }
    // Poses the rider's skeletons by the sequences that play.
    void setupAnimation();
    void reset();
    void expireAnimation();
    void checkForSoundEvents(cBoarderSequence* sequence);
    void updateAnimation(float timeWarp);
    void updateRule(cBoarderSequence* sequence, float timeWarp);
    // How much of the layer's current animation has played, from 0 to 1.
    float getCurrentAnimFramePercent(int layer);

    // Stops the grafted animation at once.
    void removeAll();
    // The current animation's tAIAnimCategoryID.
    int getCurrentAnimCategory(int layer);
    void changeHeadingOffset(float delta);
    void changeIsFlipped(bool flipped);
    // Descriptive name: lets every sequence of a category that waits at a mark play on.
    void stopKind(int category);
    // Fades the grafted animation out.
    void blendOutAll();
    // Descriptive name: sets a sequence up for an animation id and adds it to its layer.
    int startSequence(cBoarderSequence* sequence, tSkelSequenceList* list, int id, int offset, int start);
    void expireRule(cBoarderSequence* sequence);
    // Descriptive name: where the current animation of a layer starts, scaled to the rider.
    t4Vector getCurrentAnimPosition(int layer);
    // Descriptive name: the frame at which an animation's first sound starts, -1 if it has none.
    int getAnimSoundFrame(int id);
    // Descriptive name: changes an animation's first sound; -1 takes all its sounds out.
    void setAnimSound(int id, int sound);
    // Starts an animation; start is a tAnimStart, to which offset adds frames. Returns the id that now plays.
    int play(int id, int offset, int start);
    int getCurrentAnimID(int layer);
    // Descriptive name: when a mark of the layer's current animation comes, as a share of its length.
    float getCurrentAnimMarkTime(int mark, int layer);
    // Descriptive name: how many seconds the layer's current animation lasts.
    float getCurrentAnimDuration(int layer);
    int isCurrentAnimEndFlag(int layer);
    // Descriptive name: whether the layer's current animation has passed a mark, 1 to 4.
    int isCurrentAnimEventSet(int mark, int layer);
    // Descriptive name: whether the layer's current animation passed a mark in this frame.
    int isCurrentAnimEventJustSet(int mark, int layer);

    void onUpdateFWD(cBoarderSequence* sequence, float timeWarp);
    // Descriptive name.
    void updateHoldMark(cBoarderSequence* sequence, float timeWarp);
    void onUpdateHOLD_LAST(cBoarderSequence* sequence, float timeWarp);
    void onUpdateCYCLE(cBoarderSequence* sequence, float timeWarp);
    // Descriptive name: mixes the animations for turning, crouching and braking.
    void updateTurn(cBoarderSequence* sequence, float timeWarp);
    // Descriptive name: mixes the upright and the crouched animation of changing to switch.
    void updateSwitch(cBoarderSequence* sequence, float timeWarp);
    // Descriptive name: the takeoff follows how far the rider has stood up.
    void updateTakeoff(cBoarderSequence* sequence);
    // Mixes the animations for leaning and crouching on a rail.
    void onUpdateASYNC_RAIL(cBoarderSequence* sequence, float timeWarp);
    // Descriptive name.
    void updateAirCycle(cBoarderSequence* sequence);
    // Mixes the four air animations by the direction the rider pushes in.
    void onUpdateASYNC_AIR_ADJ(cBoarderSequence* sequence);
    // Mixes the eight animations of winding up for a trick by the direction the rider pushes in.
    void onUpdateASYNC_PREWIND(cBoarderSequence* sequence);
    // Rocks the rider back and forth in the start gate.
    void onUpdateASYNC_GATEROCK(cBoarderSequence* sequence);

    // Each of these ends a sequence, starts the one its name says and returns its id.
    int expireIntoFakieCruise(cBoarderSequence* sequence); // descriptive name
    int onExpireINTO_CRUISE(cBoarderSequence* sequence);
    int onExpireINTO_SPIN_CYC(cBoarderSequence* sequence);
    int onExpireINTO_AIR(cBoarderSequence* sequence);
    int expireIntoCrunchCycle(cBoarderSequence* sequence); // descriptive name
    int expireIntoFallingCycle(cBoarderSequence* sequence); // descriptive name
    int expireSwitch(cBoarderSequence* sequence); // descriptive name
    int onExpireNOP(cBoarderSequence* sequence, int id);

    // Descriptive name: how much of the object the replay keeps, everything before Rider.
    enum { kStateSize = 0x24 };

    /* 0x000 */ int StateSize;
    /* 0x004 */ int StateMarker;
    /* 0x008 */ int CurrentAnimID[kSEQR_Num]; // a tAIAnimID for each layer
    /* 0x014 */ bool IsFlipped;
    /* 0x018 */ float FrameRateFactor;
    /* 0x01C */ unsigned int GraftingMask;
    /* 0x020 */ float HeadingOffset;
    /* 0x024 */ cBoarder* Rider;
    /* 0x028 */ tSkelSequenceList Layers[kSEQR_Num];
};

// Which table of boarderanim.cpp has a sequence's animation. Descriptive names.
enum tRiderSequenceKind {
    KIND_BOARD = 0,  // gBoardSequenceAnims
    KIND_RIDER = 1,  // gRiderSequenceAnims
    KIND_SINGLE = 2, // gSequenceAnims
    KIND_RANDOM = 3, // gSequenceVariants
    KIND_NONE = 4,   // not filled in yet
};

// How a sequence is played, by its tAIAnimID. The type's name is descriptive, Kind and the last two members' names too; the
// others are SSX 3's (tAIAnimPlayAttr).
struct tRiderSequenceInfo {
    /* 0x00 */ int AnimCategory; // a tAIAnimCategoryID
    /* 0x04 */ tRiderSequenceKind Kind;
    /* 0x08 */ int UpdateRule; // a tAnimUpdateRule
    /* 0x0C */ int ExpireRule; // a tAnimExpireRule
    /* 0x10 */ int SequencerID; // the layer it plays on
    /* 0x14 */ int FadeInFrames;
    /* 0x18 */ int FadeOutFrames;
};
// Descriptive name.
extern tRiderSequenceInfo gRiderSequenceInfo[];

// The variants of a sequence of KIND_RANDOM, one of which is picked at random. Descriptive name. mapAIDToGAD loads both halves
// with one lw, which takes an int's alignment; initAnimMap counts as with a short.
struct tRiderSequenceVariants {
    /* 0x0 */ int First : 16;
    /* 0x2 */ short Count;
};

int mapAIDToGAD(int id, cBoarder* rider); // the animation of a sequence for a rider
// Descriptive name: fills the tables that say which animation plays for each animation id.
void initAnimMap();

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDERANIM_H */
