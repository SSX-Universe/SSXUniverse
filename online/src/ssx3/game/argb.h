// Copied from SSX 3 (the decomp's src/../include/argb.h).
#ifndef ARGB_H
#define ARGB_H

namespace ssx::online::ssx3::game {

struct tRGB;

// A colour with float channels in 0..1. Layout from the PSP debug info; the original header's name isn't
// known yet. Only the members used by decompiled code are declared.
struct tARGB {
    tARGB() {}
    // By value: retail builds temporaries with `sw zero` stores (cDebugFE::render, cFEStateUberTrick::onWidgetEvent,
    // the cfm_sav.h statics). cResetControl::gainFocus matches either way.
    tARGB(float a, float r, float g, float b) : A(a), R(r), G(g), B(b) {}
    inline tARGB(const tRGB& rgb); // alpha 1
    float& operator[](int channel) { return (&A)[channel]; }  // 0 alpha, 1 red, 2 green, 3 blue
    void set(float a, float r, float g, float b)
    {
        A = a;
        R = r;
        G = g;
        B = b;
    }
    float getIntensity() const { return R * 0.299f + G * 0.587f + B * 0.114f; }

    /* 0x0 */ float A;
    /* 0x4 */ float R;
    /* 0x8 */ float G;
    /* 0xC */ float B;
};

// A floating-point colour.
struct tRGB {
    tRGB() {}
    tRGB(float r, float g, float b) : R(r), G(g), B(b) {}
    inline tRGB(const tARGB& argb); // drops the alpha

    // Named colours (PSP tRGB::k*).
    static const tRGB kRed;
    static const tRGB kBlue;
    static const tRGB kYellow;
    static const tRGB kPurple;
    static const tRGB kGreen;
    static const tRGB kOrange;
    static const tRGB kBlack;
    static const tRGB kWhite;
    static const tRGB kGray;

    /* 0x0 */ float R;
    /* 0x4 */ float G;
    /* 0x8 */ float B;
};

inline tARGB::tARGB(const tRGB& rgb)
{
    A = 1.0f;
    R = rgb.R;
    G = rgb.G;
    B = rgb.B;
}

// Channel-wise scale and sum (the PSP build's operators).
inline tARGB operator*(const tARGB& colour, float scale)
{
    return tARGB(colour.A * scale, colour.R * scale, colour.G * scale, colour.B * scale);
}

// Channel-wise product (the PSP build's operator*(const tARGB&, const tARGB&)).
inline tARGB operator*(const tARGB& a, const tARGB& b)
{
    return tARGB(a.A * b.A, a.R * b.R, a.G * b.G, a.B * b.B);
}

inline tARGB operator+(const tARGB& a, const tARGB& b)
{
    return tARGB(a.A + b.A, a.R + b.R, a.G + b.G, a.B + b.B);
}

inline tARGB operator-(const tARGB& a, const tARGB& b)
{
    return tARGB(a.A - b.A, a.R - b.R, a.G - b.G, a.B - b.B);
}

inline tRGB::tRGB(const tARGB& argb)
{
    R = argb.R;
    G = argb.G;
    B = argb.B;
}

} // namespace ssx::online::ssx3::game

#endif /* ARGB_H */
