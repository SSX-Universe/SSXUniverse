// Races with more riders than the PS2's six (Settings > Games > Race riders, SSX 3's games/ssx3/port/include/ps2/riders.h).
// Everything the game keeps per rider is sized by PORT_MAX_RIDERS. What lies in a layout that a saved replay or the game's
// table has to keep, still has its six there and the others in a place of their own: PortRiderList for what there is one of,
// a second array beside it for what each rider or object has.
#pragma once

#define PORT_MAX_RIDERS 128
#define PORT_FIRST_RIDERS 6 // what the PS2's layouts have room for

#ifdef __cplusplus
// How many of a race's riders there is room for where only the PS2's six fit.
inline int portFirstRiders(int riders) { return riders < PORT_FIRST_RIDERS ? riders : PORT_FIRST_RIDERS; }

// An array of the six riders in the game's table, by any rider's index. There may only be one with each number.
template <class T, int number>
struct PortRiderList {
    T First[PORT_FIRST_RIDERS];
    static inline T More[PORT_MAX_RIDERS - PORT_FIRST_RIDERS];

    T& operator[](int rider) { return rider < PORT_FIRST_RIDERS ? First[rider] : More[rider - PORT_FIRST_RIDERS]; }
    const T& operator[](int rider) const { return rider < PORT_FIRST_RIDERS ? First[rider] : More[rider - PORT_FIRST_RIDERS]; }
};
#endif
