// Data the decomp uses but doesn't define, since nothing shows which of its files owns it. The decomp's maintainers
// wrote up what each is (types, start values, readers and writers), and the port defines them here until the decomp
// can. Names are the decomp's at the pinned commit.

// The display's size, which cPS2GraphicsMan::ApplyDisplayMode stores (gFrameWidth and gFrameHeight to be). Nothing
// reads them: the code that uses the size takes the graphics manager's members.
unsigned int gFrameWidth = 0;
unsigned int gFrameHeight = 0;

// The speech system's memory of the last parameter it noted and its mask (lib/spch/spchpick.cpp).
int gSpchPostedParm = 0;
int gSpchPostedMask = 0;

// The empty name of kCameraModeNames' last entry; the loops stop before they read it.
extern const char D_00382DE0[] = "";

// How far a shaking camera is off: tCamData::placeShot adds an entry to x and one to z, times the shake's strength,
// going through the table 3 entries at a time (63 rows of 3).
float kCameraShakeOffsets[189] = {
    0.007656f, -0.02324f, -0.046293f,
    -0.053843f, -0.04126f, -0.023437f,
    -0.01147f, 0.000763f, 0.020193f,
    0.031326f, 0.029149f, 0.027191f,
    0.02073f, 0.025517f, 0.01655f,
    0.00899f, 0.009646f, 0.012127f,
    0.019056f, 0.010477f, -0.001313f,
    -0.023919f, -0.033619f, -0.048842f,
    -0.081018f, -0.11698f, -0.113549f,
    -0.066167f, 0.000845f, 0.035741f,
    0.07219f, 0.145623f, 0.192548f,
    0.179413f, 0.136866f, 0.081238f,
    0.036397f, -0.066436f, -0.182546f,
    -0.235453f, -0.228846f, -0.211043f,
    -0.179567f, -0.135803f, -0.066119f,
    0.009836f, 0.070439f, 0.159924f,
    0.259532f, 0.298076f, 0.290641f,
    0.263246f, 0.234568f, 0.210665f,
    0.186214f, 0.158738f, 0.112326f,
    0.079277f, 0.056305f, 0.03751f,
    0.031831f, 0.035916f, 0.046506f,
    0.044766f, 0.045039f, 0.051417f,
    0.080113f, 0.084518f, 0.07674f,
    0.06528f, 0.051006f, 0.019807f,
    0.030574f, 0.053131f, 0.030293f,
    -0.022333f, -0.047118f, -0.07013f,
    -0.088867f, -0.092435f, -0.092216f,
    -0.09488f, -0.106676f, -0.108822f,
    -0.088103f, -0.05122f, -0.019284f,
    0.026984f, 0.073692f, 0.084298f,
    0.108438f, 0.162054f, 0.224469f,
    0.239703f, 0.228544f, 0.199709f,
    0.187677f, 0.152115f, 0.118046f,
    0.102909f, 0.116509f, 0.128247f,
    0.127429f, 0.110145f, 0.112659f,
    0.114795f, 0.080335f, 0.028835f,
    -0.017943f, -0.041672f, -0.035301f,
    -0.022726f, -0.040581f, -0.070994f,
    -0.084577f, -0.079189f, -0.093008f,
    -0.164206f, -0.258563f, -0.298262f,
    -0.319914f, -0.370838f, -0.406177f,
    -0.393308f, -0.34948f, -0.306192f,
    -0.282226f, -0.239827f, -0.173897f,
    -0.146932f, -0.122146f, -0.08654f,
    -0.047369f, -0.040994f, -0.087136f,
    -0.128785f, -0.120479f, -0.11591f,
    -0.131373f, -0.136501f, -0.123376f,
    -0.106112f, -0.095388f, -0.088481f,
    -0.015063f, 0.055575f, 0.057934f,
    0.051021f, 0.049284f, 0.046714f,
    0.026677f, -0.019284f, -0.033875f,
    -0.02207f, -0.025916f, -0.039755f,
    -0.037042f, -0.01934f, 0.013231f,
    0.022641f, 0.01823f, 0.015967f,
    0.010667f, 0.005963f, -0.012197f,
    -0.020988f, -0.001012f, 0.023329f,
    0.051183f, 0.067463f, 0.087893f,
    0.126004f, 0.143214f, 0.147353f,
    0.133515f, 0.105404f, 0.055487f,
    -0.039391f, -0.151503f, -0.19889f,
    -0.211737f, -0.232745f, -0.250468f,
    -0.253734f, -0.175075f, -0.08725f,
    -0.046734f, -0.017868f, 0.017338f,
};
