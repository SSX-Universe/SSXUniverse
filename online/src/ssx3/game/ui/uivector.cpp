// Copied from SSX 3 (the decomp's src/ui/uivector.cpp).
#include "fe/hudworld.h"
#include "ui/uiinput.h"
#include "ui/uiengine.h"
#include "ui/uiscreen.h"
#include "ui/uivector.h"
#include "confman/cfm_sav.h"
#include "ui/uisound.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

cUIVector::cUIVector(cUIScreen* screen, cUIThing* parent)
    : cUIThing(screen, parent)
{
    mpTriangles = 0;
    mpVertexColour = 0;
    mpVertexPosition = 0;
    mpVertexPositionRender = 0;
    mpUV = 0;
    mpVertices = 0;
}

cUIVector::~cUIVector()
{
    delete[] mpVertexColour;
    delete[] mpVertexPosition;
    delete[] mpVertexPositionRender;
    delete[] mpUV;
    delete[] mpVertices;
}

// Gives every vertex the colour, with its channels truncated to whole steps of 0-255.
void cUIVector::setColour(const tARGB& colour)
{
    tARGB vertexColour = colour;
    mColour = colour;
    if (mpVertexColour != 0) {
        vertexColour.A = static_cast<int>(colour.A * 255.0f);
        vertexColour.R = static_cast<int>(colour.R * 255.0f);
        vertexColour.G = static_cast<int>(colour.G * 255.0f);
        vertexColour.B = static_cast<int>(colour.B * 255.0f);
        for (unsigned int i = 0; i < mAttrVector.mNumVertices; i++) {
            mpVertexColour[i] = vertexColour;
        }
    }
}

// Sets up the shape from its record: the flags, the triangle list after it and the vertex arrays. An unfilled
// shape also gets line vertices.
void cUIVector::setUIData(tUIBaseObject* data)
{
    cUIThing::setUIData(data);
    tUIVector* vector = static_cast<tUIVector*>(data);
    mAttrVector.mFill = vector->mFlags & 1;
    mAttrVector.mLoop = vector->mFlags & 2;
    mAttrVector.mNumTriangles = vector->mNumTriangles;
    if (mAttrVector.mNumTriangles) {
        mpTriangles = reinterpret_cast<unsigned char*>(vector + 1);
    }
    mAttrVector.mNumVertices = vector->mNumVertices;
    if (vector->mNumVertices) {
        mpVertexColour = new tARGB[vector->mNumVertices];
        mpVertexPosition = new t3Vector[vector->mNumVertices];
        mpVertexPositionRender = new t3Vector[vector->mNumVertices];
        for (int i = 0; i < vector->mNumVertices; i++) {
            mpVertexPosition[i] = t3Vector::Zero;
        }
    }
    if (!mAttrVector.mFill) {
        mpVertices = new tBxVertex[mAttrVector.mNumVertices];
    }
}

// Channels from 21 up animate the vertices, nine per vertex: position, texture coordinates, then colour.
void cUIVector::setChannelData(unsigned short channel, float value)
{
    if (mpVertexPosition == 0) {
        return;
    }
    if (channel >= 21) {
        channel -= 21;
        unsigned short vertex = channel / 9u;
        if (vertex < mAttrVector.mNumVertices) {
            unsigned short component = channel % 9u;
            switch (component) {
            case 0:
                mpVertexPosition[vertex].x = value;
                break;
            case 1:
                mpVertexPosition[vertex].y = value;
                break;
            case 2:
                mpVertexPosition[vertex].z = value;
                break;
            // ONLINE: 3 and 4 were for texture coordinates, which none has
            case 5:
                mpVertexColour[vertex].A = value;
                break;
            case 6:
                mpVertexColour[vertex].R = value;
                break;
            case 7:
                mpVertexColour[vertex].G = value;
                break;
            case 8:
                mpVertexColour[vertex].B = value;
                break;
            }
        }
    } else {
        cUIThing::setChannelData(channel, value);
    }
}

// setChannelData for a keyframe packet's (channel, value) pairs.
void cUIVector::setChannelDataKCP(unsigned int numChannels, short* data)
{
    if (mpVertexPosition == 0) {
        return;
    }
    for (unsigned int i = 0; i < numChannels; i++, data += 2) {
        float value = data[1];
        int channel = data[0];
        if (channel >= 21) {
            channel -= 21;
            unsigned short vertex = channel / 9;
            if (vertex < mAttrVector.mNumVertices) {
                switch (channel % 9) {
                case 0:
                    mpVertexPosition[vertex].x = value;
                    break;
                case 1:
                    mpVertexPosition[vertex].y = value;
                    break;
                case 2:
                    mpVertexPosition[vertex].z = value;
                    break;
                case 5:
                    mpVertexColour[vertex].A = value;
                    break;
                case 6:
                    mpVertexColour[vertex].R = value;
                    break;
                case 7:
                    mpVertexColour[vertex].G = value;
                    break;
                case 8:
                    mpVertexColour[vertex].B = value;
                    break;
                }
            }
        } else {
            switch (channel) {
            case 0:
                mPosition.x = value;
                break;
            case 1:
                mPosition.y = value;
                break;
            case 9:
                mScale.x = value * (1.0f / 100.0f);
                break;
            case 10:
                mScale.y = value * (1.0f / 100.0f);
                break;
            case 12:
                setPivot(static_cast<unsigned char>(value));
                break;
            case 13:
                mColour.A = value * (1.0f / 255.0f);
                break;
            case 14:
                mColour.R = value * (1.0f / 255.0f);
                break;
            case 15:
                mColour.G = value * (1.0f / 255.0f);
                break;
            case 16:
                mColour.B = value * (1.0f / 255.0f);
                break;
            case 6:
                mSize.x = value;
                break;
            case 7:
                mSize.y = value;
                break;
            }
        }
    }
}

// The PSP build reaches a vertex position's x and y through t4vect::x() / t4vect::y(), inlined reference accessors.
static inline float& vecX(t4Vector& vec) { return vec.x; }
static inline float& vecY(t4Vector& vec) { return vec.y; }

// Scales the vertices into the render copy, then draws them at the element's position: a filled shape as its
// indexed triangles, an outline as a line strip.
void cUIVector::render2D(float x, float y)
{
    if (mpVertexPosition == 0) {
        return;
    }
    for (unsigned int i = 0; i < mAttrVector.mNumVertices; i++) {
        mpVertexPositionRender[i] = mpVertexPosition[i];
        mpVertexPositionRender[i].x *= mScale.x;
        mpVertexPositionRender[i].y *= mScale.y;
        // PORT: anchors.
        mpVertexPositionRender[i].x += portUICornerOffset(mAttr.mAnchor, mpVertexPositionRender[i].x + mPosition.x + x);
    }
    // cUIThing::getDrawLayer (only declared): retail loads mAttr's second byte.
    HUDWorld->Graphics.SetDrawLayer(getDrawLayer() + 9);
    HUDWorld->Graphics.SetTexture(-1, 0);
    if (mAttrVector.mFill) {
        t3Vector offset(mPosition.x + x, mPosition.y + y, 0.0f);
        HUDWorld->Graphics.RenderIndexedTriList(mAttrVector.mNumTriangles, mAttrVector.mNumVertices,
                                                           mpTriangles, mpVertexPositionRender, 0, mpVertexColour,
                                                           offset);
    } else if (mpVertices != 0) {
        for (unsigned int i = 0; i < mAttrVector.mNumVertices; i++) {
            mpVertices[i].p = t4Vector(mpVertexPositionRender[i], 1.0f);
            vecX(mpVertices[i].p) += mPosition.x + x;
            vecY(mpVertices[i].p) += mPosition.y + y;
            mpVertices[i].one = 1.0f;
            mpVertices[i].u = 0.0f;
            mpVertices[i].v = 0.0f;
            mpVertices[i].a = static_cast<unsigned int>(mpVertexColour[i].A * 0.5f);
            mpVertices[i].r = static_cast<unsigned int>(mpVertexColour[i].R * 0.5f);
            mpVertices[i].g = static_cast<unsigned int>(mpVertexColour[i].G * 0.5f);
            mpVertices[i].b = static_cast<unsigned int>(mpVertexColour[i].B * 0.5f);
        }
        HUDWorld->Graphics.RenderLineStrip(mAttrVector.mNumVertices,
                                                      reinterpret_cast<const tBxVertex*>(mpVertices), 0);
    }
}

void cUIVector::update(unsigned short ev)
{
    if (mpAnim != 0) {
        mpAnim->updateThing(this, mAnimPlaybackStatus, ev);
        mpAnim->updateFrame(mAnimPlaybackStatus);
    }
}

// The width and height of the vertices' bounding box.
void cUIVector::getSize(t3Vector& size)
{
    size = t3Vector::Zero;
    if (mpVertexPosition != 0) {
        float minX = 1000.0f;
        float maxX = -1000.0f;
        float minY = 1000.0f;
        float maxY = -1000.0f;
        size = t3Vector::Zero;
        for (unsigned int i = 0; i < mAttrVector.mNumVertices; i++) {
            if (mpVertexPosition[i].x < minX) {
                minX = mpVertexPosition[i].x;
            }
            if (mpVertexPosition[i].x > maxX) {
                maxX = mpVertexPosition[i].x;
            }
            if (mpVertexPosition[i].y < minY) {
                minY = mpVertexPosition[i].y;
            }
            if (mpVertexPosition[i].y > maxY) {
                maxY = mpVertexPosition[i].y;
            }
        }
        size.x = maxX - minX;
        size.y = maxY - minY;
    }
}

// A four-vertex shape is rebuilt as a rectangle of the new size, keeping vertex 0.
void cUIVector::setSize(const t3Vector& size)
{
    if (mAttrVector.mNumVertices == 4) {
        for (signed char i = 1; i < 4; i++) {
            mpVertexPosition[i] = mpVertexPosition[0];
        }
        mpVertexPosition[1].x += size.x;
        mpVertexPosition[3].y += size.y;
        mpVertexPosition[2].x += size.x;
        mpVertexPosition[2].y += size.y;
    }
    mSize = size;
}

cUISoundInterface gUISoundNull; // the silent default sound interface

} // namespace ssx::online::ssx3::game
