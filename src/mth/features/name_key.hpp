#pragma once

#include <cstdint>

#include "mth/core/game/game_layout.hpp"

namespace mth
{

// Name-hash reads for the live-object collection-slot resolves (KeyBlock, KeyBlockChain, locked Chest), mirroring the game's own walk. Feed the result to
// tables::collection_slot_for_name_key.

// A spawn point's name hash: the direct u64, else the shared descriptor it points at. 0 = none.
[[nodiscard]] inline std::uint64_t object_name_key(void *obj)
{
    if (obj == nullptr)
        return 0;
    const std::uint64_t key = *reinterpret_cast<std::uint64_t *>(static_cast<char *>(obj) + layout::kSpawnPointNameKeyOff);
    if (key != 0)
        return key;
    void *descriptor = *reinterpret_cast<void **>(obj);
    return descriptor != nullptr ? *reinterpret_cast<std::uint64_t *>(static_cast<char *>(descriptor) + 0x28) : 0;
}

// The spawn point a component hangs off, through its entity ref (+0xa8 -> +0x40). Caller null-checks `self`; null when a hop is.
[[nodiscard]] inline void *component_spawn_point(void *self)
{
    void *entity = *reinterpret_cast<void **>(static_cast<char *>(self) + layout::kKeyBlockEntityRefOff);
    return entity != nullptr ? *reinterpret_cast<void **>(static_cast<char *>(entity) + layout::kEntitySpawnPointOff) : nullptr;
}

// The name hash of a component's spawn point.
[[nodiscard]] inline std::uint64_t component_name_key(void *self)
{
    return object_name_key(component_spawn_point(self));
}

} // namespace mth
