#include "mth/features/item_visuals.hpp"

#include <optional>
#include <string>

#include "mod/mod_api.hpp"
#include "mth/core/ap/ap_ids.hpp"
#include "mth/core/ap/item_display.hpp"
#include "mth/core/game/bone_locations.hpp"
#include "mth/core/game/game_layout.hpp"
#include "mth/core/game/game_symbols.hpp"
#include "mth/features/game_table_access.hpp"
#include "mth/features/name_key.hpp"
#include "pal/pal_game.hpp"
#include "pal/pal_log.hpp"
#include "pal/pal_mem.hpp"
#include "pal/pal_module.hpp"
#include "pal/scoped_hook.hpp"

namespace mth::item_visuals
{

namespace
{

const ScoutStore *g_scouts = nullptr;

inline constexpr float kWorldUnitsPerPixel = 0.1f;

using PaletteInitFn = void (*)(void *palette_component, void *palette);

// ycPaletteComponent::Init, or null on a build where it cannot be found. Without it a palette component would keep the texture that a sheet swap frees,
// so pickups and shop boxes stay vanilla.
PaletteInitFn palette_component_init_fn()
{
    static const PaletteInitFn fn = []
    {
        const auto found = reinterpret_cast<PaletteInitFn>(pal::resolve_game_symbol(sym::palette_component_init));
        if (found == nullptr)
            pal::logf(pal::LogLevel::Warn, "item visuals: ycPaletteComponent::Init not found; pickups and shop boxes keep their vanilla sprites");
        return found;
    }();
    return fn;
}

// Checked once: the availability call blocks on the load and keeps its file reference.
bool ap_sheets_available()
{
    static const bool available = []
    {
        const bool ok = mod::data_file_available(kApItemDisplay.sheet) && mod::data_file_available(kApProgressionDisplay.sheet) &&
                        mod::data_file_available(kTrapDisplay.palette);
        if (!ok)
            pal::logf(pal::LogLevel::Warn, "item visuals: AP item files missing from the mod's data folder; using vanilla sprites instead");
        return ok;
    }();
    return available;
}

ItemDisplay display_for(const ScoutedItem &item, DisplaySurface surface)
{
    return choose_item_display(g_scouts->player_game(item.player), item.item, item.flags, ap_sheets_available(), &tables::sprite_row, surface);
}

void rebind_palette(void *palette_component, void *anim)
{
    if (void *palette = mod::game_anim_palette(anim); palette_component != nullptr && palette != nullptr)
        palette_component_init_fn()(palette_component, palette);
}

// 0xRRGGBB as the game packs a colour: red in the low byte, alpha opaque.
constexpr std::uint32_t packed_color(std::uint32_t rgb)
{
    return ((rgb >> 16) & 0xffu) | (rgb & 0xff00u) | ((rgb & 0xffu) << 16) | 0xff000000u;
}

// ---- shop boxes ----

void (*g_orig_shop_item_refresh)(void *) = nullptr;
[[clang::no_destroy]] pal::ScopedHook g_shop_item_refresh_hook;

// Refresh rebuilds the box icon from the vanilla item on every call, so the placed item's sheet is loaded over it each time. The named ShopItemRefresh
// hook in location_hooks.cpp fires inside the original, so the stock read below is the one it replayed.
void repl_shop_item_refresh(void *shop_item)
{
    g_orig_shop_item_refresh(shop_item);
    void *def = pal::at<void *>(shop_item, layout::kShopItemDefOff);
    void *icon = pal::at<void *>(shop_item, layout::kShopItemIconOff);
    if (g_scouts == nullptr || def == nullptr || icon == nullptr || pal::at<unsigned char>(shop_item, layout::kShopItemVisibleOff) == 0)
        return;
    // A sold-out box shows the game's empty marker.
    if (pal::at<int>(shop_item, layout::kShopItemStockOff) == 0 && (pal::at<unsigned>(def, layout::kShopDefFlagsOff) & 1u) == 0)
        return;
    const int loc_idx = pal::at<int>(def, layout::kShopDefLocOff);
    const std::optional<ScoutedItem> item = loc_idx >= 0 ? g_scouts->find(ap_loc_id(loc_idx)) : std::nullopt;
    // The sheet load frees the icon's palette texture, so the palette component must be rebound to the new one.
    if (!item || palette_component_init_fn() == nullptr || mod::game_anim_palette(icon) == nullptr)
        return;
    const ItemDisplay display = display_for(*item, DisplaySurface::Icon);
    const auto vanilla = icon_display_for_type(pal::at<int>(shop_item, layout::kShopBoxItemTypeOff), &tables::sprite_row);
    if (vanilla && vanilla->same_sprite(display))
        return;

    if (!pal::cutter_anim_load(icon, display.sheet))
        return;
    if (display.palette != nullptr)
        mod::game_anim_set_palette_file(icon, display.palette);
    mod::palette_set_group(mod::game_anim_palette(icon), layout::kShopIconPaletteGroup);
    rebind_palette(pal::at<void *>(shop_item, layout::kShopItemPaletteComponentOff), icon);
    // Refresh resets the icon offset on every call, so the adjustment does not accumulate.
    pal::at<float>(shop_item, layout::kShopItemIconOffsetOff) += display.dx * kWorldUnitsPerPixel;
    pal::at<float>(shop_item, layout::kShopItemIconOffsetOff + sizeof(float)) -= display.dy * kWorldUnitsPerPixel;
    // Box icons hold their first frame.
    mod::game_anim_play(icon, display.seq, -1, 0.0f, true);
    if (mod::game_anim_num_seq_frames(icon) == 0)
    {
        // The load left the icon with no sequence, which the game would index out of bounds; a second Refresh puts the vanilla icon back.
        pal::logf(pal::LogLevel::Error, "item visuals: sheet %s has no sequence %s; shop box keeps its vanilla icon", display.sheet, display.seq);
        g_orig_shop_item_refresh(shop_item);
    }
}

// ---- chests ----

inline constexpr const char *kTreasureChestSheet = "objects/treasureChest.anb.yc";

// The AP location of a chest's contents, or -1: an empty chest, one holding an enemy, or a pickup that is no location.
std::int64_t chest_contents_location(void *chest)
{
    void *spawn_point = component_spawn_point(chest);
    void *child = spawn_point != nullptr ? pal::at<void *>(spawn_point, layout::kSpawnPointChildOff) : nullptr;
    if (child == nullptr || pal::at<int>(child, layout::kSpawnPointTypeOff) != layout::kEntityTypePickup)
        return -1;
    const std::uint64_t key = object_name_key(child);
    if (key == 0)
        return -1;
    if (const int slot = tables::collection_slot_for_name_key(key); slot >= 0)
        return ap_loc_id(slot);
    const BoneRow *bone = find_bone(key);
    return bone != nullptr ? bone_location_id(*bone) : -1;
}

// The game has a tower variant of very few sheets, so such a component keeps its vanilla sprite.
bool wants_tower_sheet(unsigned flags)
{
    return (flags & layout::kComponentInTowerFlag) != 0 && (flags & layout::kComponentTowerScrollFlags) != 0 && (flags & layout::kComponentTowerSheetFlag) != 0;
}

} // namespace

void install(const ScoutStore *scouts)
{
    g_scouts = scouts;
    if (scouts == nullptr)
        return;
    g_shop_item_refresh_hook = pal::ScopedHook(sym::shop_item_refresh, &repl_shop_item_refresh, &g_orig_shop_item_refresh, "ShopItem::Refresh");
    if (!g_shop_item_refresh_hook.installed())
        pal::logf(pal::LogLevel::Warn, "item visuals: ShopItem::Refresh not hooked; shop boxes keep their vanilla icons");
}

void apply_pickup(void *pickup, std::int64_t location)
{
    const std::optional<ScoutedItem> item = g_scouts != nullptr ? g_scouts->find(location) : std::nullopt;
    const unsigned flags = pal::at<unsigned>(pickup, layout::kPickupKilledFlagOff);
    if (!item || (flags & 1u) != 0 || wants_tower_sheet(flags))
        return;
    const ItemDisplay display = display_for(*item, DisplaySurface::World);
    const auto vanilla = pickup_display_for_type(pal::at<int>(pickup, layout::kPickupItemTypeOff), &tables::sprite_row);
    if (vanilla && vanilla->same_sprite(display))
        return;

    void *anim = pal::at<void *>(pickup, layout::kGameComponentAnimOff);
    void *palette_component = pal::at<void *>(pickup, layout::kPickupPaletteComponentOff);
    if (anim == nullptr || palette_component_init_fn() == nullptr || mod::game_anim_palette(anim) == nullptr || !mod::game_anim_init(anim, display.sheet))
        return;
    if (display.palette != nullptr)
        mod::game_anim_set_palette_file(anim, display.palette);
    rebind_palette(palette_component, anim);
    mod::game_anim_play(anim, display.seq, -1, display.frozen ? 0.0f : 1.0f, true);
    // A sequence name the sheet lacks leaves the anim with no sequence, which the game indexes out of bounds.
    if (mod::game_anim_num_seq_frames(anim) == 0)
    {
        pal::logf(pal::LogLevel::Error, "item visuals: sheet %s has no sequence %s; drawing the fallback", display.sheet, display.seq);
        mod::game_anim_init(anim, kFallbackDisplay.sheet);
        rebind_palette(palette_component, anim);
        mod::game_anim_play(anim, kFallbackDisplay.seq, -1, 1.0f, true);
        pal::at<const char *>(pickup, layout::kPickupSeqNameOff) = kFallbackDisplay.seq;
        return;
    }
    if (mod::Transform local; (display.dx != 0.0f || display.dy != 0.0f) && mod::game_anim_local_transform(anim, local))
    {
        local.t[0] += display.dx * kWorldUnitsPerPixel;
        local.t[1] -= display.dy * kWorldUnitsPerPixel;
        mod::set_game_anim_local_transform(anim, local);
    }
    // Pickup::InitState and UpdateState replay the sequence from this pointer.
    pal::at<const char *>(pickup, layout::kPickupSeqNameOff) = display.seq;
    pal::logf(pal::LogLevel::Debug, "item visuals: location %lld item %lld (slot %d) drawn as %s:%s", static_cast<long long>(location),
              static_cast<long long>(item->item), item->player, display.sheet, display.seq);
}

void apply_chest(void *chest)
{
    // The hook also fires for a chest that was opened before and is being torn down.
    if (g_scouts == nullptr || chest == nullptr || (pal::at<unsigned>(chest, layout::kPickupKilledFlagOff) & 1u) != 0)
        return;
    void *anim = pal::at<void *>(chest, layout::kGameComponentAnimOff);
    if (anim == nullptr)
        return;
    const std::int64_t location = chest_contents_location(chest);
    const std::optional<ScoutedItem> item = location >= 0 ? g_scouts->find(location) : std::nullopt;
    if (!item)
        return; // not one of ours to describe: leave the vanilla look

    unsigned char &trinket_style = pal::at<unsigned char>(chest, layout::kChestTrinketStyleOff);
    if (trinket_style != 0)
    {
        // Both chest sheets define the same sequences, so the one playing carries over.
        const std::string seq(mod::game_anim_seq_name(anim));
        if (!mod::game_anim_init(anim, kTreasureChestSheet))
            return;
        mod::game_anim_play(anim, seq.c_str(), -1, 1.0f, true);
        if (mod::game_anim_num_seq_frames(anim) == 0)
            mod::game_anim_play(anim, "idle", -1, 1.0f, true);
        trinket_style = 0; // or the break particles come from the trinket sheet with this sheet's palette
    }
    // The chest owns its palette texture, and nothing rewrites it later.
    const std::uint32_t rgb = chest_color(g_scouts->player_game(item->player), item->item, item->flags);
    mod::palette_write_index(mod::game_anim_palette(anim), layout::kChestBodyPaletteIndex, packed_color(rgb));
    pal::logf(pal::LogLevel::Debug, "item visuals: chest for location %lld coloured %06x", static_cast<long long>(location), rgb);
}

} // namespace mth::item_visuals
