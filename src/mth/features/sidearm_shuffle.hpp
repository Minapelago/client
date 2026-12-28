#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "mth/core/ap/ap_ids.hpp"
#include "mth/core/ap/ap_state.hpp"

namespace mth
{

// Sidearm shuffle: a sidearm cannot be picked up or bought until its own AP item arrives. LocationHooks asks locked() when a pickup spawns and when a shop box
// refreshes. The locks are rebuilt from the received items every tick, so they need no save data. The Fishing Rod has its own items and is never locked.
class SidearmShuffle
{
  public:
    // Dev console switch. Once set it overrides the seed's option.
    void set_console_shuffle(bool on)
    {
        console_shuffle_ = on;
    }

    // enforce: same condition as the ability gates, a session on its own save or the console offline.
    void tick(const ApState &state, bool enforce) // game thread
    {
        active_ = enforce && console_shuffle_.value_or(state.authenticated() && state.config().sidearm_shuffle);
        received_.reset();
        for (const auto &it : state.received_items())
            if (const std::int64_t i = it.item_id - kSidearmUnlockItemBase; i >= 0 && i < kSidearmUnlockCount)
                received_.set(static_cast<std::size_t>(i));
    }

    [[nodiscard]] bool locked(int item_type) const // game thread
    {
        const int i = item_type - kSidearmTypeFirst;
        return active_ && i >= 0 && i < kSidearmUnlockCount && !received_.test(static_cast<std::size_t>(i));
    }

  private:
    std::bitset<kSidearmUnlockCount> received_;
    std::optional<bool> console_shuffle_;
    bool active_{false};
};

} // namespace mth
