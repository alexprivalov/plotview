#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "rust/cxx.h"

namespace pv {

// Receives a job from Job::send(). Methods are called only on the thread running send().
class Sink {
public:
    std::function<void(rust::Slice<const uint8_t>)> onWrite; // throw to abort the send
    std::function<void(size_t sent, size_t total)> onProgress;
    std::atomic<bool> cancel { false }; // set from any thread

    void write(rust::Slice<const uint8_t> chunk)
    {
        if (onWrite) {
            onWrite(chunk);
        }
    }
    void progress(size_t sent, size_t total)
    {
        if (onProgress) {
            onProgress(sent, total);
        }
    }
    bool cancelled() const { return cancel.load(); }
};

} // namespace pv
