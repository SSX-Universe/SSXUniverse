# Game units the Tricky port does not compile. Each drives PS2 hardware or PS2-only system software; the port
# replaces what it does with native code (as SSX 3's port does: games/ssx3/decomp/excluded_units.cmake). Until a
# replacement exists, what the game calls in them links to a stub that says so (games/tricky/port).
set(TRICKY_EXCLUDED_UNITS
    # Boot: EE start-up, IOP reset and module loading. Replaced by port/game/boot_native.cpp.
    ${TRICKY_GAME_DIR}/src/bx/ps2main.cpp
    # EE hardware timers. Replaced by a tick thread (port/game/timer_native.cpp).
    ${TRICKY_GAME_DIR}/src/realcore/system/ps2/inittmr.cpp
    # The disc file layer (ISO 9660 by sector): replaced by reads from the install's files (port/game/cdvd_native.cpp).
    ${TRICKY_GAME_DIR}/src/realcore/file/ps2/cdvd.cpp
    # IOP sound driver interface (SIF RPC to the sound processor).
    ${TRICKY_GAME_DIR}/src/snd/ps2/snddrv.cpp
    # Real-time DTS encoder for the PS2's optical output: dropped, the port outputs PCM.
    ${TRICKY_GAME_DIR}/src/snd/ps2/dtsencoder.cpp
    # EE interrupt controller handlers and register saves (cPS2IntC): the port's frame loop drives the game instead.
    ${TRICKY_GAME_DIR}/src/_Unknown/tu_001C08A8.cpp
)
