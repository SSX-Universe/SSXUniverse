// The port's loops shared out over threads (games/ssx3/port/core/workers.h). TODO(drawing): on this thread for now.
#pragma once

namespace ssx::online::ssx3::game::port {

template <class F>
void parallel_for(int count, F&& body)
{
    for (int i = 0; i < count; i++) body(i);
}

} // namespace ssx::online::ssx3::game::port
