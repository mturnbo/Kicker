#pragma once

#include <atomic>
#include <memory>
#include <vector>

#include "Sample.h"

namespace chopper
{
// Hands the current sample to the audio thread without locks or allocation there, and frees a replaced sample
// only once the audio thread has moved on from it.
//
// The audio thread calls acquire() at the start of each block and uses the pointer it returns for that block.
// The message or loader thread calls publish() and collectGarbage(); callers serialise those calls themselves.
class SampleHandoff
{
public:
    // Audio thread. The returned sample stays alive at least until the next acquire().
    const Sample* acquire() noexcept
    {
        // Mark the pointer as in use, then check it is still the published one; otherwise it may already be
        // queued for freeing, so try again with the newer one.
        for (;;)
        {
            const Sample* current = published.load();
            inUse.store (current);
            if (published.load() == current)
                return current;
        }
    }

    void publish (std::shared_ptr<const Sample> sample)
    {
        if (sample.get() == published.load())
            return;
        published.store (sample.get());
        owned.push_back (std::move (sample));
        collectGarbage();
    }

    // Frees replaced samples the audio thread is no longer using.
    void collectGarbage()
    {
        const Sample* current = published.load();
        const Sample* busy = inUse.load();
        std::erase_if (owned, [&] (const auto& sample) { return sample.get() != current && sample.get() != busy; });
    }

    size_t numOwned() const { return owned.size(); }

private:
    std::atomic<const Sample*> published { nullptr };
    std::atomic<const Sample*> inUse { nullptr };
    std::vector<std::shared_ptr<const Sample>> owned;
};
}
