// The courses that mods bring (ps2/mod_courses.h).
#include "ps2/mod_courses.h"

#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "common.h"
#include "main/gamedata.h"

#include "../../../common/port/mod_files.h"
#include "../../../common/port/mod_outfits.h"
#include "core/log.h"
#include "core/open_file.h"
#include "game/port_game.h"
#include "vfs/game_files.h"

namespace {

constexpr char kFilm[] = "mod course ";

struct Course {
    int file = 0; // in the list of the files
    int venue = 0;
    const port::ModCourse* mod = nullptr;
};

// By name, as on the wheel.
const std::vector<Course>& courses()
{
    static const std::vector<Course> all = [] {
        std::vector<Course> found;
        const std::vector<port::ModCourse>& mods = port::game_files().courses();
        for (size_t i = 0; i < mods.size(); i++) {
            for (int venue = 0; venue < kVenueFe; venue++) {
                const std::string archive = std::string("data/models/") + gVenueRecords[venue].ModelFile + ".big";
                if (port::GameFiles::normalise(archive.c_str()) == mods[i].archive) {
                    found.push_back({ (int)i, venue, &mods[i] });
                    break;
                }
            }
        }
        std::stable_sort(found.begin(), found.end(), [](const Course& a, const Course& b) { return port::name_before(a.mod->name, b.mod->name); });
        return found;
    }();
    return all;
}

const Course* course(int index) { return index >= 0 && (size_t)index < courses().size() ? &courses()[(size_t)index] : nullptr; }

bool g_wheel = false;
int g_front = 0;
int g_next = -1, g_ridden = -1;
bool g_chosen = false; // g_next is, and its race hasn't started

const unsigned short* name_of(int index, const unsigned short* own);

// --- the records, by the mods' ids: "<list> <place> <value> <rider> <name>" under each -------------------------------

std::string records_path() { return std::string(port::save_directory()) + "mod_courses.txt"; }

std::map<std::string, std::vector<std::string>>& kept()
{
    static std::map<std::string, std::vector<std::string>> all = [] {
        std::map<std::string, std::vector<std::string>> read;
        FILE* f = port::open_file(records_path(), "rb");
        if (!f) return read;
        std::vector<std::string>* of = nullptr;
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\r\n")] = 0;
            if (strncmp(line, "course ", 7) == 0) of = &read[line + 7];
            else if (of && line[0]) of->push_back(line);
        }
        fclose(f);
        return read;
    }();
    return all;
}

tRecordTable* table_of(tCourseRecords& records, int list)
{
    return list == kRecordList_Race ? &records.Race : list == kRecordList_Showoff ? &records.Showoff : list == kRecordList_TimedRace ? &records.TimedRace : nullptr;
}

constexpr int kLists[] = { kRecordList_Race, kRecordList_Showoff, kRecordList_TimedRace };

tCourseRecords g_records;

void read_records()
{
    // Nobody has been there yet. A time to beat has to be one that can be.
    constexpr int kNoTime = 59999; // 9:59.99
    memset(&g_records, 0, sizeof(g_records));
    for (const int list : kLists) {
        tRecordTable& t = *table_of(g_records, list);
        t.HighestIsBest = list == kRecordList_Showoff;
        t.AreTimes = list != kRecordList_Showoff;
        t.Count = list == kRecordList_TimedRace ? 1 : 5;
        for (tRecordEntry& e : t.Entries) {
            e.Value = t.AreTimes ? kNoTime : 0;
            strcpy(e.Name, "---");
        }
    }
    for (const std::string& line : kept()[course(g_ridden)->mod->id]) {
        int list = 0, place = 0, value = 0, rider = 0, length = 0;
        if (sscanf(line.c_str(), "%d %d %d %d %n", &list, &place, &value, &rider, &length) != 4 || length == 0) continue;
        tRecordTable* const t = table_of(g_records, list);
        if (!t || place < 0 || place >= t->Count || rider < 0 || rider >= RIDER_COUNT || value < 0) continue;
        tRecordEntry& e = t->Entries[place];
        e.Value = value;
        e.Rider = rider;
        snprintf(e.Name, sizeof(e.Name), "%s", line.c_str() + length);
    }
}

} // namespace

int port_course_count() { return (int)courses().size(); }
const char* port_course_name(int index) { return course(index) ? course(index)->mod->name.c_str() : ""; }
const char* port_course_about(int index) { return course(index) ? course(index)->mod->about.c_str() : ""; }
int port_course_venue(int index) { return course(index) ? course(index)->venue : kVenueGaribaldi; }

bool port_course_wheel() { return g_wheel; }
void port_show_course_wheel(bool shown) { g_wheel = shown && port_course_count() > 0; }
int port_front_course() { return g_front; }
void port_turn_course_wheel(int by)
{
    const int count = port_course_count();
    if (count > 0) g_front = ((g_front + by) % count + count) % count;
}

const char* port_course_film(int beside)
{
    static char name[32];
    const int count = port_course_count();
    if (!g_wheel || (beside != 0 && count < 2)) return nullptr;
    snprintf(name, sizeof(name), "%s%d", kFilm, ((g_front + beside) % count + count) % count);
    return name;
}

bool port_course_film_shown(const char* film, int& venue)
{
    const Course* const c = course(atoi(film + sizeof(kFilm) - 1));
    venue = c ? c->venue : kVenueGaribaldi;
    return c && c->mod->screen != 0;
}

bool port_is_course_film(const char* path) { return strncmp(path, kFilm, sizeof(kFilm) - 1) == 0; }

void port_course_picture(const char* film, void* pixels)
{
    const Course* const c = course(atoi(film + sizeof(kFilm) - 1));
    if (c && c->mod->screen) port::write_picture_mark(static_cast<uint8_t*>(pixels), c->mod->screen);
}

void port_course_banner(void* pixels)
{
    const Course* const c = course(port_loading_course());
    if (c && c->mod->banner) port::write_picture_mark(static_cast<uint8_t*>(pixels), c->mod->banner);
}

void port_race_on_course(int index)
{
    g_next = index;
    g_chosen = true;
}

void port_start_race()
{
    const Course* const c = course(g_next);
    g_ridden = c ? g_next : -1;
    g_next = -1;
    g_chosen = false;
    port::game_files().ride_course(c ? c->file : -1);
    if (c) {
        PORT_LOGI("mods: riding %s (%s)", c->mod->name.c_str(), c->mod->id.c_str());
        read_records();
    }
}

int port_ridden_course() { return g_ridden; }

int port_loading_course() { return g_chosen ? g_next : g_ridden; }
const unsigned short* port_ridden_course_name(const unsigned short* own) { return name_of(g_ridden, own); }
const unsigned short* port_loading_course_name(const unsigned short* own) { return name_of(port_loading_course(), own); }

namespace {

const unsigned short* widened(const char* text)
{
    static unsigned short wide[30]; // as many as the game's screens have room for
    size_t n = 0;
    for (; *text && n + 1 < sizeof(wide) / sizeof(wide[0]); text++) wide[n++] = (unsigned char)*text;
    wide[n] = 0;
    return wide;
}

const unsigned short* name_of(int index, const unsigned short* own)
{
    const Course* const c = course(index);
    return c ? widened(c->mod->name.c_str()) : own;
}

const char* detail_of(int index, const char* what)
{
    const Course* const c = course(index);
    return c ? c->mod->own(what) : nullptr;
}

// Where the mod's own file for one of the game's is, or null.
const std::string* swap_of(const char* path)
{
    const Course* const c = course(g_ridden);
    if (!c) return nullptr;
    const std::string key = port::GameFiles::normalise(path);
    for (const auto& [game, own] : c->mod->swaps) {
        if (game == key) return &own;
    }
    return nullptr;
}

} // namespace

const unsigned short* port_loading_course_text(const char* what, const unsigned short* own)
{
    const char* const text = detail_of(port_loading_course(), what);
    return text ? widened(text) : own;
}

bool port_loading_course_marker(float& across, float& down)
{
    if (const char* const at = detail_of(port_loading_course(), "marker")) return sscanf(at, "%f %f", &across, &down) == 2;
    const char* const of = detail_of(port_loading_course(), "marker_of");
    for (int venue = 0; of && venue < kVenueFe; venue++) {
        const std::string archive = std::string("data/models/") + gVenueRecords[venue].ModelFile + ".big";
        if (port::GameFiles::normalise(archive.c_str()) != of) continue;
        across = gGameData.getMapX(venue);
        down = gGameData.getMapY(venue);
        return true;
    }
    return false;
}

void port_ridden_course_void(float& red, float& green, float& blue)
{
    int rgb[3];
    const char* const colour = detail_of(g_ridden, "void");
    if (!colour || sscanf(colour, "%d %d %d", &rgb[0], &rgb[1], &rgb[2]) != 3) return;
    red = rgb[0] / 255.0f;
    green = rgb[1] / 255.0f;
    blue = rgb[2] / 255.0f;
}

int port_ridden_course_showoff_time(int own)
{
    const char* const time = detail_of(g_ridden, "showoff_time");
    return time && atoi(time) > 0 ? atoi(time) : own;
}

bool port_ridden_course_medals(int points[3])
{
    const char* const medals = detail_of(g_ridden, "showoff_medals");
    return medals && sscanf(medals, "%d %d %d", &points[0], &points[1], &points[2]) == 3;
}

const char* port_ridden_course_bank(const char* path)
{
    // Without the '|' the game looks among the files before it looks in its archives, where the mod's isn't.
    if (*path != '|' || !swap_of(path + 1)) return path;
    PORT_LOGI("mods: the sound bank %s is the mod's own", path + 1);
    return path + 1;
}

int port_ridden_course_bank_size(int own)
{
    const Course* const c = course(g_ridden);
    for (size_t i = 0; c && i < c->mod->swaps.size(); i++) {
        const std::string& game = c->mod->swaps[i].first;
        const port::GameFile* const file = game.size() > 4 && game.compare(game.size() - 4, 4, ".bnk") == 0 ? port::game_files().find(game.c_str()) : nullptr;
        if (file && (int)file->size > own) own = (int)file->size;
    }
    return own;
}

bool port_ridden_course_camera() { return swap_of("data/camera/base.cml") != nullptr; }

tCourseRecords* port_course_records() { return g_ridden >= 0 ? &g_records : nullptr; }

void port_keep_course_records()
{
    const Course* const c = course(g_ridden);
    if (!c) return;
    std::vector<std::string>& lines = kept()[c->mod->id];
    lines.clear();
    for (const int list : kLists) {
        const tRecordTable& t = *table_of(g_records, list);
        for (int place = 0; place < t.Count; place++) {
            const tRecordEntry& e = t.Entries[place];
            char line[128];
            snprintf(line, sizeof(line), "%d %d %d %d %s", list, place, e.Value, e.Rider, e.Name);
            lines.push_back(line);
        }
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(port::save_directory()), ec);
    FILE* const f = port::open_file(records_path(), "wb");
    if (!f) return;
    for (const auto& [id, all] : kept()) {
        if (all.empty()) continue;
        fprintf(f, "course %s\n", id.c_str());
        for (const std::string& line : all) fprintf(f, "%s\n", line.c_str());
    }
    fclose(f);
}
