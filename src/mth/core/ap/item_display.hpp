#pragma once

#include <cstdint>
#include <iterator>
#include <optional>
#include <string_view>

#include "mth/core/ap/ap_events.hpp"
#include "mth/core/ap/ap_ids.hpp"

namespace mth
{

// The parts of an s_rItems row that decide a pickup's sprite. A string is null when the row has none.
struct ItemRow
{
    int kind{};
    const char *sheet{};
    const char *seq{};
    const char *palette{}; // sprite palette override, set on a few rows only
};

using ItemRowReader = std::optional<ItemRow> (*)(int item_type);

// What a pickup or shop box draws. The strings have static lifetime: the game keeps the sequence pointer for as long as the pickup lives.
struct ItemDisplay
{
    const char *sheet{};
    const char *seq{};
    const char *palette{}; // null = the sheet's own palette
    bool frozen{};         // held on one frame, as the game does for bones and magic. A shop box always holds its first frame.
    // Pixels to move the sprite right and down so it stands where a pickup's does. Menu art puts its origin at a corner or the centre, where pickup art
    // puts it at the bottom centre.
    float dx{};
    float dy{};

    [[nodiscard]] bool same_sprite(const ItemDisplay &o) const
    {
        const auto sv = [](const char *s) { return std::string_view(s != nullptr ? s : ""); };
        return sv(sheet) == sv(o.sheet) && sv(seq) == sv(o.seq) && sv(palette) == sv(o.palette);
    }
};

// Stand-ins for an item with no sprite of its own: another game's item, or one of ours that vanilla never shows as a pickup. The AP sheets ship in the
// mod's data folder; the vanilla parcel covers an install that lacks them, because loading a missing sheet takes the game down.
inline constexpr ItemDisplay kApItemDisplay{"ap/Archipelago/apItem.anb.yc", "idle"};
inline constexpr ItemDisplay kApProgressionDisplay{"ap/Archipelago/apItemProgression.anb.yc", "idle"};
inline constexpr ItemDisplay kFallbackDisplay{"objects/trinketPickup.anb.yc", "idle"};
// One of our traps looks like a bonestone pickup with its shadow colour slightly off, so it passes at a glance. The palette ships with the AP sheets.
inline constexpr ItemDisplay kTrapDisplay{"objects/bonestonePickup.anb.yc", "idle", "ap/bonestoneTrap.pal.yc"};
inline constexpr ItemDisplay kTrapFallbackDisplay{"objects/bonestonePickup.anb.yc", "idle"};
// Abilities have no item form in vanilla; the parcel that vanilla uses for an unidentified trinket stands for them.
inline constexpr ItemDisplay kAbilityDisplay = kFallbackDisplay;

// Our stat cap-ups have no pickup in vanilla, so they borrow the level-up menu's stat icons, and the all-stats one the collection screen's tools icon.
inline constexpr ItemDisplay kStatCapDisplays[kStatCount] = {
    {"UI/HUD/levelUpIcons.anb.yc", "attack", nullptr, true, -8.0f, 0.0f},
    {"UI/HUD/levelUpIcons.anb.yc", "defense", nullptr, true, -8.0f, 0.0f},
    {"UI/HUD/levelUpIcons.anb.yc", "magic", nullptr, true, -8.0f, 0.0f},
};
inline constexpr ItemDisplay kStatCapAllDisplay{"UI/collectionIcons.anb.yc", "underlabUpgrade", nullptr, true, 1.0f, -7.0f};

namespace display_detail
{
inline constexpr int kKindWeapon = 1;
inline constexpr int kKindSidearm = 3;
inline constexpr int kKindMagic = 5;
inline constexpr int kKindTreasure = 6;
inline constexpr int kKindTrinket = 11;
inline constexpr int kKindBonestone = 12;
inline constexpr int kFirstWeaponType = 2;
inline constexpr int kBonestonePickupType = 51;
inline constexpr int kKeyType = 63;
inline constexpr int kTrinketPickupType = 67;
// Item types whose row holds a HUD icon, each with the type whose row holds the same item's pickup sprite.
inline constexpr int kHudToPickupType[][2] = {{88, 102}, {89, 103}, {91, 78}};
inline constexpr float kTrinketIconLift = -2.0f; // trinket icons are drawn 2 px below their origin
inline constexpr const char *kWeaponSheet = "objects/weaponPickups.anb.yc";
inline constexpr const char *kWeaponSeqs[kWeaponFamilyCount] = {"whip", "hammer", "daggers", "buster", "shield"};
// s_rSubWeapons pickup sheets, by item type from kSidearmTypeFirst.
inline constexpr const char *kSidearmSheets[] = {
    "objects/throwingAxePickup.anb.yc",   "objects/throwingKnifePickup.anb.yc",    "objects/warpPortalPickup.anb.yc", "objects/chargeLanternPickup.anb.yc",
    "objects/bucklerDriverPickup.anb.yc", "objects/chemicalClackersPickup.anb.yc", "objects/bicyclePickup.anb.yc",    "objects/hollowersRocksPickup.anb.yc",
    "objects/fogThrowerPickup.anb.yc",    "objects/leashedPhantomPickup.anb.yc",   "objects/mistShiftPickup.anb.yc",  "objects/hauntedUrnPickup.anb.yc",
    "objects/parasolPickup.anb.yc",       "objects/fishingRodPickup.anb.yc",
};

[[nodiscard]] inline constexpr bool has_sprite(const ItemRow &row)
{
    return row.sheet != nullptr && row.seq != nullptr;
}
} // namespace display_detail

// The game item type whose pickup sprite stands for one of this game's AP items, or -1 when it has none (abilities, stat caps, wallet, switches, traps, ropes).
[[nodiscard]] inline constexpr int display_item_type(std::int64_t ap_item)
{
    if (is_vanilla_game_item(ap_item))
        return game_item_type(ap_item);
    if (is_weapon_item(ap_item))
        return weapon_itemtype(weapon_family(ap_item), 1);
    if (is_map_item(ap_item))
        return map_itemtype(1);
    if (is_fishing_rod_item(ap_item))
        return fishing_rod_itemtype(1);
    if (ap_item >= kKearBlockItemBase && ap_item < kAbilityItemBase)
        return display_detail::kKeyType;
    if (ap_item >= kSidearmUnlockItemBase && ap_item < kSidearmUnlockItemBase + kSidearmUnlockCount)
        return kSidearmTypeFirst + static_cast<int>(ap_item - kSidearmUnlockItemBase);
    return -1;
}

// What a pickup shows for an item type. It follows Pickup::Init's selection (HUD rows go to their pickup rows, bonestones to the generic pickup, weapons
// and sidearms to their own sheets) except for trinkets, which show their own icon. nullopt when the type has nothing to draw.
[[nodiscard]] inline std::optional<ItemDisplay> pickup_display_for_type(int item_type, ItemRowReader row_of)
{
    using namespace display_detail;
    for (const auto &[hud, pickup] : kHudToPickupType)
        if (item_type == hud)
        {
            item_type = pickup;
            break;
        }
    std::optional<ItemRow> row = row_of(item_type);
    if (!row)
        return std::nullopt;
    if (row->kind == kKindWeapon)
    {
        const int family = (item_type - kFirstWeaponType) / kWeaponTiers;
        if (family < 0 || family >= kWeaponFamilyCount)
            return std::nullopt;
        return ItemDisplay{kWeaponSheet, kWeaponSeqs[family]};
    }
    if (row->kind == kKindSidearm)
    {
        const int idx = item_type - kSidearmTypeFirst;
        if (idx < 0 || idx >= static_cast<int>(std::size(kSidearmSheets)))
            return std::nullopt;
        return ItemDisplay{kSidearmSheets[idx], "idle"};
    }
    // Vanilla hides which trinket a pickup is behind the generic parcel. Each trinket's menu icon is shown instead, lifted to stand on the pickup's spot.
    if (row->kind == kKindTrinket && has_sprite(*row))
        return ItemDisplay{row->sheet, row->seq, nullptr, true, 0.0f, kTrinketIconLift};
    if (row->kind == kKindTrinket || row->kind == kKindBonestone)
    {
        row = row_of(row->kind == kKindTrinket ? kTrinketPickupType : kBonestonePickupType);
        if (!row)
            return std::nullopt;
    }
    if (!has_sprite(*row))
        return std::nullopt;
    return ItemDisplay{row->sheet, row->seq, row->palette, row->kind == kKindMagic || row->kind == kKindTreasure};
}

// What a shop box draws for an item type: the row's own icon, or the pickup sheet for a weapon or sidearm.
[[nodiscard]] inline std::optional<ItemDisplay> icon_display_for_type(int item_type, ItemRowReader row_of)
{
    const std::optional<ItemRow> row = row_of(item_type);
    if (!row)
        return std::nullopt;
    if (row->kind == display_detail::kKindWeapon || row->kind == display_detail::kKindSidearm)
        return pickup_display_for_type(item_type, row_of);
    if (!display_detail::has_sprite(*row))
        return std::nullopt;
    return ItemDisplay{row->sheet, row->seq, row->palette, true};
}

enum class DisplaySurface
{
    World, // a pickup on the ground
    Icon,  // a shop box
};

// The AP logo, with the arrow variant for progression.
[[nodiscard]] inline constexpr ItemDisplay ap_logo(unsigned item_flags, bool ap_sheets_available)
{
    if (!ap_sheets_available)
        return kFallbackDisplay;
    return (item_flags & kItemFlagProgression) != 0 ? kApProgressionDisplay : kApItemDisplay;
}

// What to draw for an item the server placed at one of our locations. Item ids are unique only within a game, so the receiving game is part of the key.
// Another game's items draw the AP logo.
[[nodiscard]] inline ItemDisplay choose_item_display(std::string_view receiver_game, std::int64_t ap_item, unsigned item_flags, bool ap_sheets_available,
                                                     ItemRowReader row_of, DisplaySurface surface)
{
    if (receiver_game != kGameName)
        return ap_logo(item_flags, ap_sheets_available);
    if (is_trap_item(ap_item))
        return ap_sheets_available ? kTrapDisplay : kTrapFallbackDisplay;
    if (ap_item >= kAbilityItemBase && ap_item < kBlockerItemBase)
        return kAbilityDisplay;
    if (is_stat_cap_all_item(ap_item))
        return kStatCapAllDisplay;
    if (is_stat_cap_item(ap_item))
        return kStatCapDisplays[stat_cap_item_stat(ap_item)];
    if (const int type = display_item_type(ap_item); type >= 0)
        if (const auto display = surface == DisplaySurface::World ? pickup_display_for_type(type, row_of) : icon_display_for_type(type, row_of))
            return *display;
    return ap_logo(item_flags, ap_sheets_available);
}

// Chest body colour by what the server placed inside, as 0xRRGGBB from the game's master palette. Filler keeps the vanilla colour.
inline constexpr std::uint32_t kChestColorProgression = 0xcc69e4;
inline constexpr std::uint32_t kChestColorUseful = 0x1880f8;
inline constexpr std::uint32_t kChestColorTrap = 0xf80828;
inline constexpr std::uint32_t kChestColorFiller = 0x6264dc;

[[nodiscard]] inline constexpr std::uint32_t chest_color(std::string_view receiver_game, std::int64_t ap_item, unsigned item_flags)
{
    // One of our traps hides as a bonestone, which the world places as filler, so its chest must not give it away.
    if (receiver_game == kGameName && is_trap_item(ap_item))
        return kChestColorFiller;
    if ((item_flags & kItemFlagProgression) != 0)
        return kChestColorProgression;
    if ((item_flags & kItemFlagUseful) != 0)
        return kChestColorUseful;
    if ((item_flags & kItemFlagTrap) != 0)
        return kChestColorTrap;
    return kChestColorFiller;
}

} // namespace mth
