// Copied from SSX 3 (the decomp's src/../include/shape.h).
#ifndef SHAPE_H
#define SHAPE_H

namespace ssx::online::ssx3::game {

// Stand-in for EA's shape (texture) library, until its real header is reconstructed.

// One image's header (EA's SHAPE). Only the members used by decompiled code are declared.
struct SHAPE {
    /* 0x00 */ int Unknown00; // its low byte is the pixel type (SHAPE_depth reads it)
    /* 0x04 */ short width;
    /* 0x06 */ short height;
    /* 0x08 */ char Unknown08[0x4];
    /* 0x0C */ unsigned int Unknown0C; // bit 12: the pixels are at the offset stored at 0x10
};

// The image's pixels (inline in the PSP build).
inline const void* INLINESHAPE_data(const SHAPE* shape)
{
    // if/else, not a default overwritten by an if: the default's add then stays out of the code before the
    // branch (cFont::downloadTexture's argument order depends on it).
    const char* data;
    if (shape->Unknown0C & 0x1000) {
        data = reinterpret_cast<const char*>(shape) + *reinterpret_cast<const int*>(shape + 1);
    } else {
        data = reinterpret_cast<const char*>(shape + 1);
    }
    return data;
}

// An EA shape (texture) file: its header, then a directory of the images in it. Names from SSX-Library's
// OldShapeHandler (MagicWord, FileSize, ImageCount, Format; ShapeImage's Shortname and Offset).
struct tShapeImage {
    /* 0x0 */ char Shortname[4];
    /* 0x4 */ int Offset; // from the start of the file
};

struct tShapeFile {
    /* 0x00 */ char MagicWord[4]; // "SHPS" on the PS2
    /* 0x04 */ int FileSize;
    /* 0x08 */ int ImageCount;
    /* 0x0C */ char Format[4];
    /* 0x10 */ tShapeImage ShapeImages[1]; // ImageCount of them
};

// Inline in the PSP build.
inline int INLINESHAPE_count(const void* file)
{
    return static_cast<const tShapeFile*>(file)->ImageCount;
}

inline void* INLINESHAPE_pointer(void* file, int index)
{
    return static_cast<char*>(file) + static_cast<tShapeFile*>(file)->ShapeImages[index].Offset;
}

#ifdef __cplusplus
extern "C" {
#endif

// Returns the shape unpacked: a new buffer if it was packed, otherwise the shape itself.
void* SHAPE_unpack(void* shape);
// Shape allocator hook (PSP global SHAPE_memalloc): name, size, flags. Set by SHAPE_setmemcallbacks.
extern void* (*SHAPE_memalloc)(const char* name, int size, int flags);
// The other two allocator hooks, set with it (unnamed; see docs/unnamed_symbols.md): an aligned allocator
// (MEM_allocalign by default: name, size, align, offset, flags) and the free function. The shape library is
// built with -G0, so they aren't gp-relative small data.
extern void* (*SHAPE_memallocalign)(const char* name, int size, int align, int offset, int flags);
extern void (*SHAPE_memfree)(void* block);
// Sets the three allocator hooks (shape/cmn/shpmemalloc, unnamed).
void SHAPE_setmemcallbacks(void* (*alloc)(const char* name, int size, int flags),
                   void* (*allocAlign)(const char* name, int size, int align, int offset, int flags),
                   void (*free)(void* block));
// Frees a shape made by the shape library (clears its type byte first).
void SHAPE_destroy(SHAPE* shape);
// The palette shape type for a palette pixel format (15 or 16 bits: 0x20, 32 bits: 0x21), 0 for others.
int SHAPE_cluttype(int bpc);
// Size of a shape block in bytes (shape/cmn/shpsize), and of a copy of a shape with its attached blocks (shpclone).
int SHAPE_size(const SHAPE* shape);
// Never called: an out-of-line copy of INLINESHAPE_count (shape/cmn/shpsize, unnamed).
int func_003B3CCC(const void* file);
int SHAPE_clonesize(const SHAPE* shape);
void SHAPE_cloneat(void* dest, const SHAPE* shape);
SHAPE* SHAPE_clone(const SHAPE* shape);
// The shape's long name: the text of its first name block (type 0x70), or 0 when it has none (shape/cmn/shplongname).
char* SHAPE_longname(const SHAPE* shape);
// Pointer to pixel (x, y) of a mip level (shpgetoffset.cpp, also declared by another pending change).
void* SHAPE_getpixeladr(const SHAPE* shape, int x, int y, int level);
// Finds a shape in a loaded shape file by its name; 0 when it isn't there (PSP name, shape/cmn/locatshp).
SHAPE* SHAPE_locatez(void* file, const char* name);
// Copies the 4-character name of image index into name (PSP name, shape/cmn/shpsubs).
char* SHAPE_name(const void* file, int index, char* name);
// Bounds-checked pointer to image index of a shape file (its Offset entry); 0 past ImageCount (shape/cmn/shpsubs, unnamed).
void* SHAPE_pointer(void* file, unsigned int index);
// Walks a shape chain (SHAPE next offsets) to the first shape of type 0x69 and returns its data (just past the header),
// or 0 when the chain ends or the flag 0x10 of that shape is clear (shape/cmn/shpsubs, unnamed).
void* SHAPE_findblock69(const SHAPE* shape);
// Finds a shape in a shape file by its name.
SHAPE* SHAPE_locate(void* file, const char* name);
// Maps a pixel format (bits per pixel: 4, 8, 0xF, 0x10, 0x20 and a few others) to a type number, and a shape to
// its depth by a table lookup on the shape type byte (unnamed: shape/cmn/shptype and shpdepth).
int SHAPE_type(int format);
int SHAPE_depth(const SHAPE* shape);
// Pixel-offset code (PSP getoffset.cpp, names not assigned): 0x3B4448 is the 32-bit pixel offset, ((y * width) + x) * 32.
int SHAPEI_pixeloffset32(int x, int y, int width);
int SHAPEI_pixeloffset4(int x, int y, int width);
int SHAPEI_pixeloffset8(int x, int y, int width);
int SHAPEI_pixeloffset16(int x, int y, int width);
// Dispatches on the pixel format (4, 8, 0xF, 0x10 or 0x20 bits).
int SHAPEI_pixeloffset(int x, int y, int width, int unused, int format);
// Bit offset of pixel (x, y) in mip level `level` of a shape (shpgetoffset.cpp; PSP names not assigned), and the same as
// a pointer into the shape's pixels (offset >> 3).
int SHAPE_getpixeloffset(const SHAPE* shape, int x, int y, int level);

#ifdef __cplusplus
}

// The shape-type helpers have C++ (mangled) names in retail.
int SHAPE_depth(int type);
int SHAPE_isclut(int type);
// The size of an image of a shape type with its header (shape/cmn/shpsize).
int SHAPE_size(int type, int width, int height, unsigned int levels, bool swizzled);
#endif

} // namespace ssx::online::ssx3::game

#endif /* SHAPE_H */
