// Copied from games/ssx3/port/core/workers.h.
// A few threads that share out a loop's work (the renderer's per-vertex maths).
#pragma once

#include <stddef.h>

namespace ssx::online::ssx3::game::port {

// Calls run(context, i) for every i below count, on this thread and the workers, and returns when all are done. The
// calls may run in any order and at the same time. One loop at a time, from one thread.
void run_parallel(int count, void (*run)(void* context, int index), void* context);

template <class F>
void parallel_for(int count, F&& body)
{
    run_parallel(
        count, [](void* context, int index) { (*static_cast<F*>(context))(index); }, &body);
}

} // namespace ssx::online::ssx3::game::port
