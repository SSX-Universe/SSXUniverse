// Copied from SSX Tricky's decomp (visualfx/fxloader.cpp): changed only to run in SSX Online (// ONLINE:); only which pictures there are.
#ifndef VISUALFX_FXLOADER_H
#define VISUALFX_FXLOADER_H

namespace ssx::online::tricky::game {
// Descriptive name: the names of the pictures in data/textures/particle.ssh, by the numbers scripts use (tParticleData::TextureId).
inline constexpr const char* kParticleTextures[] = {
    "part", "snfl", "clod", "spry", "halo", "brk1", "brk2", "brk3", "ndl1", "ndl2", "swd1", "swd2", "swp1",
    "swp2", "cnf1", "cnf2", "blb1", "blb2", "str1", "str2", "str3", "nois", "strk", "tral", "ex06", "ex07",
    "ex08", "ex09", "lens", "blnk", "mip1", "mip1", "mip2", "beam", "fog0", "spec", "envr", "exlm",
};

} // namespace ssx::online::tricky::game

#endif /* VISUALFX_FXLOADER_H */
