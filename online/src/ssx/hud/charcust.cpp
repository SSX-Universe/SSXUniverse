// From SSX (2000)'s decomp: the rider's screen (fe/fe3dtrackselectscreen.cpp: cFE3DCharCustScreen, its popups and prompts),
// what moves on every screen (fe/fe3dscreen.cpp: cFE3DScreen::animate) and its rows (fe/fe3doptionscreen.cpp: cFE3DWidget),
// with the wide pictures of its port (games/ssx/port/game/graphics_model.cpp: widened_menu).
#include "charcust.h"

#include "hudworld.h"
#include "textblock.h"
#include "ssx/core/packed_image.h"
#include "ssx/online/bytes.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <iterator>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

using hud::tARGB;

enum tMenuObject {
    kMenuObject_Player1Entries = 0x12D,
    kMenuObject_CustomBackdrop = 0x141,
    kMenuObject_Custom_TrickBook = 0x172,
    kMenuObject_Custom_Accept = 0x173,
    kMenuObject_Custom_Board = 0x174,
    kMenuObject_Custom_Outfit = 0x175,
    kMenuObject_Backdrop0 = 0x1B0,
    kMenuObject_Backdrop2 = 0x1B1,
    kMenuObject_MenuPart1 = 0x318,
    kMenuObject_MenuPart0 = 0x319,
    kMenuObject_ButtonTriangle = 0x358,
    kMenuObject_ButtonX = 0x359,
    kMenuObject_ButtonCircle = 0x35A,
    kMenuObject_ButtonSquare = 0x35B,
    kMenuObject_HelpPart0 = 0x362,
    kMenuObject_HelpPart1 = 0x363,
    kMenuObject_Backdrop1 = 0x364,
    kMenuObject_Backdrop3 = 0x365
};
enum tFELayer { kFELayer_Backdrop = 7, kFELayer_Scene = 8, kFELayer_Rank = 9, kFELayer_Icons = 0xA, kFELayer_Entries = 0xB, kFELayer_Text = 0xC, kFELayer_HelpPanel = 0xE, kFELayer_Help = 0xF };
enum tFEText { kFEPrompt_Select = 0x11D, kFEPrompt_Previous = 0x11E, kFEHelp_AcceptCharacter = 0x18F, kFEHelp_ModifyOutfit = 0x190, kFEHelp_ModifyBoard = 0x195, kFEHelp_RotateCharacter = 0x196, kFEHelp_RotateBoard = 0x197, kText_RankNewbie = 0x1C0 };

// An entry, its icon and its name (gCharCustomEntries, gEntryIcons), in the order of the screen.
struct tEntry {
    int Id, Icon, Name;
};
constexpr tEntry kEntries[] = {{kMenuObject_Custom_Accept, 260, 825}, {kMenuObject_Custom_Board, 428, 817}, {kMenuObject_Custom_Outfit, 427, 818}, {kMenuObject_Custom_TrickBook, 426, 819}};
constexpr int kRankObjects[10] = {332, 333, 331, 329, 330, 328, 326, 327, 325, 323};
constexpr const char* kBloodTypeNames[8] = {"A+", "B+", "AB+", "O+", "A-", "B-", "AB-", "O-"};
constexpr const char* kRidingStyleNames[3] = {"BX", "FREESTYLE", "ALPINE"};

// The menus' picture is 512 by 448, with 0 in the middle; what comes out has it 480 high.
constexpr float kAcross = 640.0f / 512.0f, kDown = 480.0f / 448.0f;
constexpr Vec3 kEye{-50.0f, 0.0f, -30.0f};
constexpr float kTall = 0.75f;  // of the view, against how wide it is (a quarter of a turn)

struct Moved {
    Vec3 by;
    float scale = 1.0f, alpha = 1.0f;
    Vec3 colour{1.0f, 1.0f, 1.0f};
};

class CharCust final : public CharCustScreen {
public:
    CharCust(const std::string& filesDir, const RiderFacts& rider, float arrows)
        : rider_(rider), arrows_(arrows), menuFont_(platform::JoinPath(filesDir, "DATA/FONTS/FEHEMI.SFN"), 1.0f, 1.0f, pictures_),
          localeFont_(platform::JoinPath(filesDir, "DATA/FONTS/LOCALE.SFN"), 1.25f, 1.0f, pictures_) {
        std::transform(rider_.name.begin(), rider_.name.end(), rider_.name.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    }

    bool Load(const std::string& filesDir, std::string* error) {
        const auto fail = [&](std::string why) {
            if (error) *error = std::move(why);
            return false;
        };
        if (!menuFont_.Good() || !localeFont_.Good()) return fail("the menus' fonts can't be read");
        std::vector<int> ids = {kMenuObject_Player1Entries, kMenuObject_CustomBackdrop, kMenuObject_Backdrop0, kMenuObject_Backdrop1, kMenuObject_Backdrop2, kMenuObject_Backdrop3, kMenuObject_MenuPart0, kMenuObject_MenuPart1,
                                kMenuObject_HelpPart0, kMenuObject_HelpPart1, kMenuObject_ButtonTriangle, kMenuObject_ButtonX, kMenuObject_ButtonCircle, kMenuObject_ButtonSquare};
        for (const tEntry& e : kEntries) ids.insert(ids.end(), {e.Id, e.Icon, e.Name});
        ids.insert(ids.end(), std::begin(kRankObjects), std::end(kRankObjects));
        std::optional<MenuScene> scene = LoadMenuScene(filesDir, ids, error);
        if (!scene) return false;
        const i32 first = static_cast<i32>(pictures_.size());
        std::map<i32, i32> bright;  // the ranking's: colours go up to twice a picture's there
        for (auto& [id, thing] : scene->things) {
            const bool rank = std::find(std::begin(kRankObjects), std::end(kRankObjects), id) != std::end(kRankObjects);
            for (MenuTriangle& t : thing.triangles) {
                if (t.picture < 0) continue;
                if (rank) {
                    const auto [found, added] = bright.try_emplace(t.picture, static_cast<i32>(scene->pictures.size()));
                    if (added) {
                        Image twice = scene->pictures[static_cast<size_t>(t.picture)];
                        const auto brighter = [](std::span<u8> rgba) {
                            for (size_t i = 0; i < rgba.size(); ++i) {
                                if (i % 4 != 3) rgba[i] = static_cast<u8>(std::min(rgba[i] * 2, 255));
                            }
                        };
                        brighter(twice.rgba);
                        ChangeDetail(twice, brighter);
                        scene->pictures.push_back(std::move(twice));
                    }
                    t.picture = found->second;
                }
                t.picture += first;
            }
        }
        std::move(scene->pictures.begin(), scene->pictures.end(), std::back_inserter(pictures_));
        things_ = std::move(scene->things);

        std::vector<u8> texts;
        if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/LANG/AMERICAN.LOC"), texts)) return fail("DATA/LANG/AMERICAN.LOC can't be read");
        app_ = std::make_unique<hud::cHUDAppMan>(menuFont_, localeFont_);
        app_->Texts.resize(kText_RankNewbie + 1);
        for (const int id : {kFEPrompt_Select, kFEPrompt_Previous, kFEHelp_AcceptCharacter, kFEHelp_ModifyOutfit, kFEHelp_ModifyBoard, kFEHelp_RotateCharacter, kFEHelp_RotateBoard, kText_RankNewbie}) {
            std::u16string text = ea::LanguageText(texts, static_cast<u32>(id));
            if (!text.empty() && text.front() == u'"') text.erase(0, 1);  // getUnquotedString
            if (!text.empty() && text.back() == u'"') text.pop_back();
            // Here another stick or key turns them than on the console, and the player may have changed it.
            if (id == kFEHelp_RotateCharacter || id == kFEHelp_RotateBoard) {
                if (const size_t dash = text.find(u'-'); dash != std::u16string::npos) text = u"Right stick " + text.substr(dash);
            }
            app_->Texts[static_cast<size_t>(id)].assign(text.begin(), text.end());
            app_->Texts[static_cast<size_t>(id)].push_back(0);
        }
        return true;
    }

    const std::vector<Image>& Pictures() const override { return pictures_; }

    void Draw(const State& state, std::vector<online::HudQuad>& out) const override {
        std::vector<online::HudQuad> quads;
        out.push_back({.at = Vec2(0.0f, 0.0f), .size = Vec2(state.width, 480.0f), .colour = Color(0, 0, 0, 1)});
        DrawScene(state, quads);
        DrawTexts(state, quads);
        std::stable_sort(quads.begin(), quads.end(), [](const online::HudQuad& a, const online::HudQuad& b) { return a.layer < b.layer; });
        out.insert(out.end(), quads.begin(), quads.end());
    }

    Rect Icon(const State& state, Cursor cursor) const override { return Around(state, kEntries[static_cast<size_t>(cursor)].Icon, {}); }
    Rect Prompt(const State& state, bool back) const override {
        const Rect button = Around(state, back ? kMenuObject_ButtonCircle : kMenuObject_ButtonX, back ? BackButton() : Moved{});
        constexpr float kText = 110.0f;
        return Rect(button.x - kText, button.y, button.w + kText, button.h);
    }
    Rect ModPrompt(const State& state) const override {
        const Rect button = Around(state, kMenuObject_ButtonSquare, ModButton());
        constexpr float kText = 130.0f;
        return Rect(button.x - kText, button.y, button.w + kText, button.h);
    }
    Rect ModRow(const State& state, int line) const override {
        return Rect(kModX * kAcross + state.width * 0.5f, (static_cast<float>(kModY + line * kModLine - 1) + 224.0f) * kDown, kModWidth * kAcross, kModLine * kDown);
    }

private:
    static constexpr float kMostSeen = 1e6f;

    const MenuThing& Thing(int id) const { return things_.at(id); }
    // The launcher goes back with circle, which has its picture in triangle's place then.
    Moved BackButton() const { return {.by = {0.0f, Thing(kMenuObject_ButtonTriangle).at.y - Thing(kMenuObject_ButtonCircle).at.y, 0.0f}}; }

    // The mods' outfits are ours (the port's cPortOutfitPopup): their button goes under the other two.
    Moved ModButton() const {
        const Vec3 cross = Thing(kMenuObject_ButtonX).at, triangle = Thing(kMenuObject_ButtonTriangle).at, own = Thing(kMenuObject_ButtonSquare).at;
        return {.by = {triangle.x * 2.0f - cross.x - own.x, triangle.y * 2.0f - cross.y - own.y, triangle.z * 2.0f - cross.z - own.z}};
    }
    static constexpr int kModX = 12, kModY = -72, kModWidth = 166, kModLine = 21;

    // Where a place is in the picture, -1 to 1 from side to side of a 4:3 one, and from its top to its bottom.
    static Vec2 See(Vec3 p) {
        const float away = std::max(p.x - kEye.x, 1.0f);
        return Vec2(-(p.z - kEye.z) / away, (p.y - kEye.y) / (away * kTall));
    }

    // widened_menu: what a wide picture does to a thing, across (x' = x * first + second) and down.
    struct Wider {
        float across = 1.0f, shift = 0.0f, down = 1.0f;
    };
    static bool IsBackdrop(int id) { return id == kMenuObject_Backdrop0 || id == kMenuObject_Backdrop1 || id == kMenuObject_Backdrop2 || id == kMenuObject_Backdrop3; }
    Wider WiderOf(const State& state, int id) const {
        const float wide = state.width / 640.0f;
        if (IsBackdrop(id)) return {wide, 0.0f, wide};
        float left = kMostSeen, right = -kMostSeen;
        const MenuThing& thing = Thing(id);
        for (const MenuTriangle& t : thing.triangles) {
            for (const Vec3& c : t.corners) {
                const float x = See(thing.at + c).x;
                left = std::min(left, x), right = std::max(right, x);
            }
        }
        const bool leftHalf = left <= -1.0f && std::abs(right) < 0.1f, rightHalf = right >= 1.0f && std::abs(left) < 0.1f;
        if (!leftHalf && !rightHalf) return {};
        const float inner = leftHalf ? right : left, outer = leftHalf ? left : right, a = (outer * wide - inner) / (outer - inner);
        return {a, inner * (1.0f - a), 1.0f};
    }
    static Vec2 Place(const State& state, const Wider& wider, const MenuThing& thing, Vec3 corner, const Moved& moved) {
        const Vec2 seen = See(thing.at + moved.by + corner * moved.scale);
        return Vec2(state.width * 0.5f + 320.0f * (seen.x * wider.across + wider.shift), 240.0f + 240.0f * seen.y * wider.down);
    }
    Rect Around(const State& state, int id, const Moved& moved) const {
        const MenuThing& thing = Thing(id);
        const Wider wider = WiderOf(state, id);
        Vec2 low(kMostSeen, kMostSeen), high(-kMostSeen, -kMostSeen);
        for (const MenuTriangle& t : thing.triangles) {
            for (const Vec3& c : t.corners) {
                const Vec2 p = Place(state, wider, thing, c, moved);
                low = Vec2(std::min(low.x, p.x), std::min(low.y, p.y)), high = Vec2(std::max(high.x, p.x), std::max(high.y, p.y));
            }
        }
        return Rect(low.x, low.y, std::max(high.x - low.x, 0.0f), std::max(high.y - low.y, 0.0f));
    }

    void DrawObject(const State& state, int id, i32 layer, const Moved& moved, std::vector<online::HudQuad>& out) const {
        const MenuThing& thing = Thing(id);
        const Wider wider = WiderOf(state, id);
        for (const MenuTriangle& t : thing.triangles) {
            if (t.picture < 0) continue;
            online::HudQuad quad{.picture = t.picture, .colour = Color(moved.colour.x, moved.colour.y, moved.colour.z, moved.alpha), .layer = layer, .shape = online::HudQuad::Shape::Triangle};
            for (size_t i = 0; i < 3; ++i) quad.points[i] = Place(state, wider, thing, t.corners[i], moved), quad.uv[i] = t.uv[i];
            out.push_back(quad);
        }
    }
    // A button as a rectangle, for another controller's picture to go in its place.
    void DrawButton(const State& state, int id, online::HudButton button, const Moved& moved, std::vector<online::HudQuad>& out) const {
        const Rect at = Around(state, id, moved);
        Vec2 from(kMostSeen, kMostSeen), to(-kMostSeen, -kMostSeen);
        i32 picture = -1;
        for (const MenuTriangle& t : Thing(id).triangles) {
            picture = t.picture;
            for (const Vec2& uv : t.uv) from = Vec2(std::min(from.x, uv.x), std::min(from.y, uv.y)), to = Vec2(std::max(to.x, uv.x), std::max(to.y, uv.y));
        }
        if (picture >= 0) out.push_back({.picture = picture, .at = Vec2(at.x, at.y), .size = Vec2(at.w, at.h), .from = from, .to = to, .layer = kFELayer_Help, .button = button});
    }

    void DrawScene(const State& state, std::vector<online::HudQuad>& out) const {
        const float seconds = static_cast<float>(state.tick % 240) / 60.0f;
        // cFE3DScreen::animate: the backdrop's two copies, which slide by with the second fading out,
        for (int i = 0; i < 2; ++i) {
            const float offset = -std::lerp(static_cast<float>(i) * 50.0f, static_cast<float>(i + 1) * 50.0f, seconds / 4.0f), alpha = i == 1 ? 1.0f - seconds / 4.0f : 1.0f;
            for (const int id : {kMenuObject_Backdrop0, kMenuObject_Backdrop1}) DrawObject(state, id, kFELayer_Backdrop, {.by = {offset, 0.0f, 14.0f}, .alpha = alpha}, out);
            for (const int id : {kMenuObject_Backdrop2, kMenuObject_Backdrop3}) DrawObject(state, id, kFELayer_Backdrop, {.by = {offset, 0.0f, 16.0f}, .alpha = alpha}, out);
        }
        // and the pulse of what the cursor is on.
        const float since = static_cast<float>(std::max(state.tick - state.pulseTick, 0) % 300) / 60.0f;
        const float wave = state.choosing || !state.modList.empty() ? 1.0f : std::sin(since / 5.0f * 6.2831855f * 4.0f), pulse = (wave + 1.0f) / 11.0f + 1.01f;

        for (const int id : {kMenuObject_MenuPart0, kMenuObject_MenuPart1, kMenuObject_CustomBackdrop, kMenuObject_Player1Entries}) DrawObject(state, id, kFELayer_Scene, {}, out);
        for (size_t i = 0; i < std::size(kEntries); ++i) {
            const bool chosen = i == static_cast<size_t>(state.cursor), used = kEntries[i].Id != kMenuObject_Custom_TrickBook;  // there is none here: dimmed, as the game has what can't be chosen
            const Moved moved{.scale = chosen ? pulse : 1.0f, .alpha = used ? 1.0f : 0.35f};
            DrawObject(state, kEntries[i].Icon, kFELayer_Icons, moved, out);
            DrawObject(state, kEntries[i].Id, kFELayer_Entries, moved, out);
            if (chosen) DrawObject(state, kEntries[i].Name, kFELayer_Entries, moved, out);
        }
        if (state.cursor != Cursor::Outfit && state.modList.empty()) {  // hideRanking
            for (size_t i = 0; i < std::size(kRankObjects); ++i) {
                const bool mine = i == kRankColumn;
                DrawObject(state, kRankObjects[i], kFELayer_Rank, {.scale = mine ? 1.5f : 1.0f, .colour = mine ? Vec3{1, 1, 0} : Vec3{1, 0, 0}}, out);
            }
        }
        for (const int id : {kMenuObject_HelpPart0, kMenuObject_HelpPart1}) DrawObject(state, id, kFELayer_HelpPanel, {}, out);
        DrawButton(state, kMenuObject_ButtonX, online::HudButton::South, {}, out);
        DrawButton(state, kMenuObject_ButtonCircle, online::HudButton::East, BackButton(), out);
        if (state.mods) DrawButton(state, kMenuObject_ButtonSquare, online::HudButton::West, ModButton(), out);
    }

    // ---- cFE3DWidget

    static void ShadowedText(hud::cHUDFont& font, float scale, int x, int y, const tARGB& colour, const unsigned short* text) {
        hud::c2DRender& shapes = hud::cHUDAppMan::TheAppMan->Shapes;
        hud::cHUDAppMan::TheAppMan->Graphics.SetDrawLayer(kFELayer_Text);
        shapes.setColour(colour.A, 0.0f, 0.0f, 0.0f);
        font.text(static_cast<float>(x + 2), static_cast<float>(y + 2), text, scale);
        shapes.setColour(colour);
        font.text(static_cast<float>(x), static_cast<float>(y), text, scale);
    }
    static void ShadowedText(hud::cHUDFont& font, float scale, int x, int y, const tARGB& colour, const char* text) {
        unsigned short wide[hud::kTextSize];
        ShadowedText(font, scale, x, y, colour, Widen(text, wide));
    }
    static const unsigned short* Widen(const char* text, unsigned short (&to)[hud::kTextSize]) {
        size_t n = 0;
        for (; text[n] && n + 1 < std::size(to); ++n) to[n] = static_cast<unsigned char>(text[n]);
        to[n] = 0;
        return to;
    }
    void Label(const char* text, int x, int y) const {
        ShadowedText(app_->Title, kRowScale, x - 5 - app_->Title.textExtent(text, 0, kRowScale), y, tARGB(1.0f, 0.8f, 0.8f, 1.0f), text);
    }
    // cFE3DTextWidget::draw
    template <typename Text>
    void TextRow(const char* label, const Text* value, hud::cHUDFont& valueFont, int x, int y) const {
        hud::cHUDFont& font = app_->Title;
        const int drop = static_cast<int>(kRowScale * 0.5f * static_cast<float>(font.MaxCharHeight - valueFont.MaxCharHeight));
        Label(label, x, y);
        ShadowedText(valueFont, kRowScale, static_cast<int>(static_cast<float>(x) + static_cast<float>(font.textExtent("<", 0, 1.0f)) * kRowScale), y + drop, tARGB(1.0f, 1.0f, 1.0f, 1.0f), value);
    }
    static void ColourRect(int x, int y, int w, int h, const tARGB& colour) {
        constexpr float kHalf = 128.0f / 255.0f;  // plain shapes are as bright as the letters here
        hud::cHUDAppMan::TheAppMan->Shapes.setColour(tARGB(colour.A, colour.R * kHalf, colour.G * kHalf, colour.B * kHalf));
        hud::cHUDAppMan::TheAppMan->Shapes.drawRect(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h));
    }
    // cFE3DSliderWidget::draw, as cFE3DStatsPopup has it
    void StatRow(const char* label, int base, int bonus, int maximum, int x, int y) const {
        const tARGB back(1.0f, 88.0f / 255.0f, 106.0f / 255.0f, 158.0f / 255.0f), dark(1.0f, 44.0f / 255.0f, 52.0f / 255.0f, 79.0f / 255.0f), orange(0.66f, 1.0f, 60.0f / 255.0f, 0.0f), yellow(0.66f, 1.0f, 1.0f, 0.0f);
        constexpr float kSegment = 4.0f, kFull = 35.0f, kLong = kSegment * 30.0f;
        constexpr int kHigh = 11;
        const float width = kLong * static_cast<float>(maximum) / kFull;
        hud::cHUDFont& font = app_->Title;
        Label(label, x, y);
        const int leftWidth = static_cast<int>(static_cast<float>(font.textExtent("<", 0, 1.0f)) * 0.8f), rightWidth = static_cast<int>(static_cast<float>(font.textExtent(">", 0, 1.0f)) * 0.8f);
        ShadowedText(font, kRowScale, x + 0x12 + static_cast<int>(kLong) + leftWidth + rightWidth, y + 1, tARGB(1.0f, 0.75f, 0.75f, 1.0f), std::format("{}/{}", base + bonus, maximum).c_str());
        app_->Graphics.SetDrawLayer(kFELayer_Text);
        x += 6 + leftWidth;
        ColourRect(x, y + 1, static_cast<int>(width + 1.0f), kHigh, back);
        for (int i = 1; i < 4; ++i) {
            ColourRect(x - i, y + 1 + i, 1, kHigh - i * 2, back);
            ColourRect(x - i, y + 1 + i, 1, kHigh - i * 2, orange);
            ColourRect(static_cast<int>(static_cast<float>(x + i) + width), y + 1 + i, 1, kHigh - i * 2, back);
        }
        for (int i = 0; i < static_cast<int>(width / kSegment); i += 2) ColourRect(static_cast<int>(static_cast<float>(x) + static_cast<float>(i) * kSegment), y + 1, 1, kHigh, dark);
        const float filled = std::max(kLong * static_cast<float>(base) / kFull - 1.0f, 0.0f);
        ColourRect(x + 1, y + 1, static_cast<int>(filled), kHigh, orange);
        ColourRect(static_cast<int>(static_cast<float>(x + 1) + filled), y + 1, static_cast<int>(std::max(kLong * static_cast<float>(bonus) / kFull, 0.0f)), kHigh, yellow);
    }

    // cFE3DCharCustScreen::drawWrappedText
    void Arrow(const char* text, float x, float y, bool right, int tick, int until) const {
        hud::cTextBlock box;
        box.setFont(&app_->Title);
        box.setRect(x, y, 14.0f, 30.0f);
        box.setScale(1.5f, 1.0f);
        unsigned short wide[hud::kTextSize];
        box.addText(Widen(text, wide));
        if (right) box.setStyle(0, 1, 1);
        box.TextColour = tick < until ? tARGB(1.0f, 1.0f, 0.0f, 0.0f) : tARGB(std::abs(std::cos(static_cast<float>(tick % 180) / 60.0f * 3.1415927f)) * 0.4f + 0.6f, 1.0f, 1.0f, 1.0f);
        box.draw();
    }

    void ModList(const State& state) const {
        const int count = static_cast<int>(state.modList.size()), shown = std::min(count, kModsShown);
        app_->Graphics.SetDrawLayer(kFELayer_Entries);
        const int top = kModY + (state.modChosen - state.modFirst) * kModLine - 1;
        for (int i = 0; i <= kModLine; ++i) {  // drawFileSelectionBar
            ColourRect(kModX, top + i, kModWidth, 1, tARGB(static_cast<float>(i) / static_cast<float>(kModLine) * 0.35f + 0.35f, 40.0f / 255.0f, 75.0f / 255.0f, 200.0f / 255.0f));
        }
        const auto arrow = [&](float y, float point) {
            constexpr float kMiddle = static_cast<float>(kModX) + static_cast<float>(kModWidth) * 0.5f;
            online::HudQuad mark{.layer = kFELayer_Entries, .shape = online::HudQuad::Shape::Triangle};
            mark.points[0] = Vec2(kMiddle - 5.0f, y), mark.points[1] = Vec2(kMiddle, point), mark.points[2] = Vec2(kMiddle + 5.0f, y);
            for (Color& c : mark.colours) c = Color(0.5f, 0.5f, 0.5f, 1.0f);
            app_->Graphics.Quads.push_back(mark);
        };
        const float under = static_cast<float>(kModY + shown * kModLine + 3);
        if (state.modFirst > 0) arrow(static_cast<float>(kModY - 5), static_cast<float>(kModY - 11));
        if (state.modFirst + shown < count) arrow(under, under + 6.0f);
        app_->Graphics.SetDrawLayer(kFELayer_Text);
        for (int i = state.modFirst; i < state.modFirst + shown; ++i) {
            hud::cTextBlock line;
            line.setFont(&app_->Menu);
            unsigned short wide[hud::kTextSize];
            for (float scale = 1.0f;; scale -= 0.05f) {  // long names are drawn smaller
                line.clearText();
                line.setRect(static_cast<float>(kModX + 6), static_cast<float>(kModY + (i - state.modFirst) * kModLine), 1000.0f, static_cast<float>(kModLine));
                line.setScale(scale, 1.0f);
                line.addText(Widen(state.modList[static_cast<size_t>(i)].c_str(), wide));
                if (line.getWidth() <= kModWidth - 12 || scale < 0.4f) break;
            }
            const float bright = i == state.modChosen ? 1.0f : 0.7f;
            line.TextColour = tARGB(1.0f, bright, bright, bright);
            line.draw();
        }
    }

    void DrawTexts(const State& state, std::vector<online::HudQuad>& out) const {
        app_->enter();
        app_->Margin = 0.0f;  // these have 0 in the middle
        app_->Graphics.Quads.clear();
        const RiderFacts::Board& board = state.board;
        const unsigned short* const rank = hud::appText(kText_RankNewbie);
        if (!state.modList.empty()) {
            ModList(state);
        } else if (state.cursor == Cursor::Outfit) {  // cFE3DRiderDetailsPopup
            constexpr int kX = 0x32, kY = -0x32;
            TextRow("NAME:", rider_.name.c_str(), app_->Title, kX, kY);
            TextRow("RANKING:", rank, app_->Menu, kX, kY + kSpacing);
            TextRow("BLOODTYPE:", kBloodTypeNames[std::clamp(rider_.blood, 0, 7)], app_->Title, kX, kY + 2 * kSpacing);
            TextRow("RIDING STYLE:", kRidingStyleNames[std::clamp<int>(board.kind, 0, 2)], app_->Title, kX, kY + 3 * kSpacing);
        } else {
            constexpr const char* kStatNames[kStats] = {"EDGING", "SPEED", "STABILITY", "TRICKS"};
            for (int i = 0; i < kStats; ++i) {
                const size_t k = static_cast<size_t>(i);
                const int bonus = static_cast<int>(static_cast<float>(board.more[k]) * 0.0600000024f);  // cGameData::fillStats
                StatRow(kStatNames[k], rider_.Has(k, state.abilities), bonus, rider_.stats[k] + bonus, 0, -0x28 + kSpacing * (i + 1));
            }
            TextRow("RANKING", rank, app_->Menu, 0x2D, -0x3A);
            // cFE3DRiderScreen's mark over the rank
            const float x = static_cast<float>(kRankColumn) * 8.8f - 17.0f;
            online::HudQuad mark{.layer = kFELayer_Text, .shape = online::HudQuad::Shape::Triangle};
            mark.points[0] = Vec2(x - 3.5f, -83.0f), mark.points[1] = Vec2(x, -79.0f), mark.points[2] = Vec2(x + 3.5f, -83.0f);
            for (Color& c : mark.colours) c = Color(0.5f, 0.5f, 0.5f, 1.0f);
            app_->Graphics.Quads.push_back(mark);
        }

        app_->Graphics.SetDrawLayer(kFELayer_HelpPanel);
        if (state.choosing && state.cursor == Cursor::Outfit) {
            const float shift = arrows_ * 0.5f;
            Arrow("<", -188.0f - shift, 0.0f, true, state.tick, state.leftUntil);
            Arrow(">", shift - 188.0f, 0.0f, false, state.tick, state.rightUntil);
        } else if (state.choosing) {
            Arrow("<", -146.0f, -45.0f, true, state.tick, state.leftUntil);
            Arrow(">", -55.0f, -45.0f, false, state.tick, state.rightUntil);
        }
        ShadowedText(app_->Title, 0.8f, -0x2D - 5, 0x76, tARGB(1.0f, 0.8f, 0.8f, 1.0f), board.name.c_str());

        // cFE3DScreen's help, under the scene and beside the buttons
        app_->Graphics.SetDrawLayer(kFELayer_Help);
        const int help = state.cursor == Cursor::Accept ? kFEHelp_AcceptCharacter
                         : state.cursor == Cursor::Outfit ? (state.choosing ? kFEHelp_RotateCharacter : kFEHelp_ModifyOutfit)
                                                          : (state.choosing ? kFEHelp_RotateBoard : kFEHelp_ModifyBoard);
        hud::cTextBlock under;
        under.setFont(&app_->Menu);
        under.setRect(-211.0f, 170.0f, 344.0f, 40.0f);
        under.setScale(0.8f, 0.65f);
        under.addText(hud::appText(help));
        under.drawCentred();
        for (const auto& [text, y] : {std::pair{kFEPrompt_Select, 164.0f}, std::pair{kFEPrompt_Previous, 181.0f}}) {
            hud::cTextBlock box;
            box.setFont(&app_->Menu);
            box.setRect(0.0f, y, 227.0f, 20.0f);
            box.setScale(1.0f, 1.0f);
            box.setStyle(0, 1, 1);
            box.addText(hud::appText(text));
            box.draw();
        }
        if (state.mods) {
            hud::cTextBlock box;
            box.setFont(&app_->Menu);
            box.setRect(0.0f, 198.0f, 227.0f, 20.0f);
            box.setScale(1.0f, 1.0f);
            box.setStyle(0, 1, 1);
            unsigned short wide[hud::kTextSize];
            box.addText(Widen(state.cursor == Cursor::Board ? "More Boards" : "Mod Outfits", wide));
            box.draw();
        }

        const auto place = [&](Vec2 at) { return Vec2(at.x * kAcross + state.width * 0.5f, (at.y + 224.0f) * kDown); };
        for (online::HudQuad& q : app_->Graphics.Quads) {
            if (q.shape == online::HudQuad::Shape::Picture) {
                q.at = place(q.at), q.size = Vec2(q.size.x * kAcross, q.size.y * kDown);
            } else {
                for (Vec2& p : q.points) p = place(p);
            }
            out.push_back(q);
        }
        app_->Graphics.Quads.clear();
    }

    static constexpr size_t kRankColumn = 0;  // a new player's: there is no circuit here
    static constexpr float kRowScale = 0.8f;
    static constexpr int kSpacing = 0xF;

    RiderFacts rider_;
    float arrows_;
    std::vector<Image> pictures_;
    ea::Letters menuFont_, localeFont_;
    std::map<int, MenuThing> things_;
    std::unique_ptr<hud::cHUDAppMan> app_;
};

}  // namespace

std::unique_ptr<CharCustScreen> MakeCharCustScreen(const std::string& filesDir, const RiderFacts& rider, float arrows, std::string* error) {
    if (rider.boards.empty()) return nullptr;
    auto screen = std::make_unique<CharCust>(filesDir, rider, arrows);
    if (!screen->Load(filesDir, error)) return nullptr;
    return screen;
}

}  // namespace ssx::online::ssx1
