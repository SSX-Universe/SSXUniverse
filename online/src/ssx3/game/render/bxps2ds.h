// Copied from SSX 3 (the decomp's src/render/bxps2ds.h).
#ifndef RENDER_BXPS2DS_H
#define RENDER_BXPS2DS_H

namespace ssx::online::ssx3::game {

// A list of GS register writes being built (render/bxps2ds.cpp): each entry is a 64-bit value followed by its
// register number. The class and member names aren't known.
struct cGSPacket {
    void setScissor(int x, int w, int y, int h); // unnamed; SCISSOR_1 and SCISSOR_2
    void texFlush();                           // unnamed; TEXFLUSH
    // Unnamed: ALPHA_1/2 from a blend mode; fix is the FIX value of the modes that use it.
    void setAlpha(int mode, int fix, int context);
    void setClamp(int mode, int context);
    // Unnamed: closes the list with its DMA, VIF and GIF tags and adds it to a chain: 0 calls it as a DMA
    // subroutine, 1 sends it direct and 2 unpacks it into VU memory.
    void closeList(uint64_t*& chain, int type);      // unnamed; CLAMP_1/2 from a wrap mode
    // Unnamed: ZBUF_1/2 (the buffer page, its pixel format, and 1 to mask depth writes).
    void setZBuffer(int zbp, int psm, int zmsk, int context); // descriptive name
    // Unnamed: TEST_1/2 with alpha testing on (the alpha test from alphaTest, the reference value) and depth
    // testing on (the depth test from depthTest).
    void setTest(int depthTest, int alphaTest, int aref, int context); // descriptive name

    /* 0x0 */ int Unknown0;            // the number of entries
    /* 0x4 */ uint64_t* Unknown4; // where the next entry goes
    /* 0x8 */ uint64_t* Unknown8; // the room for the tags, before the entries
};

// Links blocks of DMA data into a chain (class and member names not known).
struct tDMAChainer {
    // Unnamed: adds a block (its address and the address of its closing tag). The previous block's closing
    // tag, written through the uncached mirror, becomes a "next" tag pointing at this block.
    void append(unsigned int address, unsigned int tail); // descriptive name

    /* 0x00 */ char Unknown00[0xC];
    /* 0x0C */ unsigned int Unknown0C; // the first block
    /* 0x10 */ unsigned int Unknown10; // the last block's closing tag
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_BXPS2DS_H */
