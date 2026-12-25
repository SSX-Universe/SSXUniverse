# Game units the Tricky port does not compile. Each drives PS2 hardware or PS2-only system software; the port
# replaces what it does with native code (as SSX 3's port does: games/ssx3/decomp/excluded_units.cmake). Until a
# replacement exists, what the game calls in them links to a stub that says so (games/tricky/port).
set(TRICKY_EXCLUDED_UNITS
    # Boot: EE start-up, IOP reset and module loading. Replaced by port/game/boot_native.cpp.
    ${TRICKY_GAME_DIR}/src/bx/ps2main.cpp
    # EE hardware timers. Replaced by a tick thread (port/game/timer_native.cpp).
    ${TRICKY_GAME_DIR}/src/realcore/system/ps2/inittmr.cpp
    # The graphics manager: GS, DMA, VU1 and the render thread. Replaced by port/game/graphics_man.cpp, the same code
    # without the hardware.
    ${TRICKY_GAME_DIR}/src/render/ps2graphicsman.cpp
    # What draws the light halos and the sun, after reading the PS2's z buffer back. Replaced by port/game/graphics_lens.cpp.
    ${TRICKY_GAME_DIR}/src/visualfx/ps2lensfx.cpp
    # The disc file layer (ISO 9660 by sector): replaced by reads from the install's files (port/game/cdvd_native.cpp).
    ${TRICKY_GAME_DIR}/src/realcore/file/ps2/cdvd.cpp
    # The sound library's PS2 driver (SIF RPC to the IOP's sound driver and the SPU2). Replaced by SSX 3's native back
    # end (port/game/sound_*.cpp): its voices are mixed natively and played through the host.
    ${TRICKY_GAME_DIR}/src/snd/ps2/snddrv.cpp
    # Real-time DTS encoder for the PS2's optical output: dropped, the port outputs PCM.
    ${TRICKY_GAME_DIR}/src/snd/ps2/dtsencoder.cpp
)
