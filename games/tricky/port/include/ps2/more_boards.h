// The boards that a rider can have beside their own, for the game's code (ps2/mod_outfits.h): every rider's, whether they have
// been won or not, and the mods'.
#ifndef PS2_MORE_BOARDS_H
#define PS2_MORE_BOARDS_H

#include "main/gamedata.h"
#include "main/raceopening.h"
#include "ps2/mod_outfits.h"

enum { kGameBoards = RIDER_COUNT * kNumBoards };

// The game's record of one, 0 if it is a mod's.
inline const tBoardInfo* port_game_board(int board)
{
    return board > 0 && board <= kGameBoards ? &gBoardInfo[(board - 1) / kNumBoards][(board - 1) % kNumBoards] : 0;
}

// Whose there are: the riders in the game's order, and then the mods.
inline int port_board_owners() { return RIDER_COUNT + 1; }
inline const char* port_board_owner(int owner) { return owner < RIDER_COUNT ? gRiderRecords[owner].Name : "Mods"; }
inline int port_boards_of(int owner) { return owner < RIDER_COUNT ? kNumBoards : port_mod_board_count(); }
inline int port_board_of(int owner, int index) { return owner * kNumBoards + index + 1; }
inline int port_owner_of(int board) { return board > kGameBoards ? RIDER_COUNT : (board - 1) / kNumBoards; }

inline const char* port_board_name(int board)
{
    const tBoardInfo* own = port_game_board(board);
    return own ? own->Name : port_mod_board_name(board);
}
inline tBoardKind port_board_kind(int board)
{
    const tBoardInfo* own = port_game_board(board);
    return static_cast<tBoardKind>(own ? own->Kind : port_mod_board_kind(board));
}
inline int port_any_board_texture(int board)
{
    return port_game_board(board) ? static_cast<int>(gGameData.getBoardTextureId((board - 1) / kNumBoards, (board - 1) % kNumBoards)) : port_board_texture(board);
}

// Which of the rider's own boards one is as good as: the best of its type that they have, or their best of all if they have none.
inline int port_board_like(int player, int rider, int board)
{
    int best = 0, most = -1;
    for (int i = 0; i < kNumBoards; i++) {
        const tBoardInfo& own = gBoardInfo[rider][i];
        if (!gGameData.hasBoard(player, i)) {
            continue;
        }
        int worth = own.Kind == port_board_kind(board) ? 1000 : 0;
        for (int j = 0; j < 4; j++) {
            worth += own.Bonuses[j];
        }
        if (worth >= most) {
            most = worth;
            best = i;
        }
    }
    return best;
}

#endif
