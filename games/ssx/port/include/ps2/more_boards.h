// The boards that a rider can have beside their own, for the game's code (ps2/mod_outfits.h): every rider's, whether they have
// been won or not, and the mods'.
#ifndef PS2_MORE_BOARDS_H
#define PS2_MORE_BOARDS_H

#include "main/gametable.h"
#include "ps2/mod_outfits.h"

enum { kOwnRiders = 8, kBoardsEach = 11 }; // those with boards of their own
enum { kGameBoards = kOwnRiders * kBoardsEach };

// The game's record of one, 0 if it is a mod's.
inline const tBoardInfo* port_game_board(int board)
{
    return board > 0 && board <= kGameBoards ? &gBoardInfo[(board - 1) / kBoardsEach].Boards[(board - 1) % kBoardsEach] : 0;
}

// Whose there are: the riders in the game's order, and then the mods.
inline int port_board_owners() { return kOwnRiders + 1; }
inline const char* port_board_owner(int owner) { return owner < kOwnRiders ? gRiderRecords[owner].Name : "Mods"; }
inline int port_boards_of(int owner) { return owner < kOwnRiders ? kBoardsEach : port_mod_board_count(); }
inline int port_board_of(int owner, int index) { return owner * kBoardsEach + index + 1; }
inline int port_owner_of(int board) { return board > kGameBoards ? kOwnRiders : (board - 1) / kBoardsEach; }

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
    return port_game_board(board) ? gGameData.getBoardTextureId((board - 1) / kBoardsEach, kSpecialBoardNone, (board - 1) % kBoardsEach) : port_board_texture(board);
}

// Which of the rider's own boards one is as good as: the best of its type that they have, or their best of all if they have none.
inline int port_board_like(int player, int rider, int board)
{
    int best = 0, most = -1;
    for (int i = 0; i < kBoardsEach; i++) {
        const tBoardInfo& own = gBoardInfo[rider].Boards[i];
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
