// Races with more than the PS2's six riders (ps2/riders.h): how places are shown, and how a saved replay keeps who rode.
#include "common.h"

#include "ai/boarder.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"
#include "bx/appman.h"
#include "main/gamedata.h"
#include "main/textids.h"
#include "realmem.h"

#include "core/log.h"
#include "core/sys_alloc.h"
#include "ps2/riders.h"

#include <cstddef>
#include <cstring>

namespace {

// The PS2's roster is today's with six entries, each with six opinions; the rest is the same.
constexpr int kEntryBefore = offsetof(tRosterEntry, Opinions);
constexpr int kEntryOpinions = PORT_PS2_RIDERS * sizeof(tOpinion);
constexpr int kEntryAfter = sizeof(tRosterEntry) - offsetof(tRosterEntry, Rider);
constexpr int kSavedEntry = kEntryBefore + kEntryOpinions + kEntryAfter;
constexpr int kRosterEntries = offsetof(tRaceRoster, Entries);
constexpr int kRosterAfter = sizeof(tRaceRoster) - offsetof(tRaceRoster, Course);
constexpr int kSavedCourse = kRosterEntries + PORT_PS2_RIDERS * kSavedEntry;
constexpr int kSavedRoster = kSavedCourse + kRosterAfter;
constexpr int kSavedChecksum = kSavedCourse + offsetof(tRaceRoster, Checksum) - offsetof(tRaceRoster, Course);

// The second part, only there for more than six riders.
struct SavedRiders {
    int size;     // the file's, all of it
    int checksum; // of roster
    tRaceRoster roster;
};

// No replay comes near this; a damaged file must not ask for all the memory there is.
constexpr int kLargestFile = 256 << 20;

void copy_entry(char* to, const tRosterEntry& entry)
{
    const char* from = reinterpret_cast<const char*>(&entry);
    memcpy(to, from, kEntryBefore + kEntryOpinions);
    memcpy(to + kEntryBefore + kEntryOpinions, from + offsetof(tRosterEntry, Rider), kEntryAfter);
}

void copy_entry(tRosterEntry& entry, const char* from)
{
    char* to = reinterpret_cast<char*>(&entry);
    memcpy(to, from, kEntryBefore + kEntryOpinions);
    memcpy(to + offsetof(tRosterEntry, Rider), from + kEntryBefore + kEntryOpinions, kEntryAfter);
}

int count_of(const void* file)
{
    int count;
    memcpy(&count, file, sizeof(count));
    return count;
}

// The second part has no alignment of its own in the file.
SavedRiders& riders_of(const void* file)
{
    static port::sys_vector<SavedRiders> riders(1);
    memcpy(static_cast<void*>(&riders[0]), static_cast<const char*>(file) + kSavedRoster, sizeof(SavedRiders));
    return riders[0];
}

} // namespace

int port_place_text(int place)
{
    // Only English goes on with 21st, 22nd and 23rd.
    const int language = gGameData.Options.Settings.Language;
    const bool english = language != kLanguageFrench && language != kLanguageGerman;
    const int digit = place > 3 && (!english || (place / 10) % 10 == 1) ? 0 : place % 10;
    return digit == 1 ? kOvFirst : digit == 2 ? kOvSecond : digit == 3 ? kOvThird : kOvFourth;
}

int port_result_rows()
{
    const int count = gGameData.Roster.Count;
    return count < PORT_PS2_RIDERS ? count : PORT_PS2_RIDERS;
}

int port_result_place(int row)
{
    const tRaceRoster& roster = gGameData.Roster;
    if (roster.Count <= PORT_PS2_RIDERS) return row;
    int players = 0; // that still need a row
    for (int i = 0; i < roster.Count; i++) players += roster.Entries[gGameData.Results.Order[i]].SlotId >= 0;
    // Down the places: a row for each while there are more rows left than players further down.
    int left = PORT_PS2_RIDERS;
    for (int i = 0; i < roster.Count; i++) {
        const bool player = roster.Entries[gGameData.Results.Order[i]].SlotId >= 0;
        if (!player && left <= players) continue;
        if (player) players--;
        left--;
        if (row-- == 0) return i;
    }
    return row;
}

int port_saved_roster_size()
{
    return kSavedRoster;
}

int port_saved_riders_size(const void* file)
{
    return count_of(file) > PORT_PS2_RIDERS ? (int)sizeof(SavedRiders) : 0;
}

int port_saved_file_size(const void* file)
{
    return riders_of(file).size;
}

char* port_save_roster(const tRaceRoster& roster, int replaySize, int* size)
{
    static port::sys_vector<char> file;
    const bool more = roster.Count > PORT_PS2_RIDERS;
    file.assign(kSavedRoster + (more ? sizeof(SavedRiders) : 0), 0);
    char* to = file.data();
    memcpy(to, &roster, kRosterEntries);
    for (int i = 0; i < PORT_PS2_RIDERS; i++) copy_entry(to + kRosterEntries + i * kSavedEntry, roster.Entries[i]);
    memcpy(to + kSavedCourse, &roster.Course, kRosterAfter);
    memset(to + kSavedChecksum, 0, sizeof(int)); // counts as 0 in the sum
    const int checksum = MEM_checksum(to, kSavedRoster);
    memcpy(to + kSavedChecksum, &checksum, sizeof(checksum));
    if (more) {
        const int fileSize = (int)file.size() + replaySize;
        const int sum = MEM_checksum(const_cast<tRaceRoster*>(&roster), sizeof(roster));
        char* second = to + kSavedRoster;
        memcpy(second + offsetof(SavedRiders, size), &fileSize, sizeof(fileSize));
        memcpy(second + offsetof(SavedRiders, checksum), &sum, sizeof(sum));
        memcpy(second + offsetof(SavedRiders, roster), &roster, sizeof(roster));
        PORT_LOGI("the replay's file has %d riders and takes %d bytes", roster.Count, fileSize);
    }
    *size = (int)file.size();
    return to;
}

bool port_check_saved_roster(const void* file)
{
    port::sys_vector<char> copy(static_cast<const char*>(file), static_cast<const char*>(file) + kSavedRoster);
    int checksum;
    memcpy(&checksum, &copy[kSavedChecksum], sizeof(checksum));
    memset(&copy[kSavedChecksum], 0, sizeof(int));
    const int count = count_of(file);
    return MEM_checksum(copy.data(), kSavedRoster) == checksum && count > 0 && count <= PORT_MAX_RIDERS;
}

bool port_check_saved_riders(const void* file)
{
    SavedRiders& riders = riders_of(file);
    return riders.roster.Count == count_of(file) && riders.size >= kReplayFileSize && riders.size <= kLargestFile &&
           MEM_checksum(&riders.roster, sizeof(riders.roster)) == riders.checksum;
}

void port_load_roster(tRaceRoster* roster, const void* file)
{
    if (port_saved_riders_size(file)) {
        memcpy(static_cast<void*>(roster), &riders_of(file).roster, sizeof(*roster));
        return;
    }
    const char* from = static_cast<const char*>(file);
    memcpy(static_cast<void*>(roster), from, kRosterEntries);
    for (int i = 0; i < PORT_PS2_RIDERS; i++) copy_entry(roster->Entries[i], from + kRosterEntries + i * kSavedEntry);
    memcpy(&roster->Course, from + kSavedCourse, kRosterAfter);
}

namespace {

// A row of the start on the way down: its middle and which way it faces there.
struct StartRow {
    t4Vector middle;
    float heading;

    StartRow(const cPath& path, float along) : middle(path.getPathPos(along, 0))
    {
        const t4Vector to = const_cast<cPath&>(path).getPathHeading(along);
        heading = EA::Math::fATan2(to.Vector.Y, to.Vector.X);
    }

    // The ground as far to the left of the middle as given; false where there is none near the way or something in between.
    bool ground(float left, t4Vector* on) const
    {
        t4Vector above = middle;
        above.Vector.X -= left * fSin(heading);
        above.Vector.Y += left * fCos(heading);
        t4Vector below = above;
        below.Vector.Z -= 1000.0f;
        above.Vector.Z += 500.0f;
        tIntersectInfo hit;
        tIntHint hint;
        hint.Clear();
        cWorldLine down(above, below, 0.0f, kIntPrecision_High);
        if (!(terrainIntersect(&gCourseData, &down, &hit, &hint) > 0.0f)) return false;
        *on = hit.Ipos;
        t4Vector here = middle, there = *on;
        here.Vector.Z = there.Vector.Z += 100.0f;
        tIntersectInfo wall;
        cWorldLine across(here, there, 0.0f, kIntPrecision_High);
        return left == 0.0f || staticObjectIntersect(&gCourseData, &across, &wall) < 0.0f;
    }

    // How far to the left of the middle the whole row of six fits, as near as it can be to where the gate's is.
    bool centre(float left, float* where) const
    {
        for (float share = 1.0f; share >= 0.0f; share -= 0.25f) {
            t4Vector on;
            int place = 0;
            while (place < PORT_PS2_RIDERS && ground(left * share + besideCentre(place), &on)) place++;
            if (place == PORT_PS2_RIDERS) {
                *where = left * share;
                return true;
            }
        }
        return false;
    }

    // The places of a row are as far apart as most courses' gates.
    static float besideCentre(int place) { return (place - 0.5f * (PORT_PS2_RIDERS - 1)) * 140.0f; }
};

} // namespace

// Riders past the sixth start in rows of six down the hill, three metres apart, in the same order as in the gate. Where the
// course has a drop or is too narrow there is no row, and the next one is behind that.
void cBoarder::portStartFurtherDown(t4Vector* position, float* angle)
{
    const int row = port_start_row(AIIndex);
    if (row == 0) return;
    const bool last = AIIndex + 1 == gGameData.Roster.Count;
    t4Vector nearest;
    float away;
    TrackPath->intersectPath(*position, &nearest, &away);
    if (away > 1500.0f) {
        // Some courses (Tokyo Megaplex, Alaska) have their line further down only: there each place has the way that starts at it.
        // Those ways run together, so neighbours stand half a row apart.
        t4Vector on;
        float along = AIIndex % 2 ? 150.0f : 0.0f;
        const float end = ps2_min(AIPath->getLength(), 50000.0f);
        for (int rows = 0; rows < row && along < end;) {
            along += 300.0f;
            rows += StartRow(*AIPath, along).ground(0.0f, &on);
        }
        const StartRow start(*AIPath, along);
        *position = start.middle;
        *angle = start.heading;
        start.ground(0.0f, position);
        if (last) PORT_LOGI("%d riders: the last one starts %.0f m down the course", AIIndex + 1, along / 100.0f);
        return;
    }
    // The gate's middle, and how many of its places are to the right of this one.
    t4Vector middle(0.0f, 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < PORT_PS2_RIDERS; i++) middle += t4Vector(gPaths.getStartPath(i)->Start, 1.0f) / static_cast<float>(PORT_PS2_RIDERS);
    const float gateAlong = TrackPath->intersectPath(middle, &nearest, &away);
    const StartRow gate(*TrackPath, gateAlong);
    const auto toLeft = [&gate](const t4Vector& of) {
        return (of.Vector.Y - gate.middle.Vector.Y) * fCos(gate.heading) - (of.Vector.X - gate.middle.Vector.X) * fSin(gate.heading);
    };
    const int mine = AIIndex % PORT_PS2_RIDERS;
    const float myLeft = toLeft(t4Vector(gPaths.getStartPath(mine)->Start, 1.0f));
    int place = 0;
    for (int i = 0; i < PORT_PS2_RIDERS; i++) {
        const float left = toLeft(t4Vector(gPaths.getStartPath(i)->Start, 1.0f));
        place += left < myLeft || (left == myLeft && i < mine);
    }
    float along = gateAlong, centre = 0.0f;
    const float end = ps2_min(TrackPath->getLength(), gateAlong + 50000.0f);
    for (int rows = 0; rows < row && along < end;) {
        along += 300.0f;
        rows += StartRow(*TrackPath, along).centre(toLeft(middle), &centre);
    }
    const StartRow start(*TrackPath, along);
    *angle = start.heading;
    *position = start.middle;
    start.ground(centre + StartRow::besideCentre(place), position);
    if (last) PORT_LOGI("%d riders: the last row starts %.0f m down the course", AIIndex + 1, (along - gateAlong) / 100.0f);
}
