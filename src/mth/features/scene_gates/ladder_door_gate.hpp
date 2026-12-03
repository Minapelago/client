#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "mod/mod_api.hpp"
#include "mth/core/game/game_layout.hpp"

namespace mth
{

// Closes the doors that put the player straight onto a rope (the Septemburg well, the train roof hatch) while Climb is blocked. The game retries that
// attach every frame with no other way out of the door state, so the RopeClimbStart gate alone froze the player there (bug-reports#3).
//
// Doors are rebuilt enabled on every room entry, hence the per-tick write. Bosses close doors through the same byte, so it reopens doors only in a world
// where it closed one.
class LadderDoorGate
{
  public:
    void tick(bool climb_blocked) // game thread
    {
        if (!climb_blocked && !closed_)
            return;
        void *world = mod::player_world();
        doors_.assign(mod::world_entity_list(world, "WarpDoor", nullptr, 0), nullptr);
        // The fill call re-counts; a spawn between the calls must not make us read past what was written.
        const std::size_t n = std::min(doors_.size(), mod::world_entity_list(world, "WarpDoor", doors_.data(), doors_.size()));
        for (std::size_t i = 0; i < n; ++i)
        {
            auto *door = static_cast<unsigned char *>(doors_[i]);
            if (door == nullptr || *reinterpret_cast<const int *>(door + layout::kWarpDoorWarpTypeOff) != layout::kWarpTypeOntoRope)
                continue;
            door[layout::kWarpDoorEnabledOff] = climb_blocked ? 0 : 1;
            closed_ = true;
        }
        if (!climb_blocked)
            closed_ = false;
    }

    void on_world_destroy()
    {
        closed_ = false;
    }

  private:
    std::vector<void *> doors_; // scratch; no pointer is read across ticks
    bool closed_{false};
};

} // namespace mth
