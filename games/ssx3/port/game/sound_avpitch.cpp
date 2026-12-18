// av/ps2/ps2avplayer.cpp calls "void SetAudioPitch(void*, unsigned int)"; av/ps2/ps2audioplayer.cpp defines it
// returning int. The Itanium ABI (the Quest) mangles both the same, so they link as they are; the MSVC ABI (Windows)
// puts the return type in the name, so the void one is defined here, calling the int one (sound_glue.cpp: one
// translation unit can't declare both).
#if defined(_MSC_VER) || (defined(_WIN32) && !defined(__MINGW32__))

extern "C" int port_sound_SetAudioPitch(void* audio, unsigned int pitch);

void SetAudioPitch(void* audio, unsigned int pitch)
{
    port_sound_SetAudioPitch(audio, pitch);
}

#endif
