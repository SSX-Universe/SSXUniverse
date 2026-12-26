// Copied from SSX Tricky's decomp (render/ps2screentint.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudworld.h"

namespace ssx::online::tricky::hud {
// Descriptive name: swaps the edges in the texture of a picture that is drawn mirrored or upside down.
#define FLIP_PICTURE(flags, left, top, right, bottom, oldLeft, oldTop) \
    { \
        if (flags & PICTURE_MIRRORED) { \
            left = right; \
            right = oldLeft; \
        } \
        if (flags & PICTURE_UPSIDE_DOWN) { \
            top = bottom; \
            bottom = oldTop; \
        } \
    }

// Descriptive name: moves a picture's left upper corner, if the place given is another corner's or the middle's.
#define ALIGN_PICTURE(flags, drawX, drawY, width, height) \
    { \
        if (flags & PICTURE_FROM_BOTTOM) { \
            drawY -= (flags & PICTURE_ON_SIDE) ? width : height; \
        } \
        if (flags & PICTURE_FROM_RIGHT) { \
            drawX -= (flags & PICTURE_ON_SIDE) ? height : width; \
        } \
        if (flags & (PICTURE_CENTRED_X | PICTURE_CENTRED_Y)) { \
            if (flags & PICTURE_ON_SIDE) { \
                if (flags & PICTURE_CENTRED_X) { \
                    drawX -= height * 0.5f; \
                } \
                if (flags & PICTURE_CENTRED_Y) { \
                    drawY -= width * 0.5f; \
                } \
            } else { \
                if (flags & PICTURE_CENTRED_X) { \
                    drawX -= width * 0.5f; \
                } \
                if (flags & PICTURE_CENTRED_Y) { \
                    drawY -= height * 0.5f; \
                } \
            } \
        } \
    }

// Draws a picture; flags are ePictureFlags.
void drawPictureSized(void* picture, float x, float y, float width, float height, int flags)
{
    tOverlayPicture* entry = static_cast<tOverlayPicture*>(picture);
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetTexture(entry->TextureId, 0);
    float drawX = x;
    float drawY = y;
    float top = entry->TexTop;
    float left = entry->TexLeft;
    float bottom = entry->TexBottom;
    float right = entry->TexRight;
    float oldTop = top;
    float oldLeft = left;
    FLIP_PICTURE(flags, left, top, right, bottom, oldLeft, oldTop);
    ALIGN_PICTURE(flags, drawX, drawY, width, height);
    if (flags & PICTURE_ON_SIDE) {
        gShapeRenderer.drawRotRect(drawX, drawY, height, width, top, left, right, bottom);
    } else {
        // ONLINE: which button it shows, as the player may want to see another controller's.
        const tOverlayPicture* pictures = cAppMan::TheAppMan->Pictures;
        graphics->Button = entry == &pictures[PICTURE_X] ? std::optional(online::HudButton::South)
            : entry == &pictures[PICTURE_CIRCLE] ? std::optional(online::HudButton::East)
            : entry == &pictures[PICTURE_SQUARE] ? std::optional(online::HudButton::West)
            : entry == &pictures[PICTURE_TRIANGLE] ? std::optional(online::HudButton::North)
                                                   : std::nullopt;
        gShapeRenderer.drawTexturedRect(drawX, drawY, width, height, top, left, right, bottom);
        graphics->Button.reset();
    }
}

// Fills a rectangle with tiles of a texture, tilesX by tilesY of them; the last ones are cut off. The flags are
// drawPictureSized's.
void drawPictureTiled(void* picture, float x, float y, float width, float height, int flags, float tilesX, float tilesY)
{
    tOverlayPicture* entry = static_cast<tOverlayPicture*>(picture);
    cGraphicsMan* graphics = cAppMan::TheAppMan->GraphicsMan;
    graphics->SetTexture(entry->TextureId, 0);
    float drawX = x;
    float drawY = y;
    float top = entry->TexTop;
    float left = entry->TexLeft;
    float bottom = entry->TexBottom;
    float right = entry->TexRight;
    float oldTop = top;
    float oldLeft = left;
    if (tilesX <= 0.0f || tilesY <= 0.0f) {
        return;
    }
    float tileWidth = width / tilesX;
    float tileHeight = height / tilesY;
    FLIP_PICTURE(flags, left, top, right, bottom, oldLeft, oldTop);
    if (flags & PICTURE_FROM_BOTTOM) {
        drawY -= height;
    }
    if (flags & PICTURE_FROM_RIGHT) {
        drawX -= width;
    }
    if (flags & PICTURE_CENTRED_X) {
        drawX -= width * 0.5f;
    }
    if (flags & PICTURE_CENTRED_Y) {
        drawY -= height * 0.5f;
    }
    int rows = static_cast<int>(tilesY);
    int columns = static_cast<int>(tilesX);
    float tileX;
    float tileY = drawY;
    int i;
    int j;
    if (rows) {
        for (i = 0; i < rows; i++) {
            tileX = drawX;
            if (flags & PICTURE_ON_SIDE) {
                for (j = 0; j < columns; j++) {
                    gShapeRenderer.drawRotRect(tileX, tileY, tileWidth, tileHeight, top, left, right, bottom);
                    tileX += tileWidth;
                }
                if (columns != tilesX) {
                    gShapeRenderer.drawRotRect(tileX, tileY, drawX + width - tileX, tileHeight, top, left, right,
                        top + (bottom - top) * (tilesX - columns));
                }
            } else {
                for (j = 0; j < columns; j++) {
                    gShapeRenderer.drawTexturedRect(tileX, tileY, tileWidth, tileHeight, top, left, right, bottom);
                    tileX += tileWidth;
                }
                if (columns != tilesX) {
                    gShapeRenderer.drawTexturedRect(tileX, tileY, drawX + width - tileX, tileHeight, top, left,
                        left + (right - left) * (tilesX - columns), bottom);
                }
            }
            tileY += tileHeight;
        }
    }
    if (rows != tilesY) {
        tileX = drawX;
        if (flags & PICTURE_ON_SIDE) {
            left += (right - left) * (1.0f - (tilesY - rows));
            tileHeight = drawY + height - tileY;
            for (j = 0; j < columns; j++) {
                gShapeRenderer.drawRotRect(tileX, tileY, tileWidth, tileHeight, top, left, right, bottom);
                tileX += tileWidth;
            }
            if (columns != tilesX) {
                gShapeRenderer.drawRotRect(tileX, tileY, drawX + width - tileX, tileHeight, top, left, right,
                    top + (bottom - top) * (tilesX - columns));
            }
        } else {
            float lastBottom = top + (bottom - top) * (tilesY - rows);
            tileHeight = drawY + height - tileY;
            for (j = 0; j < columns; j++) {
                gShapeRenderer.drawTexturedRect(tileX, tileY, tileWidth, tileHeight, top, left, right, lastBottom);
                tileX += tileWidth;
            }
            if (columns != tilesX) {
                gShapeRenderer.drawTexturedRect(tileX, tileY, drawX + width - tileX, tileHeight, top, left,
                    left + (right - left) * (tilesX - columns), lastBottom);
            }
        }
    }
}


} // namespace ssx::online::tricky::hud
