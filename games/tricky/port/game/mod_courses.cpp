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

const unsigned short* name_of(int index, const unsigned short* own)
{
    const Course* const c = course(index);
    if (!c) return own;
    static unsigned short name[30]; // as many as the game's screens have room for
    size_t n = 0;
    for (const char letter : c->mod->name) {
        if (n + 1 < sizeof(name) / sizeof(name[0])) name[n++] = (unsigned char)letter;
    }
    name[n] = 0;
    return name;
}

} // namespace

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
