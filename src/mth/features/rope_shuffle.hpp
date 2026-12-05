#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "mod/mod_api.hpp"
#include "mth/core/ap/ap_ids.hpp"
#include "mth/core/ap/ap_state.hpp"
#include "mth/core/game/game_layout.hpp"
#include "mth/core/game/rope_table.hpp"
#include "mth/features/name_key.hpp"
#include "pal/pal_mem.hpp"

namespace mth
{

// Rope shuffle: each rope and ladder in kRopeNameKeys stays hidden and inert until its own AP item arrives. The lock is written into the rope object
// every frame from the received items, so it needs no save data and covers a rope rebuilt on room entry. Dropping a coiled rope is the one saved
// effect, through the game's own per-rope value.
// Independent of the Climb ability (rope_rando), which blocks every rope at once.
class RopeShuffle
{
  public:
    // Dev console switch. Once set it overrides the seed's option.
    void set_console_shuffle(bool on)
    {
        console_shuffle_ = on;
    }

    // SpawnPoint::RefSaveData: the spawn point's float in the save slot, created on first use. Null leaves a dropped rope unsaved.
    using RefSaveDataFn = float *(*)(void *spawn_point, int);
    void set_ref_save_data(RefSaveDataFn fn)
    {
        ref_save_data_ = fn;
    }

    // enforce: same condition as the ability gates, a session on its own save or the console offline.
    void tick(const ApState &state, bool enforce) // game thread
    {
        active_ = enforce && console_shuffle_.value_or(state.authenticated() && state.config().rope_shuffle);
        received_.reset();
        for (const auto &it : state.received_items())
            if (const std::int64_t i = it.item_id - kRopeItemBase; i >= 0 && i < kRopeCount)
                received_.set(static_cast<std::size_t>(i));
    }

    // Runs before ClimbingRope::UpdateState, which the game calls every frame for every live rope, hidden ones included.
    void before_update_state(void *rope) const // game thread
    {
        const int index = rope_index_for_key(component_name_key(rope));
        if (index < 0)
            return;
        if (active_ && !received_.test(static_cast<std::size_t>(index)))
        {
            hide(rope);
            return;
        }
        unlock(rope);
        if (active_)
            uncoil(rope);
    }

  private:
    static void hide(void *rope)
    {
        pal::at<std::uint8_t>(rope, layout::kRopeEnabledOff) = 0;
        if (pal::at<int>(rope, layout::kRopeStateOff) != layout::kRopeStateHidden)
        {
            pal::at<int>(rope, layout::kRopeNextStateOff) = layout::kRopeStateHidden;
            pal::at<std::uint8_t>(rope, layout::kRopeStatePendingOff) = 1;
        }
    }

    // The hidden state goes back to idle once the enabled byte is set.
    static void unlock(void *rope)
    {
        pal::at<std::uint8_t>(rope, layout::kRopeEnabledOff) = 1;
    }

    // Drops a coiled rope whose item has arrived. The idle state lowers the segments once the uncoiled flag is set, and the saved 1.0 makes the
    // constructor build the rope dropped. The game's rope_release sound is not played.
    void uncoil(void *rope) const
    {
        if (pal::at<std::uint8_t>(rope, layout::kRopeUncoiledOff) != 0)
            return;
        // only the idle state drops segments; a rope just unlocked is still hidden for a frame
        if (pal::at<int>(rope, layout::kRopeStateOff) != layout::kRopeStateIdle)
            return;
        if (pal::at<int>(rope, layout::kRopeLadderOff) == 1) // a ladder has no "uncoiled" anim
            return;
        pal::at<std::uint8_t>(rope, layout::kRopeUncoiledOff) = 1;
        mod::game_anim_play(pal::at<void *>(rope, layout::kRopeAnimOff), "uncoiled", -1, 1.0f, false);
        void *spawn_point = component_spawn_point(rope);
        if (ref_save_data_ != nullptr && spawn_point != nullptr)
            if (float *saved = ref_save_data_(spawn_point, 0))
                *saved = 1.0f;
    }

    std::bitset<kRopeCount> received_;
    RefSaveDataFn ref_save_data_{nullptr};
    std::optional<bool> console_shuffle_;
    bool active_{false};
};

// Detours ClimbingRope::UpdateState to run ropes.before_update_state first, and gives ropes SpawnPoint::RefSaveData. If UpdateState does not resolve,
// the hook warns and every rope stays vanilla.
void install_rope_shuffle_hook(RopeShuffle &ropes);

// Dev console: logs each shuffled rope in the player's room with its item id and whether it is open or locked.
void log_room_ropes(); // game thread

} // namespace mth
