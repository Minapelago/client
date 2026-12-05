#include "mth/features/rope_shuffle.hpp"

#include <algorithm>
#include <vector>

#include "mod/mod_api.hpp"
#include "mth/core/game/game_symbols.hpp"
#include "pal/pal_layout.hpp"
#include "pal/pal_log.hpp"
#include "pal/pal_module.hpp"
#include "pal/scoped_hook.hpp"

namespace
{

const mth::RopeShuffle *g_ropes = nullptr;
void (*g_orig_update_state)(void *) = nullptr;
[[clang::no_destroy]] pal::ScopedHook g_update_state_hook;

void repl_update_state(void *self)
{
    if (self != nullptr && g_ropes != nullptr)
        g_ropes->before_update_state(static_cast<char *>(self) - pal::layout::kRopeStateMachineBaseAdjust);
    if (g_orig_update_state != nullptr)
        g_orig_update_state(self);
}

} // namespace

namespace mth
{

void install_rope_shuffle_hook(RopeShuffle &ropes)
{
    g_ropes = &ropes;
    ropes.set_ref_save_data(reinterpret_cast<RopeShuffle::RefSaveDataFn>(pal::resolve_game_symbol(sym::spawn_point_ref_save_data)));
    g_update_state_hook = pal::ScopedHook(sym::climbing_rope_update_state, &repl_update_state, &g_orig_update_state, "ClimbingRope::UpdateState");
}

void log_room_ropes()
{
    void *world = mod::player_world();
    // The world's "Rope" list holds every live ClimbingRope. The fill call counts again, so the read is clamped to the first count.
    std::vector<void *> ropes(mod::world_entity_list(world, "Rope", nullptr, 0), nullptr);
    ropes.resize(std::min(ropes.size(), mod::world_entity_list(world, "Rope", ropes.data(), ropes.size())));
    int shown = 0;
    for (void *rope : ropes)
    {
        const int index = rope != nullptr ? rope_index_for_key(component_name_key(rope)) : -1;
        if (index < 0)
            continue;
        const bool enabled = pal::at<std::uint8_t>(rope, layout::kRopeEnabledOff) != 0;
        pal::logf(pal::LogLevel::Info, "rope item %lld: %s", static_cast<long long>(kRopeItemBase + index), enabled ? "open" : "locked");
        ++shown;
    }
    if (shown == 0)
        pal::logf(pal::LogLevel::Info, "no shuffled rope in this room");
}

} // namespace mth
