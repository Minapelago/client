#pragma once

#include <cstdint>

#include "mth/core/ap/scout_store.hpp"

// Shows what the server placed at a location in place of the vanilla item: on world pickups, in shop boxes and through chest colour. Only what is drawn
// changes; item types, locations and hitboxes stay vanilla. Each entry point does nothing for a location that has not been scouted.
namespace mth::item_visuals
{

// `scouts` may be null and must outlive the hooks. Installs the shop box detour.
void install(const ScoutStore *scouts);

// Redraws a pickup that Pickup::Init just built as the item at `location`.
void apply_pickup(void *pickup, std::int64_t location);

// From the ChestConstruct hook: a chest whose contents are a scouted location gets the treasure-chest look, coloured by the item's classification.
void apply_chest(void *chest);

} // namespace mth::item_visuals
