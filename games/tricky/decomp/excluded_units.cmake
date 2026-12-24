# Game units the Tricky port does not compile. Each drives PS2 hardware or PS2-only system software; the port
# replaces what it does with native code (as SSX 3's port does: games/ssx3/decomp/excluded_units.cmake). Until a
# replacement exists, what the game calls in them links to a stub that says so (games/tricky/port).
set(TRICKY_EXCLUDED_UNITS
    # Boot: EE start-up, IOP reset and module loading. To be replaced by the port's own start-up.
    ${TRICKY_GAME_DIR}/src/bx/ps2main.cpp
    # EE hardware timers.
    ${TRICKY_GAME_DIR}/src/realcore/system/ps2/inittmr.cpp
    # IOP sound driver interface (SIF RPC to the sound processor).
    ${TRICKY_GAME_DIR}/src/snd/ps2/snddrv.cpp
    # Real-time DTS encoder for the PS2's optical output: dropped, the port outputs PCM.
    ${TRICKY_GAME_DIR}/src/snd/ps2/dtsencoder.cpp
    # EE interrupt controller handlers and register saves (cPS2IntC): the port's frame loop drives the game instead.
    ${TRICKY_GAME_DIR}/src/_Unknown/tu_001C08A8.cpp
)
