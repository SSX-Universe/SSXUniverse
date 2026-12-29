// Races with more riders than the PS2's six (Settings > Games > Race riders). Everything the game keeps per rider is
// sized by this. What it saves of a race with up to six riders stays as on the PS2, so older replays still load.
#ifndef PS2_RIDERS_H
#define PS2_RIDERS_H

// One number for all: the most riders there can be.
#define PORT_MAX_RIDERS 128
// The PS2's most: what circuits, knockdowns and demos still have, and what a replay's saved structures have room for.
#define PORT_PS2_RIDERS 6

// What riders past the sixth add to one of the game's arrays that a replay saves as it lies in memory: the array keeps
// its six, and these stand outside what is saved, which gets them only when a race has that many riders.
template <class T>
struct tPortMoreRiders {
    T Items[PORT_MAX_RIDERS - PORT_PS2_RIDERS];
    // Both parts as one array, by the rider's index.
    T& at(T* first, int index) { return index < PORT_PS2_RIDERS ? first[index] : Items[index - PORT_PS2_RIDERS]; }
    template <class tFrame>
    void write(tFrame* frame, int riders)
    {
        if (riders > PORT_PS2_RIDERS) {
            frame->write(reinterpret_cast<const char*>(Items), (riders - PORT_PS2_RIDERS) * static_cast<int>(sizeof(T)));
        }
    }
    template <class tFrame>
    void read(tFrame* frame, int riders)
    {
        if (riders > PORT_PS2_RIDERS) {
            frame->read(reinterpret_cast<char*>(Items), (riders - PORT_PS2_RIDERS) * static_cast<int>(sizeof(T)));
        }
    }
};

// Such an array where all of the game's code should see one: First is the saved part.
template <class T>
struct tPortRiderArray {
    T* First;
    tPortMoreRiders<T> More;
    T& operator[](int index) { return More.at(First, index); }
    void clear()
    {
        for (int i = 0; i < PORT_MAX_RIDERS; i++) More.at(First, i) = T();
    }
};

// Which row down the hill a rider starts in, and which of the six start places in it (game/riders.cpp).
inline int port_start_row(int index) { return index / PORT_PS2_RIDERS; }

// How places past the ninth are shown (game/riders.cpp).
int port_place_text(int place);  // the text after a place's number, from 1 on: st, nd, rd or th
int port_result_rows();          // how many of the riders a race's results list: six at most
int port_result_place(int row);  // the place, from 0 on, that a row shows: the first ones and always the players'

// The start of a saved replay's file (game/riders.cpp): the race's roster as the PS2 has it, with room for six riders, and
// only for more than that a second part with everybody. Then comes the replay itself. Sizes are in bytes.
class tRaceRoster;
int port_saved_roster_size();                           // the first part's
int port_saved_riders_size(const void* file);           // the second part's, by the first; 0 for up to six riders
int port_saved_file_size(const void* file);             // the whole file's, once both parts are there
char* port_save_roster(const tRaceRoster& roster, int replaySize, int* size); // both, to be written before replaySize more
bool port_check_saved_roster(const void* file);         // whether the first part is whole
bool port_check_saved_riders(const void* file);         // and the second
void port_load_roster(tRaceRoster* roster, const void* file);

#endif
