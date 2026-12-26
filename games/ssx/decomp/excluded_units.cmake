# Game units the SSX (2000) port does not compile, as in SSX Tricky's port (games/tricky/decomp/excluded_units.cmake):
# each drives PS2 hardware or PS2-only system software, and the port replaces what it does with native code. Until a
# replacement exists, what the game calls in them links to a stub that says so (games/ssx/port).
set(SSX1_EXCLUDED_UNITS
    # Boot: EE start-up, IOP reset and module loading. Replaced by port/game/boot_native.cpp.
    ${SSX1_GAME_DIR}/src/bx/ps2main.cpp
    # EE hardware timers. Replaced by a tick thread (port/game/timer_native.cpp).
    ${SSX1_GAME_DIR}/src/realcore/system/ps2/inittmr.cpp
    # The sound library's PS2 driver (SIF RPC to the IOP's sound driver and the SPU2). Replaced by SSX 3's native back
    # end (port/game/sound_*.cpp): its voices are mixed natively and played through the host.
    ${SSX1_GAME_DIR}/src/snd/ps2/snddrv.cpp
    ${SSX1_GAME_DIR}/src/_Unknown/tu_0022B020.cpp
    # The disc's directories and reads by sector. Replaced by port/game/disc_native.cpp, on the installed files.
    ${SSX1_GAME_DIR}/src/util/discfilesys.cpp
    # The PS2's memory: a heap of one fixed size, pools of fixed-size blocks, and copy and fill routines written for its
    # registers. Replaced by one modern allocator and the C library (port/game/memory_native.cpp).
    ${SSX1_GAME_DIR}/src/mem/galloc.cpp
    ${SSX1_GAME_DIR}/src/mem/memalloc.cpp
    ${SSX1_GAME_DIR}/src/mem/memclass.cpp
    ${SSX1_GAME_DIR}/src/mem/meminit.cpp
    ${SSX1_GAME_DIR}/src/mem/memstd.cpp
    ${SSX1_GAME_DIR}/src/mem/memvalid.cpp
    ${SSX1_GAME_DIR}/src/bx/blockman.cpp
    ${SSX1_GAME_DIR}/src/realcore/system/cmn/blkfill.cpp
    ${SSX1_GAME_DIR}/src/realcore/system/cmn/memcopy.cpp
    ${SSX1_GAME_DIR}/src/realcore/system/cmn/memfill.cpp
    ${SSX1_GAME_DIR}/src/realcore/system/cmn/memmove.cpp
)
