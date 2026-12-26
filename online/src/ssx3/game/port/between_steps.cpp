// SSX Online's own (between_steps.h).
#include "port/between_steps.h"

#include <math.h>
#include <string.h>

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "common.h"
#include "visualfx/boardtrailfx.h"

namespace ssx::online::ssx3::game::port {

namespace {

struct Moving {
    unsigned step = 0;             // the one `now` is of
    bool followed = false;         // `before` is of the step before that
    std::vector<t4Matrix> before, now;
};

std::unordered_map<const void*, Moving> g_moving;
unsigned g_step = 1;

const unsigned kForget = 600;      // steps not drawn for
const float kPutElsewhere = 1500.0f; // cm in a step

// Whether it can have got from one to the other by moving.
bool moved_there(const t4Matrix& a, const t4Matrix& b)
{
    for (int k = 0; k < 3; k++) {
        if (!(fabsf(a.Matrix.M[3][k] - b.Matrix.M[3][k]) <= kPutElsewhere)) return false;
        // Turned by no more than a quarter: halfway of more isn't between them.
        float along = 0.0f;
        for (int c = 0; c < 3; c++) along += a.Matrix.M[k][c] * b.Matrix.M[k][c];
        if (!(along >= 0.0f)) return false;
    }
    return true;
}

} // namespace

void world_stepped()
{
    if (++g_step % kForget == 0) {
        std::erase_if(g_moving, [](const auto& m) { return g_step - m.second.step > kForget; });
    }
}

const t4Matrix* between_steps(const void* of, const t4Matrix* now, int count)
{
    if (!now || count <= 0) return now;
    Moving& m = g_moving[of];
    if (m.step != g_step || (int)m.now.size() != count) {
        m.followed = m.step + 1 == g_step && (int)m.now.size() == count;
        m.before.swap(m.now);
        m.now.assign(now, now + count);
        m.step = g_step;
    }
    const float part = gBoardTrailBetween;
    if (!m.followed || part >= 1.0f || memcmp(m.before.data(), now, count * sizeof(t4Matrix)) == 0) return now;
    static std::vector<t4Matrix> shown;
    shown.resize(count);
    for (int i = 0; i < count; i++) {
        const t4Matrix &a = m.before[i], &b = now[i];
        if (!moved_there(a, b)) {
            shown[i] = b;
            continue;
        }
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) shown[i].Matrix.M[r][c] = a.Matrix.M[r][c] + (b.Matrix.M[r][c] - a.Matrix.M[r][c]) * part;
        }
    }
    return shown.data();
}

} // namespace ssx::online::ssx3::game::port
