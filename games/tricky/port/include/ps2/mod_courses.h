// The courses that mods bring beside the game's own (games/common/port/mod_files.h), for the game's code: Select Venue has a
// wheel of its own for them, and a race on one reads its files in place of those of the game's course that it is made from.
// That one's medals, records and what it opens are left alone: a mod's course has records of its own.
#ifndef PS2_MOD_COURSES_H
#define PS2_MOD_COURSES_H

class tCourseRecords;

// How many there are, and the name, what is said about and the game's course (a tVenue) of each, from 0.
int port_course_count();
const char* port_course_name(int course);
const char* port_course_about(int course);
int port_course_venue(int course);

// Whether Select Venue shows the wheel of the mods' courses, and which one is in front on it. Kept from race to race.
bool port_course_wheel();
void port_show_course_wheel(bool shown);
int port_front_course();
void port_turn_course_wheel(int by);

// The picture of the one in front (0) or beside it (-1, 1), as the name of a film that the screens of the wheel can play, or null
// while the game's own wheel is shown, and beside the only one; and for what plays films: whether that is one, and then the picture's pixels.
const char* port_course_film(int beside);
bool port_is_course_film(const char* path);
void port_course_picture(const char* film, void* pixels);
// The same for the picture of the course on the loading screen, if one of the mods' is ridden.
void port_course_banner(void* pixels);

// Has the next race on a mod's course, or on the game's own with -1, and starts that race. One that nothing was chosen for is on
// the game's own.
void port_race_on_course(int course);
void port_start_race();
// The one that is ridden, -1 for one of the game's own.
int port_ridden_course();
// What to call the course that is ridden: `own`, or the mod's name.
const unsigned short* port_ridden_course_name(const unsigned short* own);
// The same for a loading screen, which can be up before its race starts, while the last one is still there.
int port_loading_course();
const unsigned short* port_loading_course_name(const unsigned short* own);

// The records of the mod's course that is ridden, or null on the game's own; and keeping what a race changed in them.
tCourseRecords* port_course_records();
void port_keep_course_records();

#endif
