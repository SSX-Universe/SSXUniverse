// Copied from SSX Tricky's decomp (ui/overlayrecord.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD_OVERLAYRECORD_H
#define HUD_OVERLAYRECORD_H


namespace ssx::online::tricky::hud {
// Descriptive name: a picture that the overlays and the front end draw: a part of a texture, and its size.
struct tOverlayPicture {
    // The default values are the ones the files' static initialisers store (see ui/overlaydefaults.h).
    tOverlayPicture(int textureId = -1, float width = 1.0f, float height = 1.0f, float texTop = 0.0f, float texLeft = 0.0f,
                    float texRight = 1.0f, float texBottom = 1.0f)
        : TextureId(textureId), Width(width), Height(height), TexTop(texTop), TexLeft(texLeft), TexRight(texRight),
          TexBottom(texBottom)
    {
    }

    // Descriptive name: The id of the texture the picture is taken from, -1 for none.
    /* 0x00 */ int TextureId;
    // Descriptive names: the size the picture is drawn at when it is not scaled.
    /* 0x04 */ float Width;
    /* 0x08 */ float Height;
    // Descriptive name: The texture coordinate of the picture's top edge.
    /* 0x0C */ float TexTop;
    // Descriptive name: The texture coordinate of the picture's left edge.
    /* 0x10 */ float TexLeft;
    // Descriptive name: The texture coordinate of the picture's right edge.
    /* 0x14 */ float TexRight;
    // Descriptive name: The texture coordinate of the picture's bottom edge.
    /* 0x18 */ float TexBottom;
};

// How a picture is drawn, as bits (our names).
enum ePictureFlags {
    PICTURE_MIRRORED = 1,
    PICTURE_UPSIDE_DOWN = 2,
    PICTURE_FROM_BOTTOM = 4, // y is its bottom edge
    PICTURE_FROM_RIGHT = 8, // x is its right edge
    PICTURE_ON_SIDE = 0x10,
    PICTURE_CENTRED_X = 0x20,
    PICTURE_CENTRED_Y = 0x40,
    PICTURE_CENTRED = PICTURE_CENTRED_X | PICTURE_CENTRED_Y,
};

// Descriptive name: Draws an overlay picture at a size.
void drawPictureSized(void* picture, float x, float y, float width, float height, int flags);

// Descriptive name: draws an overlay picture at a place, scaled.
inline void drawPictureScaled(void* picture, float x, float y, int flags, float scaleX, float scaleY)
{
    tOverlayPicture* entry = static_cast<tOverlayPicture*>(picture);
    drawPictureSized(picture, x, y, entry->Width * scaleX, entry->Height * scaleY, flags);
}
// Descriptive name: Draws an overlay picture as tiles.
void drawPictureTiled(void* picture, float x, float y, float width, float height, int flags, float tilesX, float tilesY);

} // namespace ssx::online::tricky::hud

#endif /* HUD_OVERLAYRECORD_H */
