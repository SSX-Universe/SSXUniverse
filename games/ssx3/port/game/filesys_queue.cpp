// The realcore file system's operation queue: the native replacement of realcore/file/ps2/filesys.cpp (left out
// of the build). Same API and semantics as the PS2 code that hlsfile, hlafile, syncfile, stream and bigfile are
// written against: operation handles (slot, type and use count in an int), statuses (0 pending, 1 done, -2 failed,
// -1 cancelled, -3 not a live operation), completion callbacks, priorities (lowest value first, FIFO among equals),
// the priority limit FILESYS_atomic raises, and the added big files ("big|member", "|member", and plain names
// looked for in every added big file when the open's mode has bit 0).
//
// An added big file can also be a folder of the disc with the big file's members in it (x.big is the folder x, see
// port/vfs/game_files.h). It has no header, and its members are files of their own, which keep the big file they belong to in
// g_folder_members. Such a big file can be added, asked for and removed, but not opened and read as a file.
//
// Threading and callback context.
// On the PS2 an operation started as soon as it was queued and nothing else was running: opens, closes and
// existence checks finished inside the FILESYS_* call, and disc reads finished on the CD reader thread, which ran
// the callback and started the next operation. Here every queued operation is run by a *pump*, on a game thread:
//   - FILESYS_waitop pumps until its operation is done (any thread; the main thread also runs the sync tasks
//     while it waits, as before);
//   - a sync task added at FILESYS_init pumps for up to kSyncTaskBudget per SYNCTASK_run, i.e. at least once a
//     frame on the main thread, so operations nobody waits for (ASYNCFILE loads, streams) move on;
//   - a service thread pumps only if runnable operations have sat unserviced for kServiceIdle (the main thread
//     stalled): the PS2 reader thread's guarantee that queued reads finish on their own.
// One thread pumps at a time and runs one operation at a time (the PS2's exec/waitlevel rule), so callbacks never
// run concurrently with each other. The pump calls each callback on its own thread, after the operation's status is set and without the
// file system's lock held, so a callback may queue the next operation (it runs in the same pump) or wait for one.
// FILESYS_* calls themselves only queue: a callback is never called from inside FILESYS_open/read/... except
// FILESYS_callbackop's own call for an operation that has already finished, as on the PS2.
// Reads are done by a reader thread, as the PS2's drive did them while the game went on: a hard disk can take a tenth of a second
// and more to find a file it hasn't read before, and most of the game's are read in the middle of a race (a rider's words, an
// animation, a song's next piece). The pump gives the reader the operation, waits only as long as a file takes that the
// system still has in memory (kReadAtOnce), and otherwise leaves it as the running operation for a later pump to finish.
// Everything else (looking a file up, headers of big files) the pump does itself.
// FILESYS_waitop returns only after the operation's callback has returned, so a waiter never frees state a
// callback on another thread is still using.
//
// Deliberate differences (each is a PS2 path that hung or corrupted memory, so the game never relied on it):
//   - out of operation or handle slots: an error (0, or an operation that fails) instead of spinning forever;
//   - a null handle fails the operation at once instead of dereferencing it; FILESYS_size of 0 fails (-2)
//     instead of staying pending;
//   - FILESYS_addbig of a name already added returns the operation's handle (retail returned its address); a
//     file that is not a big file fails the add (error 4) instead of using freed memory;
//   - FILESYS_close of an added big file's own handle fails (error 3) and leaves it open;
//   - FILESYS_delbig runs in queue order and, when it fails (5 unknown, 7 a member, 8 members still open),
//     removes nothing; retail removed and freed the big file anyway and then wedged the queue;
//   - a read at or past the end gives 0 bytes (retail returned a negative count);
//   - FILESYS_atomic limits nest across threads (the lowest limit in force applies) instead of save/restore,
//     which could leave the limit stuck when two threads overlap.
#include <ctype.h>
#include <stdlib.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../core/arena.h"
#include "../core/log.h"
#include "../core/threads.h"
#include "filesys.h"
#include "filesys_native.h"
#include "ps2/tick.h"
#include "synctask.h"

// --- data the excluded unit defined (names from filesys.h) -------------------------------------------------

FILE_FILEDEVICE gFileDevice;
char* pFileDeviceMem[1];       // the block FILESYS_init allocated
char D_00495D28[] = "File Sys";  // FILESYS_init's allocation name (retail text)
char D_00495D68[] = "bigfile buf"; // the big file headers' allocation name (retail text)
const char* hostroot[1] = { "cd:" }; // the disc prefix FILESYS_setcurrentpath recognises
char D_00495D78[] = "/";
char currentdirectory[256]; // FILESYS_setcurrentpath's current directory

namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kSyncTaskBudget = std::chrono::milliseconds(4);
constexpr auto kServiceIdle = std::chrono::milliseconds(200);
constexpr auto kReadAtOnce = std::chrono::microseconds(200);

std::mutex g_lock;                 // the queue, the operation and handle tables, the big file list
std::condition_variable g_changed; // an operation was queued or finished, or the limit changed
std::thread::id g_main_thread;     // the thread that called FILESYS_init (the game's main thread)
std::thread::id g_pump_owner;      // the thread pumping, while g_pump_depth > 0
int g_pump_depth = 0;
std::vector<int> g_completing;     // operations whose callback is running
std::vector<int> g_atomic_limits;  // the limits of the FILESYS_atomic calls in progress
int g_base_limit = 0xFF;           // FILESYS_setminpriority's
int g_op_count = 1;                // the next operation's use count, 1 to 0xFFFFF
Clock::time_point g_last_activity; // the last pump, or when the queue last stopped being empty
Clock::time_point g_last_run; // an operation ran
std::thread* g_service = nullptr;
bool g_quit = false;
std::thread* g_reader = nullptr;
bool g_memory_from_arena = false;

// The read the reader thread has (gFileDevice.exec is its operation until a pump finishes it).
struct PendingRead {
    FILEOPERATION_def* fop = nullptr; // none: there is no read
    bool taken = false;               // the reader is at it
    std::atomic<bool> done{ false };
    bool ok = false;
} g_read;
std::unordered_map<HANDLE_def*, FILEBIG_def*> g_folder_members; // open members of big files that are folders

// Handles are HANDLE_def addresses in an int: their 4-byte references (ps2/ptr32.h).
HANDLE_def* handle_ptr(int handle)
{
    return ps2_ptr_cast<HANDLE_def*>(handle);
}

int handle_int(HANDLE_def* handle)
{
    return ps2_ptr_cast<int>(handle);
}

HANDLE_def* handles()
{
    return (HANDLE_def*)gFileDevice.handlelist;
}

// The operation's slot when op is a live operation (OPVALID, with a range check), else null. Locked.
FILEOPERATION_def* live_op(int op)
{
    if (op == 0 || gFileDevice.oplist == nullptr) return nullptr;
    OP_def id;
    id.id = op;
    if ((int)id.sep.index >= gFileDevice.maxfileops) return nullptr;
    FILEOPERATION_def* fop = &gFileDevice.oplist[id.sep.index];
    if (fop->op.sep.type == FOPTYPE_unused || ((op ^ fop->op.id) & 0xFFFFF) != 0) return nullptr;
    return fop;
}

bool completing(int op)
{
    return std::find(g_completing.begin(), g_completing.end(), op) != g_completing.end();
}

void end_completing(int op)
{
    auto it = std::find(g_completing.begin(), g_completing.end(), op);
    if (it != g_completing.end()) g_completing.erase(it);
}

int limit()
{
    if (g_atomic_limits.empty()) return g_base_limit;
    return *std::min_element(g_atomic_limits.begin(), g_atomic_limits.end());
}

void update_limit()
{
    gFileDevice.minpriority = limit();
}

bool is_main_thread()
{
    return std::this_thread::get_id() == g_main_thread;
}

// Takes a free operation slot for an operation of this type (null when all are in use). Locked.
FILEOPERATION_def* reserveop(FILEOPTYPE type, int priority, void* userdata)
{
    for (int i = 0; i < gFileDevice.maxfileops; i++) {
        FILEOPERATION_def* fop = &gFileDevice.oplist[i];
        if (fop->op.sep.type == FOPTYPE_unused) {
            memset(fop, 0, sizeof(*fop));
            fop->op.sep.type = type;
            fop->op.sep.index = i;
            fop->op.sep.count = g_op_count++;
            if (g_op_count > 0xFFFFF) g_op_count = 1;
            fop->priority = priority;
            fop->userdata = userdata;
            return fop;
        }
    }
    PORT_LOGE("filesys: no free operation slot (%d in use)", gFileDevice.maxfileops);
    return nullptr;
}

void freeop(FILEOPERATION_def* fop)
{
    memset(fop, 0, sizeof(*fop));
}

// Takes a free open-file slot (null when all are in use). A slot is free while its info is null. Locked.
HANDLE_def* reservehandle()
{
    for (int i = 0; i < gFileDevice.maxopen; i++) {
        HANDLE_def* handle = &handles()[i];
        if (handle->info.pBig == nullptr) {
            memset(handle, 0, sizeof(*handle));
            handle->info.fh = 1;
            return handle;
        }
    }
    PORT_LOGE("filesys: no free file handle (%d open)", gFileDevice.maxopen);
    return nullptr;
}

void freehandle(HANDLE_def* handle)
{
    if (handle == nullptr) return;
    g_folder_members.erase(handle);
    memset(handle, 0, sizeof(*handle));
}

// Fails an operation that never reaches the queue (status -2 with this error). Locked.
int fail_now(FILEOPERATION_def* fop, int error)
{
    fop->error = error;
    fop->status = -2;
    return fop->op.id;
}

// Puts an operation in the queue after every operation of the same or a lower priority value. Locked.
void enqueue(FILEOPERATION_def* fop)
{
    if (gFileDevice.opqhead == nullptr) g_last_activity = Clock::now();
    FILEOPERATION_def* prev = nullptr;
    FILEOPERATION_def* cur = gFileDevice.opqhead;
    while (cur != nullptr && fop->priority >= cur->priority) {
        prev = cur;
        cur = cur->next;
    }
    fop->next = cur;
    if (prev != nullptr) {
        prev->next = fop;
    } else {
        gFileDevice.opqhead = fop;
    }
    gFileDevice.numopsqueued++;
}

// Takes an operation out of the queue; false if it isn't queued. Locked.
bool unlink(FILEOPERATION_def* fop)
{
    FILEOPERATION_def** link = &gFileDevice.opqhead;
    while (*link != nullptr && *link != fop) link = &(*link)->next;
    if (*link == nullptr) return false;
    *link = fop->next;
    fop->next = nullptr;
    gFileDevice.numopsqueued--;
    return true;
}

// --- running operations (on the pumping thread, without the lock unless said) ------------------------------

// The name of a file in a big file, also when it is given as the path it has with that one unpacked into a folder of its name:
// "data/char/mdlps2/x.mpf" is x.mpf in data/char/mdlps2.big. Mods made with the game unpacked have such paths in their tables.
const char* name_in(const char* big, const char* name)
{
    const size_t length = strlen(big);
    if (length <= 4) return name;
    for (size_t i = 0; i < length - 4; i++) {
        const auto plain = [](char c) { return c == '\\' ? '/' : (char)tolower((unsigned char)c); };
        if (plain(big[i]) != plain(name[i])) return name;
    }
    const char* const rest = name + length - 4;
    return (*rest == '/' || *rest == '\\') && rest[1] != 0 ? rest + 1 : name;
}

// Finds name as FILESYS_open does: "big|member" in the added big file of that name, "|member" in any, and a plain
// name on its device, then (mode bit 0) as a member of any added big file. Fills *out's info, length, bigoffset
// and Unknown0C (a device file is left open), and *folder, when it is asked for, with the big file of a member that is a file
// of its own (else null). Returns 1 when found.
int locate(const char* name, int mode, HANDLE_def* out, FILEBIG_def** folder = nullptr)
{
    if (folder != nullptr) *folder = nullptr;
    char bigName[0x100];
    char memberName[0x100];
    int type;
    memberName[0] = 0;
    bigName[0] = 0;
    const char* bar = strchr(name, '|');
    if (bar != nullptr) {
        if (bar == name) {
            type = 2;
        } else {
            size_t length = std::min<size_t>(bar - name, sizeof(bigName) - 1);
            type = 4;
            memcpy(bigName, name, length);
            bigName[length] = 0;
        }
        strncpy(memberName, bar + 1, sizeof(memberName) - 1);
        memberName[sizeof(memberName) - 1] = 0;
    } else {
        type = 1;
        if (mode & 1) {
            type |= 2;
            strncpy(memberName, name, sizeof(memberName) - 1);
            memberName[sizeof(memberName) - 1] = 0;
        }
    }
    if (type & 1) {
        port::filesys::DeviceFile file;
        if (port::filesys::device_open(name, mode, &file)) {
            out->info.fh = file.fh;
            out->length = file.length;
            out->bigoffset = 0;
            out->DVDstartsector = file.sector;
            return 1;
        }
    }
    if (type & 6) {
        std::lock_guard<std::mutex> lock(g_lock);
        for (FILEBIG_def* big = gFileDevice.bigfilelist; big != nullptr; big = big->next) {
            if ((type & 4) && strcmp(big->handle->name, bigName) != 0) continue;
            const char* const member = name_in(big->handle->name, memberName);
            if (big->header == nullptr) {
                port::filesys::DeviceFile file;
                if (!port::filesys::member_open(big->handle->info.fh, member, &file)) continue;
                out->info.fh = file.fh;
                out->length = file.length;
                out->bigoffset = 0;
                out->DVDstartsector = file.sector;
                if (folder != nullptr) *folder = big;
                return 1;
            }
            int offset;
            int size;
            if (BIG_locateentryz(big->header, member, 0, &offset, &size) != 0) {
                out->info.pBig = big;
                out->length = size;
                out->bigoffset = offset;
                out->DVDstartsector = 0;
                return 1;
            }
        }
    }
    return 0;
}

// Reads from an open file, through the big files it is a member of. Returns the bytes read, -1 on an error.
int read_handle(HANDLE_def* handle, int offset, void* data, int size)
{
    if (handle->bigoffset != 0) {
        return read_handle(handle->info.pBig->handle, handle->bigoffset + offset, data, size);
    }
    return port::filesys::device_read(handle->info.fh, offset, data, size);
}

// Opens (or, for an existence check, finds) the operation's handle's name.
int run_open(FILEOPERATION_def* fop)
{
    HANDLE_def* handle = fop->handle;
    if (handle == nullptr) return 0;
    HANDLE_def found;
    memset(&found, 0, sizeof(found));
    FILEBIG_def* folder;
    int ok = locate(handle->name, fop->value, &found, &folder);
    if (fop->op.sep.type == FOPTYPE_exist) {
        if (ok && found.bigoffset == 0) port::filesys::device_close(found.info.fh);
        std::lock_guard<std::mutex> lock(g_lock);
        freehandle(handle);
        fop->handle = nullptr;
        fop->value = ok;
        return ok;
    }
    if (ok && found.bigoffset == 0 && port::filesys::is_folder(found.info.fh)) {
        PORT_LOGW("filesys: %s is a folder and can't be opened as a file", handle->name);
        return 0;
    }
    if (ok) {
        std::lock_guard<std::mutex> lock(g_lock);
        handle->info = found.info;
        handle->length = found.length;
        handle->bigoffset = found.bigoffset;
        handle->DVDstartsector = found.DVDstartsector;
        if (folder != nullptr) g_folder_members[handle] = folder;
    }
    return ok;
}

int run_close(FILEOPERATION_def* fop)
{
    HANDLE_def* handle = fop->handle;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        for (FILEBIG_def* big = gFileDevice.bigfilelist; big != nullptr; big = big->next) {
            if (big->handle == handle) {
                fop->error = 3; // FILESYS_delbig closes it
                return 0;
            }
        }
    }
    if (handle->bigoffset == 0) port::filesys::device_close(handle->info.fh);
    std::lock_guard<std::mutex> lock(g_lock);
    freehandle(handle);
    fop->handle = nullptr;
    return 1;
}

// Adds a big file: its name is in the operation's handle, its memory flags in value. A name already added gives
// the existing big file's handle.
int run_addbig(FILEOPERATION_def* fop)
{
    HANDLE_def* handle = fop->handle;
    int memFlags = fop->value;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        for (FILEBIG_def* big = gFileDevice.bigfilelist; big != nullptr; big = big->next) {
            if (strncmp(handle->name, big->handle->name, 0x100) == 0) {
                freehandle(handle);
                fop->handle = big->handle;
                return 1;
            }
        }
    }
    HANDLE_def found;
    memset(&found, 0, sizeof(found));
    FILEBIG_def* folder;
    if (gFileSysOpts.malloc == nullptr || !locate(handle->name, 1, &found, &folder)) {
        fop->error = 4;
        return 0;
    }
    {
        std::lock_guard<std::mutex> lock(g_lock);
        handle->info = found.info;
        handle->length = found.length;
        handle->bigoffset = found.bigoffset;
        handle->DVDstartsector = found.DVDstartsector;
        if (folder != nullptr) g_folder_members[handle] = folder;
    }
    // The header: the first 0x800 bytes, then all of it if it is longer. A folder has none.
    const bool is_folder = handle->bigoffset == 0 && port::filesys::is_folder(handle->info.fh);
    int headersize = is_folder ? 0 : 0x800;
    char* header = is_folder ? nullptr : gFileSysOpts.malloc(D_00495D68, headersize, memFlags);
    int first = std::min(headersize, handle->length);
    bool ok = is_folder || (header != nullptr && read_handle(handle, 0, header, first) == first && first >= 0x10
           && BIG_typeofheader(header) != 0);
    if (ok && !is_folder) {
        int size = BIG_sizeofheader(header);
        if (size > headersize) {
            gFileSysOpts.free(header);
            headersize = size;
            header = gFileSysOpts.malloc(D_00495D68, headersize, memFlags);
            int amount = std::min(headersize, handle->length);
            ok = header != nullptr && read_handle(handle, 0, header, amount) == amount;
        }
    }
    FILEBIG_def* big = nullptr;
    if (ok) {
        big = (FILEBIG_def*)gFileSysOpts.malloc(handle->name, sizeof(FILEBIG_def), memFlags);
        ok = big != nullptr;
    }
    if (!ok) {
        PORT_LOGW("filesys: %s is not a big file", handle->name);
        if (header != nullptr) gFileSysOpts.free(header);
        if (handle->bigoffset == 0) port::filesys::device_close(handle->info.fh);
        fop->error = 4;
        return 0; // FILESYS_completeop frees the handle
    }
    big->header = header;
    big->headersize = headersize;
    big->memflags = memFlags;
    big->handle = handle;
    big->fop = fop;
    std::lock_guard<std::mutex> lock(g_lock);
    big->next = gFileDevice.bigfilelist;
    gFileDevice.bigfilelist = big;
    return 1;
}

// Removes an added big file and closes its handle (the operation's), unless a file inside it is open.
int run_delbig(FILEOPERATION_def* fop)
{
    HANDLE_def* handle = fop->handle;
    FILEBIG_def* big;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        FILEBIG_def** link = &gFileDevice.bigfilelist;
        while (*link != nullptr && (*link)->handle != handle) link = &(*link)->next;
        big = *link;
        if (big == nullptr) {
            fop->error = handle->bigoffset != 0 || g_folder_members.count(handle) ? 7 : 5;
            return 0;
        }
        for (int i = 0; i < gFileDevice.maxopen; i++) {
            HANDLE_def* file = &handles()[i];
            auto member = g_folder_members.find(file);
            if ((file->bigoffset != 0 && file->info.pBig == big)
                || (member != g_folder_members.end() && member->second == big)) {
                PORT_LOGW("filesys: %s still has open files; not removed", handle->name);
                fop->error = 8;
                return 0;
            }
        }
        *link = big->next;
    }
    if (big->header != nullptr) gFileSysOpts.free(big->header);
    gFileSysOpts.free(big);
    if (handle->bigoffset == 0) port::filesys::device_close(handle->info.fh);
    std::lock_guard<std::mutex> lock(g_lock);
    freehandle(handle);
    fop->handle = nullptr;
    return 1;
}

// Runs the operation in gFileDevice.exec; returns whether it succeeded.
int run(FILEOPERATION_def* fop)
{
    if (fop->cancelled) {
        if (fop->op.sep.type == FOPTYPE_exist) {
            std::lock_guard<std::mutex> lock(g_lock);
            freehandle(fop->handle);
            fop->handle = nullptr;
        }
        return 0;
    }
    switch (fop->op.sep.type) {
    case FOPTYPE_open:
    case FOPTYPE_exist:
        return run_open(fop);
    case FOPTYPE_close:
        return run_close(fop);
    case FOPTYPE_read:
        if (fop->amount <= 0) return 1;
        return read_handle(fop->handle, fop->value, fop->data, fop->amount) == fop->amount;
    case FOPTYPE_write:
        if (fop->handle->bigoffset != 0) return 0; // members of big files are read-only
        return port::filesys::device_write(fop->handle->info.fh, fop->value, fop->data, fop->amount) == fop->amount;
    case FOPTYPE_size:
        fop->value = fop->handle->length;
        return 1;
    case FOPTYPE_null:
        return fop->error == 0;
    case FOPTYPE_addbig:
        return run_addbig(fop);
    case FOPTYPE_delbig:
        return run_delbig(fop);
    default:
        return 0;
    }
}

// Runs queued operations, one at a time and in queue order, while the first is within the priority limit. Stops
// early when waitOp (if not 0) has finished, or when budget (if not zero) is used up. Returns whether it ran any.
// Does nothing when another thread is pumping; the pumping thread may pump again from inside a callback.
bool pump(Clock::duration budget, int waitOp)
{
    std::unique_lock<std::mutex> lock(g_lock);
    std::thread::id self = std::this_thread::get_id();
    if (gFileDevice.oplist == nullptr || (g_pump_depth != 0 && g_pump_owner != self)) return false;
    g_pump_owner = self;
    g_pump_depth++;
    Clock::time_point start = Clock::now();
    bool ran = false;
    for (;;) {
        if (gFileDevice.exec != nullptr) {
            // Only the reader's can be finished here, once it is there.
            if (gFileDevice.exec != g_read.fop || !g_read.done) break;
            const bool ok = g_read.ok;
            g_read.fop = nullptr;
            lock.unlock();
            iFILESYS_CommandCompleteCallback(ok);
            ran = true;
            lock.lock();
            g_last_run = Clock::now();
            if (budget != Clock::duration::zero() && Clock::now() - start >= budget) break;
            continue;
        }
        if (waitOp != 0) {
            FILEOPERATION_def* waited = live_op(waitOp);
            if (waited == nullptr || waited->status != 0) break;
        }
        FILEOPERATION_def* fop = gFileDevice.opqhead;
        if (fop == nullptr || fop->priority > limit()) break;
        gFileDevice.opqhead = fop->next;
        fop->next = nullptr;
        gFileDevice.numopsqueued--;
        gFileDevice.exec = fop;
        if (fop->op.sep.type == FOPTYPE_read && !fop->cancelled && fop->amount > 0) {
            g_read.fop = fop;
            g_read.taken = false;
            g_read.done = false;
            lock.unlock();
            g_changed.notify_all();
            const Clock::time_point asked = Clock::now();
            while (!g_read.done && Clock::now() - asked < kReadAtOnce) std::this_thread::yield();
            lock.lock();
            continue;
        }
        lock.unlock();
        iFILESYS_CommandCompleteCallback(run(fop));
        ran = true;
        lock.lock();
        g_last_run = Clock::now();
        if (budget != Clock::duration::zero() && Clock::now() - start >= budget) break;
    }
    g_last_activity = Clock::now();
    if (--g_pump_depth == 0) g_pump_owner = std::thread::id();
    lock.unlock();
    g_changed.notify_all();
    return ran;
}

// The sync task FILESYS_init adds: moves the queue on once per SYNCTASK_run.
int filesys_synctask(int, int)
{
    pump(kSyncTaskBudget, 0);
    return 0;
}

// The reader thread: does the reads the pumps give it, one at a time.
void reader_main()
{
    // Test runs (the launcher's --game-option=slow_reads=<ms>): every read takes this much longer, as on a slow disk.
    const char* text = getenv("SSX3AR_SLOW_READS");
    const auto slow = std::chrono::milliseconds(text ? std::clamp(atoi(text), 0, 2000) : 0);
    std::unique_lock<std::mutex> lock(g_lock);
    for (;;) {
        port::wait_or_leave(g_changed, lock, [] { return g_quit || (g_read.fop != nullptr && !g_read.taken); });
        if (g_quit) return;
        g_read.taken = true;
        const FILEOPERATION_def* fop = g_read.fop;
        HANDLE_def* handle = fop->handle;
        const int offset = fop->value, amount = fop->amount;
        void* data = fop->data;
        lock.unlock();
        if (slow.count() > 0) std::this_thread::sleep_for(slow);
        const bool ok = read_handle(handle, offset, data, amount) == amount;
        lock.lock();
        g_read.ok = ok;
        g_read.done = true;
        g_changed.notify_all();
    }
}

// The service thread: pumps only when runnable operations have waited kServiceIdle with nobody pumping.
void service_main()
{
    bool warned = false;
    std::unique_lock<std::mutex> lock(g_lock);
    while (!g_quit && !port::leaving()) {
        g_changed.wait_for(lock, std::chrono::milliseconds(50));
        if (g_quit) break;
        FILEOPERATION_def* head = gFileDevice.opqhead;
        const bool read = gFileDevice.exec != nullptr && gFileDevice.exec == g_read.fop && g_read.done; // waits to be finished
        bool runnable = g_pump_depth == 0
                     && (read || (head != nullptr && head->priority <= limit() && gFileDevice.exec == nullptr));
        if (!runnable || Clock::now() - g_last_activity < kServiceIdle) continue;
        lock.unlock();
        if (!warned) {
            PORT_LOGW("filesys: no game thread pumped the file queue for %d ms; serving it from the service thread",
                      (int)std::chrono::duration_cast<std::chrono::milliseconds>(kServiceIdle).count());
            warned = true;
        }
        pump(kSyncTaskBudget, 0);
        lock.lock();
    }
}

} // namespace

namespace port {
namespace filesys {

bool busy()
{
    std::lock_guard<std::mutex> lock(g_lock);
    return gFileDevice.opqhead != nullptr || gFileDevice.exec != nullptr || Clock::now() - g_last_run < std::chrono::milliseconds(100);
}

bool pump_idle()
{
    return pump(kSyncTaskBudget, 0);
}

} // namespace filesys
} // namespace port

// --- set-up --------------------------------------------------------------------------------------------------

// The memory FILESYS_initadr needs: the operations and the open files (the PS2 also kept the disc's file table
// here; the port's is built as files are looked up, so `names` is not used).
int FILESYS_overhead(int handles, int names, int ops)
{
    (void)names;
    if (handles == 0) handles = 16;
    if (ops == 0) ops = 32;
    if (ops > 256) ops = 256; // an operation's slot is 8 bits of its handle
    return ops * (int)sizeof(FILEOPERATION_def) + handles * (int)sizeof(HANDLE_def) + 0x40;
}

// Allocates the file system's memory (through gFileSysOpts.malloc, or the port's arena if the boot hasn't set
// it) and sets it up. Returns 0 if it was already set up.
int FILESYS_init(int handles, int names, int ops)
{
    if (gFileDevice.maxfileops != 0) return 0;
    int size = FILESYS_overhead(handles, names, ops);
    if (gFileSysOpts.malloc != nullptr) {
        pFileDeviceMem[0] = gFileSysOpts.malloc(D_00495D28, size, 0x100);
        g_memory_from_arena = false;
    } else {
        pFileDeviceMem[0] = (char*)port::arena_alloc((size_t)size, 64);
        g_memory_from_arena = true;
    }
    return FILESYS_initadr(handles, names, ops, pFileDeviceMem[0]);
}

// Sets the file system up in buffer (FILESYS_overhead bytes) for the given numbers of open files and operations
// (0 picks 16 and 32), picks the devices (the disc when its image is open, and the host), adds the pump's sync
// task and starts the service thread. The calling thread is taken as the main thread. Returns 1, or 0 if it was
// already set up.
int FILESYS_initadr(int handles, int names, int ops, void* buffer)
{
    if (handles == 0) handles = 16;
    if (names == 0) names = 1000;
    if (ops == 0) ops = 32;
    if (ops > 256) ops = 256;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (gFileDevice.maxfileops != 0) return 0;
        memset(buffer, 0, (size_t)FILESYS_overhead(handles, names, ops));
        gFileDevice.maxfileops = ops;
        gFileDevice.maxopen = handles;
        gFileDevice.oplist = (FILEOPERATION_def*)buffer;
        gFileDevice.handlelist = (char*)(gFileDevice.oplist + ops);
        gFileDevice.exec = nullptr;
        gFileDevice.opqhead = nullptr;
        gFileDevice.bigfilelist = nullptr;
        gFileDevice.numopsqueued = 0;
        gFileDevice.waitlevel = 0;
        g_base_limit = 0xFF;
        g_atomic_limits.clear();
        g_completing.clear();
        update_limit();
        g_main_thread = std::this_thread::get_id();
        g_last_activity = Clock::now();
        g_quit = false;
    }
    // FILEDEV_init's choice of devices, without its host read task (the port reads host files directly).
    availablefilesystems = 2;
    if (CDVD_init((unsigned int)names, nullptr) != 0) {
        availablefilesystems |= 1;
        currentfilesystem = 1;
    } else {
        currentfilesystem = 2;
    }
    SYNCTASK_add((void*)filesys_synctask, -1, 0);
    g_service = new std::thread(port::start_thread(service_main));
    g_reader = new std::thread(port::start_thread(reader_main));
    return 1;
}

// Shuts the file system down: stops the pump's helpers, removes the added big files, closes every host file and
// frees FILESYS_init's memory.
void FILESYS_restore(void)
{
    if (gFileDevice.maxfileops == 0) return;
    SYNCTASK_del((void*)filesys_synctask);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_quit = true;
    }
    g_changed.notify_all();
    if (g_service != nullptr) {
        g_service->join();
        delete g_service;
        g_service = nullptr;
    }
    if (g_reader != nullptr) {
        g_reader->join();
        delete g_reader;
        g_reader = nullptr;
    }
    g_read.fop = nullptr;
    FILEBIG_def* big = gFileDevice.bigfilelist;
    while (big != nullptr) {
        FILEBIG_def* next = big->next;
        if (big->header != nullptr) gFileSysOpts.free(big->header);
        gFileSysOpts.free(big);
        big = next;
    }
    g_folder_members.clear();
    port::filesys::device_restore();
    memset(&gFileDevice, 0, sizeof(gFileDevice));
    if (pFileDeviceMem[0] != nullptr) {
        if (g_memory_from_arena) {
            port::arena_free(pFileDeviceMem[0]);
        } else {
            gFileSysOpts.free(pFileDeviceMem[0]);
        }
        pFileDeviceMem[0] = nullptr;
    }
}

// --- operations ----------------------------------------------------------------------------------------------

// Queues command (if not null) by priority. The PS2 code also started the first runnable operation here; the
// port's pumps start it (see the top of this file).
void iFILESYS_ExecCommand(FILEOPERATION_def* command)
{
    {
        std::lock_guard<std::mutex> lock(g_lock);
        if (command != nullptr) enqueue(command);
    }
    g_changed.notify_all();
}

// Finishes the running operation: sets its status (1, -2 on failure, -1 if cancelled) and calls its callback.
// Called by the pump on its own thread; does nothing when no operation is running.
void iFILESYS_CommandCompleteCallback(int success)
{
    FILEOPERATION_def* fop;
    void (*callback)(int, int, void*);
    int id;
    int status;
    void* userdata;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        fop = gFileDevice.exec;
        if (fop == nullptr) return;
        gFileDevice.exec = nullptr;
        fop->status = fop->cancelled ? -1 : (success ? 1 : -2);
        callback = fop->callback;
        id = fop->op.id;
        status = fop->status;
        userdata = fop->userdata;
        if (callback != nullptr) {
            g_completing.push_back(id);
            gFileDevice.waitlevel++;
        }
    }
    g_changed.notify_all();
    if (callback != nullptr) {
        callback(id, status, userdata);
        {
            std::lock_guard<std::mutex> lock(g_lock);
            end_completing(id);
            gFileDevice.waitlevel--;
        }
        g_changed.notify_all();
    }
}

// An operation's status (1 when it succeeded, 0 while it is pending), or -3 if op is not a live operation.
int FILESYS_opstatus(int op)
{
    std::lock_guard<std::mutex> lock(g_lock);
    FILEOPERATION_def* fop = live_op(op);
    return fop != nullptr ? fop->status : -3;
}

int FILESYS_operror(int op)
{
    std::lock_guard<std::mutex> lock(g_lock);
    FILEOPERATION_def* fop = live_op(op);
    return fop != nullptr ? fop->error : 0;
}

void* FILESYS_opuserdata(int op)
{
    std::lock_guard<std::mutex> lock(g_lock);
    FILEOPERATION_def* fop = live_op(op);
    return fop != nullptr ? fop->userdata : nullptr;
}

// Sets the function called when an operation finishes; calls it at once (on this thread) if the operation has
// already finished.
void FILESYS_callbackop(int op, void (*callback)(int, int, void*))
{
    int status;
    void* userdata;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        FILEOPERATION_def* fop = live_op(op);
        if (fop == nullptr) return;
        fop->callback = callback;
        status = fop->status;
        userdata = fop->userdata;
        if (status == 0 || callback == nullptr) return;
        g_completing.push_back(op);
    }
    callback(op, status, userdata);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        end_completing(op);
    }
    g_changed.notify_all();
}

// Changes an operation's priority; a queued operation moves to its new place in the queue.
void FILESYS_priorityop(int op, int priority)
{
    {
        std::lock_guard<std::mutex> lock(g_lock);
        FILEOPERATION_def* fop = live_op(op);
        if (fop == nullptr) return;
        int old = fop->priority;
        fop->priority = priority;
        if (old != priority && fop->status == 0 && fop != gFileDevice.exec && unlink(fop)) enqueue(fop);
    }
    g_changed.notify_all();
}

// Marks a live operation cancelled (closes and big file removals can't be cancelled). It still runs in its turn,
// finishing with status -1 without doing anything.
void FILESYS_cancelop(int op)
{
    std::lock_guard<std::mutex> lock(g_lock);
    FILEOPERATION_def* fop = live_op(op);
    if (fop == nullptr) return;
    switch (fop->op.sep.type) {
    case FOPTYPE_close:
    case FOPTYPE_delbig:
        break;
    default:
        fop->cancelled = 1;
        break;
    }
}

// Waits for an operation to finish (and its callback to return), running queued operations itself when no other
// thread is; the main thread also runs the sync tasks while it waits, as on the PS2. Returns its status, or -3 if
// op is not (or stops being) a live operation.
static int wait_op(int op);

int FILESYS_waitop(int op)
{
    if (!is_main_thread()) return wait_op(op);
    PORT_PROFILE("waiting for files"); // the game stands still meanwhile
    return wait_op(op);
}

static int wait_op(int op)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (live_op(op) == nullptr) return -3;
    for (;;) {
        if (!completing(op)) {
            FILEOPERATION_def* fop = live_op(op);
            if (fop == nullptr) return -3;
            if (fop->status != 0) return fop->status;
        }
        lock.unlock();
        port::check_leaving();
        bool ran = pump(Clock::duration::zero(), op);
        if (!ran && is_main_thread()) SYNCTASK_run(0);
        lock.lock();
        if (!ran) g_changed.wait_for(lock, std::chrono::milliseconds(1));
    }
}

// Finishes an operation and returns its result: the handle for an open or addbig, the byte count for a read or
// write (a write past the end grows the file), the value for a size or exist, else the status. A failed open or
// addbig frees its handle. The operation's slot is freed.
int FILESYS_completeop(int op)
{
    std::lock_guard<std::mutex> lock(g_lock);
    FILEOPERATION_def* fop = live_op(op);
    if (fop == nullptr) return 0;
    int result = 0;
    switch (fop->status) {
    case 0:
        if (fop == gFileDevice.exec) {
            PORT_LOGW("filesys: operation %08X completed while running", op);
            return 0;
        }
        // Still queued: drop it, as the PS2 code (which freed the slot anyway) meant to.
        unlink(fop);
        switch (fop->op.sep.type) {
        case FOPTYPE_open:
        case FOPTYPE_exist:
        case FOPTYPE_addbig:
            freehandle(fop->handle);
            break;
        default:
            break;
        }
        break;
    case 1:
        switch (fop->op.sep.type) {
        case FOPTYPE_open:
        case FOPTYPE_addbig:
            result = handle_int(fop->handle);
            break;
        case FOPTYPE_close:
        case FOPTYPE_null:
        case FOPTYPE_delbig:
            result = fop->status;
            break;
        case FOPTYPE_size:
        case FOPTYPE_exist:
            result = fop->value;
            break;
        case FOPTYPE_read:
            result = fop->amount;
            break;
        case FOPTYPE_write: {
            result = fop->amount;
            int end = result + fop->value;
            if (fop->handle->length < end) fop->handle->length = end;
            break;
        }
        default:
            break;
        }
        break;
    default: // -1 cancelled, -2 failed
        switch (fop->op.sep.type) {
        case FOPTYPE_open:
        case FOPTYPE_addbig:
            freehandle(fop->handle);
            break;
        default:
            break;
        }
        break;
    }
    freeop(fop);
    return result;
}

// Queues a check that name exists (on its device, or in an added big file).
int FILESYS_exists(const char* name, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_exist, priority, userdata);
    if (fop == nullptr) return 0;
    fop->value = 1;
    fop->handle = reservehandle();
    if (fop->handle == nullptr) return fail_now(fop, 2);
    strncpy(fop->handle->name, name, sizeof(fop->handle->name) - 1);
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Queues an open of name. mode goes in the operation's value (bit 0: also look in the added big files; the
// low three bits are FILEDEV_open's access).
int FILESYS_open(const char* name, int mode, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_open, priority, userdata);
    if (fop == nullptr) return 0;
    fop->value = mode;
    fop->handle = reservehandle();
    if (fop->handle == nullptr) return fail_now(fop, 2);
    strncpy(fop->handle->name, name, sizeof(fop->handle->name) - 1);
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Queues a close.
int FILESYS_close(int handle, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_close, priority, userdata);
    if (fop == nullptr) return 0;
    fop->handle = handle_ptr(handle);
    if (handle == 0) return fail_now(fop, 1);
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Queues a read of size bytes at offset, cut short at the end of the file.
int FILESYS_read(int handle, int offset, void* data, int size, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_read, priority, userdata);
    if (fop == nullptr) return 0;
    fop->handle = handle_ptr(handle);
    if (handle == 0) return fail_now(fop, 6);
    if (fop->handle->length < offset + size) size = fop->handle->length - offset;
    if (size < 0) size = 0;
    fop->amount = size;
    fop->data = data;
    fop->value = offset;
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Queues a write of size bytes at offset (host files, and disc paths opened to write, under the save directory).
int FILESYS_write(int handle, int offset, void* data, int size, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_write, priority, userdata);
    if (fop == nullptr) return 0;
    fop->handle = handle_ptr(handle);
    if (handle == 0) return fail_now(fop, 6);
    fop->amount = size;
    fop->value = offset;
    fop->data = data;
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// An open file's size. Nothing is queued: the operation finishes at once with the length as its value.
int FILESYS_size(int handle, int priority, void* userdata)
{
    std::lock_guard<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_size, priority, userdata);
    if (fop == nullptr) return 0;
    fop->handle = handle_ptr(handle);
    if (handle == 0) return fail_now(fop, 6);
    fop->value = fop->handle->length;
    fop->status = 1;
    return fop->op.id;
}

// Queues an operation that does nothing; handle is not used.
int FILESYS_null(int handle, int priority, void* userdata)
{
    (void)handle;
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_null, priority, userdata);
    if (fop == nullptr) return 0;
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Queues adding a big file: its header is loaded (memFlags for the allocations) and its members become
// openable as "name|member", "|member" or, with open mode bit 0, by their own names. A name already added
// gives the existing big file's handle. FILESYS_completeop of the operation returns the big file's handle.
int FILESYS_addbig(const char* name, int memFlags, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_addbig, priority, userdata);
    if (fop == nullptr) return 0;
    fop->value = memFlags;
    fop->handle = reservehandle();
    if (fop->handle == nullptr) return fail_now(fop, 2);
    strncpy(fop->handle->name, name, sizeof(fop->handle->name) - 1);
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Queues removing an added big file (handle is FILESYS_addbig's result): frees its header and closes it. Fails
// (status -2) with error 8 while a file inside it is open, 7 when handle is a member of a big file and 5 when it
// is not an added big file.
int FILESYS_delbig(int handle, int priority, void* userdata)
{
    std::unique_lock<std::mutex> lock(g_lock);
    if (gFileDevice.oplist == nullptr) return 0;
    FILEOPERATION_def* fop = reserveop(FOPTYPE_delbig, priority, userdata);
    if (fop == nullptr) return 0;
    fop->handle = handle_ptr(handle);
    if (handle == 0 || handle == -1) return fail_now(fop, 5);
    enqueue(fop);
    int id = fop->op.id;
    lock.unlock();
    g_changed.notify_all();
    return id;
}

// Runs atom(priority, data) with the priority limit lowered to priority: queued operations with a larger value
// wait until it returns (the synchronous loads use this to hold streaming back).
int FILESYS_atomic(FILESYS_ATOM atom, int flags, int priority, void* data)
{
    (void)flags;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_atomic_limits.push_back(priority);
        update_limit();
    }
    int result = atom(priority, data);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        auto it = std::find(g_atomic_limits.begin(), g_atomic_limits.end(), priority);
        if (it != g_atomic_limits.end()) g_atomic_limits.erase(it);
        update_limit();
    }
    g_changed.notify_all();
    return result;
}

// Sets the priority limit outside FILESYS_atomic.
void FILESYS_setminpriority(int priority)
{
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_base_limit = priority;
        update_limit();
    }
    g_changed.notify_all();
}

// Sets the current directory. A leading disc or host prefix also selects that device, and nothing changes when
// that device can't be used. A '/' is added at the end when there is none.
void FILESYS_setcurrentpath(const char* path)
{
    int length = (int)strlen(REAL_filedevice);
    if (strncmp(path, hostroot[0], 3) == 0) {
        if ((availablefilesystems & 3) == 2) return;
        currentfilesystem = 1;
        path += 3;
    } else if (strncmp(path, REAL_filedevice, length) == 0) {
        if (!(availablefilesystems & 2)) return;
        currentfilesystem = 2;
        path += length;
    }
    strncpy(currentdirectory, path, 0xFF);
    currentdirectory[0xFF] = 0;
    int end = (int)strlen(currentdirectory);
    if (end > 0 && end < 0xFF && currentdirectory[end - 1] != '/') strcat(currentdirectory, D_00495D78);
}

// Copies the current directory (at most 0x100 characters).
void FILESYS_getcurrentpath(char* dest)
{
    strncpy(dest, currentdirectory, 0x100);
}

void FILE_printinfo() {}

// Finds a file without queueing an operation and stores its size in info (as an open with mode flags would find
// it). Returns 1 if it was found.
int FILESYS_bypassqueuefileinfo(const char* fileName, int flags, tFileInfo* info)
{
    info->Size = 0;
    HANDLE_def found;
    memset(&found, 0, sizeof(found));
    if (!locate(fileName, flags, &found)) return 0;
    if (found.bigoffset == 0) port::filesys::device_close(found.info.fh);
    info->Size = found.length;
    return 1;
}
