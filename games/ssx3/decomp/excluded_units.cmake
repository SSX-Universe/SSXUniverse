# Game units the port does not compile. Each one drives PS2 hardware or PS2-only system software (the
# EE kernel's boot path, the IOP, the GS, the CD/DVD drive). The port replaces what they do with native code
# instead of emulating the hardware; each entry names the replacement. The game code that calls into them
# is kept and links against the replacement.
set(SSX3_EXCLUDED_UNITS
    # Boot: EE start-up, heap probe, IOP reset and module loading. Replaced by the port's boot sequence
    # (port/app on the Quest, port/desktop on Windows), which calls the game's own main loop.
    ${SSX3_GAME_DIR}/src/bx/ps2main.cpp

    # GS/VIF/DMA rendering back end. Replaced by the native GLES renderer, which implements the
    # same cPS2GraphicsMan interface the game calls (port/game/graphics_*.cpp).
    ${SSX3_GAME_DIR}/src/render/ps2graphicsman.cpp
    # Doug Lea malloc compiled for 32-bit pointers (4-byte chunk links, 16-byte minimum chunks, a 0x378-byte state).
    # Replaced by a native allocator behind the same cDynamicMemMan (port/game/dynamicmem_native.cpp).
    ${SSX3_GAME_DIR}/src/bx/dynamicmem.cpp
    # The scratchpad (16 KB of fast RAM at 0x70000000) and the DMA channels that fill and empty it and feed the GS.
    # Replaced by an ordinary 16 KB buffer and plain copies (port/game/scratchpad_native.cpp).
    ${SSX3_GAME_DIR}/src/render/ps2scratchpad.cpp
    ${SSX3_GAME_DIR}/src/render/dmautil.cpp
    # EE interrupt controller handlers (vblank, GS signals): the port's frame loop drives the game instead.
    ${SSX3_GAME_DIR}/src/render/bxps2intc.cpp

    # IOP sound driver interface (SIF RPC to the sound processor). Replaced by the miniaudio back end
    # (port/audio) under EA's software mixer, which stays.
    ${SSX3_GAME_DIR}/src/snd/ps2/snddrv.cpp
    # Real-time DTS encoder for the PS2's optical output. Dropped: the port outputs PCM.
    ${SSX3_GAME_DIR}/src/snd/ps2/dtsencoder.c
    # IOP RPC transport used by DirtySock (online play, whose servers are long gone). Dropped.
    ${SSX3_GAME_DIR}/src/dirtysock/rpc-e.c

    # CD/DVD drive and IOP file system. Replaced by reads from the disc image (port/vfs) behind the same
    # realcore file API.
    ${SSX3_GAME_DIR}/src/realcore/file/ps2/cdvd.c
    ${SSX3_GAME_DIR}/src/realcore/file/ps2/filesys.cpp
    # EE hardware timers. Replaced by a tick thread (port/game/system_native.cpp).
    ${SSX3_GAME_DIR}/src/realcore/system/ps2/inittmr.cpp
    # realcore's threads on the EE kernel's threads and alarms. Replaced by the same THREAD_* API on std::thread
    # (port/game/system_native.cpp).
    ${SSX3_GAME_DIR}/src/realcore/system/ps2/threads.cpp
    # The IOP module loader (IRX files from the disc). There is no IOP: every module's job is native code, so the
    # loader is a set of no-ops (port/game/system_native.cpp).
    ${SSX3_GAME_DIR}/src/bx/ioploader.cpp

    # --- Matching artifacts -------------------------------------------------------------------------
    # Units that exist only so a matching build puts retail's code at retail's addresses. They repeat code
    # that another unit already defines, so a native build would have every symbol twice.
    #
    # The static initialisers' $I/$D stubs: each #includes its unity unit's whole source again.
    ${SSX3_GAME_DIR}/src/ai/all_in_one_ai_stubs.cpp
    ${SSX3_GAME_DIR}/src/be/all_in_one_be_stubs.cpp
    ${SSX3_GAME_DIR}/src/fe/all_in_one_fe_stubs.cpp
    ${SSX3_GAME_DIR}/src/main/all_in_one_main_stubs.cpp
    ${SSX3_GAME_DIR}/src/network/all_in_one_network_stubs.cpp
    ${SSX3_GAME_DIR}/src/scripter/all_in_one_scripter_stubs.cpp
    ${SSX3_GAME_DIR}/src/sound/all_in_one_sound_stubs.cpp
    # Retail's second copy of cUIIcon::tAttrIcon's constructor (the first is in inline/ovstatehud_21CBA0).
    ${SSX3_GAME_DIR}/src/inline/uiicon_3A4DF0.cpp
)
