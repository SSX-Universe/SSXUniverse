// SSX Tricky: SSX 3's port's (games/ssx3/port/game), whose sound library is the same but for a few calls.
// The sound thread and the hand-over to the platform's audio output (see sound_native.h).
//
// On the PS2 snddrv.irx asked for the next buffer of the main CPU mix each time the SPU2 had played one (every
// 256/384/512 samples at 24/36/48 kHz, 93.75 times a second), which woke the EE's sound thread: it ran the sound
// library's timers and mixed. Here a std::thread does the same, paced by the output device: it renders a frame
// whenever the buffer the device pulls from runs below its target, so the library's clock follows the speakers as
// it followed the SPU2. When no device pulls (none present, or start_audio never calls back) the thread paces itself
// with the wall clock and drops what nobody plays, so the library's timers, fades and streams still run. While the host
// holds the game (the in-game menu), it waits instead.
//
// The device's audio thread only copies from that buffer: it never waits for the sound library's mutex. The state
// shared between the threads is allocated once and never freed, so neither thread can see it destroyed at exit.
// Stopping never waits long: a sound thread that doesn't finish its frame in time (it waits for the sound library's
// mutex) is left to end by itself, and the frame function does nothing once the platform is shut down.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

#include "ps2/tick.h"

#include "../core/threads.h"
#include "port_game.h"

#include "sound_native.h"

namespace port_sound {
namespace {

using Clock = std::chrono::steady_clock;

constexpr int kRingFrames = 16384; // at the device rate, interleaved stereo

struct Shared {
    std::mutex mutex; // guards the ring
    std::condition_variable cond;
    int16_t ring[kRingFrames * 2];
    int read = 0;
    int fill = 0;
};
Shared* const gShared = new Shared;

// One run of the sound thread. Each run has its own (never freed when the thread had to be left behind), so a thread
// that didn't stop in time can still finish and mark itself done without touching a later run.
struct Run {
    std::thread thread;
    std::atomic<bool> done{ false };
    unsigned generation = 0;
    int mixRate = 48000;
    int blockFrames = 512;
    int deviceRate = 48000;
    RenderFn render = nullptr;
};
Run* gRun = nullptr; // the current run (game thread only)

std::atomic<unsigned> gGeneration{ 0 }; // a run keeps going while this is its generation
std::atomic<int64_t> gLastPull{ 0 };    // steady_clock ticks of the device's last pull, 0 before the first
std::atomic<int> gLastPullCount{ 0 };   // frames it asked for then
std::atomic<int> gDeviceRate{ 48000 };
std::atomic<bool> gRunning{ false };
bool gAudioStarted = false;
bool gAtExit = false;

// Linear resampler state (mix rate to device rate): the position in input samples relative to the previous
// frame's last sample, and that sample.
struct Resampler {
    double pos = 0.0;
    float histLeft = 0.0f, histRight = 0.0f;
};

int16_t to_s16(float v)
{
    int s = (int)(v * 32768.0f);
    return (int16_t)std::min(32767, std::max(-32768, s));
}

// Keeps loud moments below full scale by turning them down instead of cutting their peaks off (which is heard as a
// crackle; the SPU2 did cut them). Works on whole frames, one frame late, so the gain is already down when a peak
// comes: at the border of two frames it is low enough for both, and a straight line between borders stays low enough.
struct Limiter {
    std::vector<float> left, right; // the frame held back
    float need = 1.0f;              // the gain that frame's peak allows
    float gain = 1.0f;              // the gain at its start

    explicit Limiter(int frames) : left(frames), right(frames) {}

    // Swaps the new frame for the held-back one, with the gain applied.
    void process(std::vector<float>& newLeft, std::vector<float>& newRight)
    {
        constexpr float kCeiling = 0.98f;
        constexpr float kRecovery = 0.04f; // per frame of about 10 ms: from half to full volume in an eighth of a second
        float peak = 0.0f;
        for (size_t i = 0; i < newLeft.size(); i++) {
            peak = std::max(peak, std::max(std::abs(newLeft[i]), std::abs(newRight[i])));
        }
        float newNeed = peak > kCeiling ? kCeiling / peak : 1.0f;
        float end = std::min(std::min(need, newNeed), gain + kRecovery);
        if (gain != 1.0f || end != 1.0f) {
            float step = (end - gain) / (float)left.size();
            for (size_t i = 0; i < left.size(); i++) {
                float g = gain + step * (float)i;
                left[i] *= g;
                right[i] *= g;
            }
        }
        gain = end;
        need = newNeed;
        left.swap(newLeft);
        right.swap(newRight);
    }
};

// The platform's audio thread: copies what is buffered and pads with silence.
void pull(int16_t* frames, int count, void* user)
{
    (void)user;
    if (count <= 0) return;
    Shared& s = *gShared;
    int copied = 0;
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        int n = std::min(count, s.fill);
        while (copied < n) {
            int run = std::min(n - copied, kRingFrames - s.read);
            memcpy(frames + copied * 2, s.ring + s.read * 2, run * 2 * sizeof(int16_t));
            s.read = (s.read + run) % kRingFrames;
            s.fill -= run;
            copied += run;
        }
    }
    if (copied < count) {
        memset(frames + copied * 2, 0, (count - copied) * 2 * sizeof(int16_t));
    }
    gLastPullCount.store(count);
    gLastPull.store(Clock::now().time_since_epoch().count());
    s.cond.notify_one();
}

// Appends frames to the buffer, dropping the oldest ones beyond limit.
void push(const int16_t* frames, int count, int limit)
{
    Shared& s = *gShared;
    std::lock_guard<std::mutex> lock(s.mutex);
    for (int i = 0; i < count; i++) {
        if (s.fill >= kRingFrames) {
            s.read = (s.read + 1) % kRingFrames;
            s.fill--;
        }
        int w = (s.read + s.fill) % kRingFrames;
        s.ring[w * 2] = frames[i * 2];
        s.ring[w * 2 + 1] = frames[i * 2 + 1];
        s.fill++;
    }
    if (s.fill > limit) {
        int drop = s.fill - limit;
        s.read = (s.read + drop) % kRingFrames;
        s.fill -= drop;
    }
}

// Resamples one rendered frame to the device rate; returns the frames written to out.
int resample(Resampler& rs, const float* left, const float* right, int frames, int16_t* out, int mixRate,
             int deviceRate)
{
    if (deviceRate == mixRate) {
        for (int i = 0; i < frames; i++) {
            out[i * 2] = to_s16(left[i]);
            out[i * 2 + 1] = to_s16(right[i]);
        }
        return frames;
    }
    double step = (double)mixRate / deviceRate;
    int written = 0;
    // Input sample k is the previous frame's last sample for k = 0, else left[k - 1].
    while (rs.pos < frames) {
        int k = (int)rs.pos;
        float f = (float)(rs.pos - k);
        float l0 = k == 0 ? rs.histLeft : left[k - 1];
        float r0 = k == 0 ? rs.histRight : right[k - 1];
        float l1 = left[k];
        float r1 = right[k];
        out[written * 2] = to_s16(l0 + (l1 - l0) * f);
        out[written * 2 + 1] = to_s16(r0 + (r1 - r0) * f);
        written++;
        rs.pos += step;
    }
    rs.pos -= frames;
    rs.histLeft = left[frames - 1];
    rs.histRight = right[frames - 1];
    return written;
}

void thread_main(Run* run)
{
    Shared& s = *gShared;
    const int mixRate = run->mixRate;
    const int blockFrames = run->blockFrames;
    const int deviceRate = run->deviceRate;
    std::vector<float> left(blockFrames), right(blockFrames);
    const int blockDevice = (int)((int64_t)blockFrames * deviceRate / mixRate) + 2;
    std::vector<int16_t> out((blockDevice + 2) * 2);
    const auto period = std::chrono::nanoseconds((int64_t)1000000000 * blockFrames / mixRate);
    Limiter limiter(blockFrames);
    Resampler rs;
    auto next = Clock::now();

    while (gGeneration.load() == run->generation && !port::leaving()) {
        auto now = Clock::now();
        int64_t lastPull = gLastPull.load();
        bool device =
            lastPull != 0 && now - Clock::time_point(Clock::duration(lastPull)) < std::chrono::milliseconds(300);
        int target = std::min(kRingFrames - blockDevice, gLastPullCount.load() + 2 * blockDevice);
        if (device) {
            std::unique_lock<std::mutex> lock(s.mutex);
            if (s.fill >= target) {
                s.cond.wait_for(lock, period);
                continue;
            }
        } else if (port::host_holding()) {
            // The in-game menu is open and the output paused: the music and the movies' sound wait with the game.
            std::unique_lock<std::mutex> lock(s.mutex);
            s.cond.wait_for(lock, period);
            next = Clock::now();
            continue;
        } else if (now < next) {
            std::unique_lock<std::mutex> lock(s.mutex);
            s.cond.wait_until(lock, next);
            continue;
        }

        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        run->render(left.data(), right.data(), blockFrames);
        if (port_mirror_mode()) left.swap(right);
        if (gGeneration.load() != run->generation) {
            break; // stopped while it rendered: the frame belongs to nobody
        }
        limiter.process(left, right);
        int n = resample(rs, left.data(), right.data(), blockFrames, out.data(), mixRate, deviceRate);
        // Without a device nobody drains the buffer: keep only what a device that appears would play first.
        push(out.data(), n, device ? kRingFrames : std::max(target, 2 * blockDevice));

        next += period;
        if (device || Clock::now() - next > period * 4) {
            next = Clock::now() + period;
        }
    }
    run->done.store(true);
}

// Ends the current run: waits up to timeout for its thread, else leaves it behind (it is stuck in a frame, waiting for
// the sound library's mutex; the frame function does nothing once the platform is shut down, and the thread exits
// after it). Game thread, or exit.
void stop_run(std::chrono::milliseconds timeout)
{
    Run* run = gRun;
    if (run == nullptr) return;
    gRun = nullptr;
    gGeneration.fetch_add(1);
    gShared->cond.notify_all();
    auto deadline = Clock::now() + timeout;
    while (!run->done.load() && Clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (run->done.load()) {
        run->thread.join();
        delete run;
    } else {
        run->thread.detach(); // and the Run is left to it
    }
    gRunning.store(false);
}

// At exit (the game may never shut the sound system down): stops the thread, but doesn't wait long for it.
void stop_at_exit()
{
    if (port::threads_stopped()) return; // the module is being unloaded: the thread is gone
    stop_run(std::chrono::milliseconds(100));
}

} // namespace

void output_start(int mixRate, int blockFrames, RenderFn render)
{
    output_stop();
    int rate = port::audio_rate();
    gDeviceRate.store(rate > 0 ? rate : 48000);
    Run* run = new Run;
    run->generation = gGeneration.load();
    run->mixRate = mixRate > 0 ? mixRate : 48000;
    run->blockFrames = std::min(std::max(blockFrames > 0 ? blockFrames : 512, 1), 0x200);
    run->deviceRate = gDeviceRate.load();
    run->render = render;
    gRun = run;
    gRunning.store(true);
    run->thread = port::start_thread([run] { thread_main(run); });
    if (!gAtExit) {
        gAtExit = true;
        atexit(stop_at_exit);
    }
    if (!gAudioStarted) {
        gAudioStarted = true;
        port::start_audio(pull, nullptr);
    }
}

void output_stop()
{
    stop_run(std::chrono::milliseconds(500));
    Shared& s = *gShared;
    std::lock_guard<std::mutex> lock(s.mutex);
    s.read = s.fill = 0;
}

bool output_running()
{
    return gRunning.load();
}

int output_latency_ms()
{
    Shared& s = *gShared;
    int fill;
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        fill = s.fill;
    }
    int rate = gDeviceRate.load();
    return rate > 0 ? (int)((int64_t)(fill + gLastPullCount.load()) * 1000 / rate) : 0;
}

} // namespace port_sound
