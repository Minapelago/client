#include <map>

#include <catch2/catch_test_macros.hpp>

#include "mth/core/ap/item_display.hpp"

namespace
{

using mth::ItemRow;

// A cut-down s_rItems with the rows the cases need, copied from the game's table. A string the row lacks is null, as tables::sprite_row reads it.
std::optional<ItemRow> row_of(int type)
{
    static const std::map<int, ItemRow> rows = {
        {5, {1, "UI/HUD/equipmentIcons.anb.yc", "hammer", nullptr}},
        {22, {3, "UI/HUD/equipmentIcons.anb.yc", "throwingKnife", nullptr}},
        {35, {4, "objects/healthPickup.anb.yc", "idle", "palettes/pickup/healthPickup_yellow.pal.yc"}},
        {41, {6, "objects/bones.anb.yc", "small", nullptr}},
        {0x33, {12, "objects/bonestonePickup.anb.yc", "idle", nullptr}},
        {54, {12, "UI/HUD/bonestoneIcons.anb.yc", "chip", nullptr}},
        {63, {8, "objects/key.anb.yc", "Default", nullptr}},
        {0x43, {7, "objects/trinketPickup.anb.yc", "idle", nullptr}},
        {75, {9, "objects/mapPickup.anb.yc", "idle", nullptr}},
        {110, {11, "UI/HUD/trinketIcons.anb.yc", "someTrinket", nullptr}},
        {0x66, {9, "objects/fishingRaftPickup.anb.yc", "idle", nullptr}},
        {0x58, {9, "UI/HUD/equipmentIcons.anb.yc", "raft", nullptr}},
        {120, {16, nullptr, nullptr, nullptr}},
    };
    const auto it = rows.find(type);
    return it != rows.end() ? std::optional<ItemRow>(it->second) : std::nullopt;
}

// A filler item, with the AP sheets installed.
mth::ItemDisplay choose(std::string_view game, std::int64_t item)
{
    return mth::choose_item_display(game, item, 0u, true, row_of, mth::DisplaySurface::World);
}

std::string_view sheet(const mth::ItemDisplay &d)
{
    return d.sheet;
}

std::string_view seq(const mth::ItemDisplay &d)
{
    return d.seq;
}

// The chest colour for another game's item with these flags.
std::uint32_t chest(unsigned flags)
{
    return mth::chest_color("Tunic", 41, flags);
}

} // namespace

TEST_CASE("item_display: one of our items draws as its vanilla pickup", "[mth][item_display]")
{
    const auto bones = choose(mth::kGameName, mth::ap_item_id(41));
    REQUIRE(sheet(bones) == "objects/bones.anb.yc");
    REQUIRE(seq(bones) == "small");
    REQUIRE(bones.frozen);

    const auto health = choose(mth::kGameName, mth::ap_item_id(35));
    REQUIRE(sheet(health) == "objects/healthPickup.anb.yc");
    REQUIRE(std::string_view(health.palette) == "palettes/pickup/healthPickup_yellow.pal.yc");
    REQUIRE_FALSE(health.frozen);
}

TEST_CASE("item_display: weapons, sidearms and bonestones use their world pickup, not the HUD icon", "[mth][item_display]")
{
    const auto hammer = choose(mth::kGameName, mth::ap_item_id(5));
    REQUIRE(sheet(hammer) == "objects/weaponPickups.anb.yc");
    REQUIRE(seq(hammer) == "hammer");

    const auto knife = choose(mth::kGameName, mth::ap_item_id(22));
    REQUIRE(sheet(knife) == "objects/throwingKnifePickup.anb.yc");
    REQUIRE(seq(knife) == "idle");

    REQUIRE(sheet(choose(mth::kGameName, mth::ap_item_id(54))) == "objects/bonestonePickup.anb.yc");
    REQUIRE(sheet(choose(mth::kGameName, mth::ap_item_id(0x58))) == "objects/fishingRaftPickup.anb.yc");
}

TEST_CASE("item_display: progressive weapons, maps, kears and sidearm unlocks draw as the item they stand for", "[mth][item_display]")
{
    const auto prog_hammer = choose(mth::kGameName, mth::kProgWeaponBase + 1);
    REQUIRE(sheet(prog_hammer) == "objects/weaponPickups.anb.yc");
    REQUIRE(seq(prog_hammer) == "hammer");

    REQUIRE(sheet(choose(mth::kGameName, mth::kMapItem)) == "objects/mapPickup.anb.yc");
    REQUIRE(sheet(choose(mth::kGameName, mth::kKearBlockItemBase + 4)) == "objects/key.anb.yc");
    REQUIRE(sheet(choose(mth::kGameName, mth::kAreaKearLockItemBase + 1)) == "objects/key.anb.yc");
    REQUIRE(sheet(choose(mth::kGameName, 7001)) == "objects/throwingKnifePickup.anb.yc"); // Gyro Dagger Unlock
}

TEST_CASE("item_display: an item with no sprite of its own draws as the AP logo", "[mth][item_display]")
{
    const std::string_view logo = mth::kApItemDisplay.sheet;

    // Switches and the wallet have no pickup in vanilla.
    REQUIRE(sheet(choose(mth::kGameName, mth::kBlockerItemBase + 1)) == logo);
    REQUIRE(sheet(choose(mth::kGameName, mth::kProgWalletId)) == logo);
    // A row with no sheet, and a type the table does not have.
    REQUIRE(sheet(choose(mth::kGameName, mth::ap_item_id(120))) == logo);
    REQUIRE(sheet(choose(mth::kGameName, mth::ap_item_id(900))) == logo);
}

TEST_CASE("item_display: another game's item never borrows one of our sprites by id", "[mth][item_display]")
{
    // Id 41 is our small bones; in another game it is an unrelated item.
    REQUIRE(sheet(choose("Tunic", 41)) == std::string_view(mth::kApItemDisplay.sheet));
    REQUIRE(sheet(choose("", 41)) == std::string_view(mth::kApItemDisplay.sheet));
}

TEST_CASE("item_display: a progression item without its own sprite draws the arrow logo", "[mth][item_display]")
{
    const std::string_view arrow = mth::kApProgressionDisplay.sheet;

    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, mth::kItemFlagProgression, true, row_of, mth::DisplaySurface::World)) == arrow);
    // Progression and useful together still counts.
    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, 3u, true, row_of, mth::DisplaySurface::World)) == arrow);
    REQUIRE(sheet(mth::choose_item_display(mth::kGameName, mth::kBlockerItemBase + 1, mth::kItemFlagProgression, true, row_of, mth::DisplaySurface::World)) ==
            arrow);
    // Useful or trap alone does not.
    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, 2u, true, row_of, mth::DisplaySurface::World)) == std::string_view(mth::kApItemDisplay.sheet));
    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, 4u, true, row_of, mth::DisplaySurface::World)) == std::string_view(mth::kApItemDisplay.sheet));
    // One of ours with a vanilla pickup keeps that pickup, progression or not.
    REQUIRE(sheet(mth::choose_item_display(mth::kGameName, mth::ap_item_id(5), mth::kItemFlagProgression, true, row_of, mth::DisplaySurface::World)) ==
            "objects/weaponPickups.anb.yc");
}

TEST_CASE("item_display: without the AP sheets installed the stand-in is a vanilla sprite", "[mth][item_display]")
{
    // Asking the game for a sheet it cannot load takes it down, so a partial install must never name the AP sheets.
    const std::string_view fallback = mth::kFallbackDisplay.sheet;
    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, 0u, false, row_of, mth::DisplaySurface::World)) == fallback);
    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, mth::kItemFlagProgression, false, row_of, mth::DisplaySurface::World)) == fallback);
    REQUIRE(sheet(mth::choose_item_display(mth::kGameName, mth::ap_item_id(41), 0u, false, row_of, mth::DisplaySurface::World)) == "objects/bones.anb.yc");
}

TEST_CASE("item_display: a pickup already showing the placed item counts as the same sprite", "[mth][item_display]")
{
    const auto vanilla = mth::pickup_display_for_type(41, row_of);
    REQUIRE(vanilla);
    REQUIRE(vanilla->same_sprite(choose(mth::kGameName, mth::ap_item_id(41))));
    REQUIRE_FALSE(vanilla->same_sprite(choose(mth::kGameName, mth::ap_item_id(35))));
}

TEST_CASE("item_display: a trinket shows its own icon in the world and in a shop box", "[mth][item_display]")
{
    const auto box = mth::choose_item_display(mth::kGameName, mth::ap_item_id(110), 0u, true, row_of, mth::DisplaySurface::Icon);
    REQUIRE(sheet(box) == "UI/HUD/trinketIcons.anb.yc");
    REQUIRE(seq(box) == "someTrinket");
    const auto world = choose(mth::kGameName, mth::ap_item_id(110));
    REQUIRE(sheet(world) == "UI/HUD/trinketIcons.anb.yc");
    REQUIRE(seq(world) == "someTrinket");
    // A vanilla trinket pickup shows the generic parcel, so a trinket placed on one still has to be redrawn.
    REQUIRE_FALSE(mth::pickup_display_for_type(0x43, row_of)->same_sprite(world));
}

TEST_CASE("item_display: a shop box shows a weapon's pickup sheet, and the AP logo for another game's item", "[mth][item_display]")
{
    REQUIRE(sheet(mth::choose_item_display(mth::kGameName, mth::ap_item_id(5), 0u, true, row_of, mth::DisplaySurface::Icon)) == "objects/weaponPickups.anb.yc");
    REQUIRE(sheet(mth::choose_item_display("Tunic", 41, 0u, true, row_of, mth::DisplaySurface::Icon)) == std::string_view(mth::kApItemDisplay.sheet));
}

TEST_CASE("item_display: chest colour follows the placed item's classification", "[mth][item_display]")
{
    REQUIRE(chest(0u) == mth::kChestColorFiller);
    REQUIRE(chest(mth::kItemFlagProgression) == mth::kChestColorProgression);
    REQUIRE(chest(mth::kItemFlagUseful) == mth::kChestColorUseful);
    REQUIRE(chest(mth::kItemFlagTrap) == mth::kChestColorTrap);
    // Progression wins over the other flags it can arrive with.
    REQUIRE(chest(mth::kItemFlagProgression | mth::kItemFlagUseful) == mth::kChestColorProgression);
    REQUIRE(chest(mth::kItemFlagProgression | mth::kItemFlagTrap) == mth::kChestColorProgression);
}

TEST_CASE("item_display: stat cap-ups draw the level-up menu's stat icons", "[mth][item_display]")
{
    const auto attack = choose(mth::kGameName, mth::kProgStatCapBase + 0);
    const auto defense = choose(mth::kGameName, mth::kProgStatCapBase + 1);
    const auto sidearm = choose(mth::kGameName, mth::kProgStatCapBase + 2);
    REQUIRE(sheet(attack) == "UI/HUD/levelUpIcons.anb.yc");
    REQUIRE(seq(attack) == "attack");
    REQUIRE(seq(defense) == "defense");
    REQUIRE(seq(sidearm) == "magic");

    const auto all = choose(mth::kGameName, mth::kProgStatCapAllId);
    REQUIRE(sheet(all) == "UI/collectionIcons.anb.yc");
    REQUIRE(seq(all) == "underlabUpgrade");

    // The same icons in a shop box, and never for another game's item with the same id.
    REQUIRE(seq(mth::choose_item_display(mth::kGameName, mth::kProgStatCapBase + 1, 0u, true, row_of, mth::DisplaySurface::Icon)) == "defense");
    REQUIRE(sheet(choose("Tunic", mth::kProgStatCapBase + 1)) == std::string_view(mth::kApItemDisplay.sheet));
    // They are vanilla art, so they do not depend on the mod's own sheets being installed.
    REQUIRE(seq(mth::choose_item_display(mth::kGameName, mth::kProgStatCapAllId, 0u, false, row_of, mth::DisplaySurface::World)) == "underlabUpgrade");
}

TEST_CASE("item_display: abilities draw as the trinket parcel", "[mth][item_display]")
{
    const std::string_view parcel = "objects/trinketPickup.anb.yc";
    REQUIRE(sheet(choose(mth::kGameName, mth::kAbilityItemBase)) == parcel);
    REQUIRE(sheet(choose(mth::kGameName, mth::kAbilityItemBase + 2)) == parcel);
    // Progression or not, and in a shop box too: it is vanilla art, so it needs none of the mod's sheets.
    REQUIRE(sheet(mth::choose_item_display(mth::kGameName, mth::kAbilityItemBase + 2, mth::kItemFlagProgression, false, row_of, mth::DisplaySurface::Icon)) ==
            parcel);
    // The switch segment that follows the abilities is not one.
    REQUIRE(sheet(choose(mth::kGameName, mth::kBlockerItemBase)) == std::string_view(mth::kApItemDisplay.sheet));
    REQUIRE(sheet(choose("Tunic", mth::kAbilityItemBase + 2)) == std::string_view(mth::kApItemDisplay.sheet));
}

TEST_CASE("item_display: one of our traps hides as a slightly off bonestone in a filler chest", "[mth][item_display]")
{
    const auto trap = mth::choose_item_display(mth::kGameName, mth::kTrapItemBase + 3, mth::kItemFlagTrap, true, row_of, mth::DisplaySurface::World);
    REQUIRE(sheet(trap) == "objects/bonestonePickup.anb.yc");
    REQUIRE(std::string_view(trap.palette) == "ap/bonestoneTrap.pal.yc");
    // A real bonestone pickup is not the same sprite, so a trap placed on a bonestone location is still redrawn.
    REQUIRE_FALSE(mth::pickup_display_for_type(54, row_of)->same_sprite(trap));
    // Without the mod's palette installed it is a plain bonestone: asking the game for a missing palette file is not safe.
    REQUIRE(mth::choose_item_display(mth::kGameName, mth::kTrapItemBase + 3, mth::kItemFlagTrap, false, row_of, mth::DisplaySurface::World).palette == nullptr);

    // Its chest is the one a bonestone gets, and another game's trap still gets the trap colour.
    REQUIRE(mth::chest_color(mth::kGameName, mth::kTrapItemBase + 3, mth::kItemFlagTrap) == mth::chest_color(mth::kGameName, mth::ap_item_id(54), 0u));
    REQUIRE(mth::chest_color("Tunic", mth::kTrapItemBase + 3, mth::kItemFlagTrap) == mth::kChestColorTrap);
    // Another game's trap keeps the AP logo.
    REQUIRE(sheet(mth::choose_item_display("Tunic", mth::kTrapItemBase + 3, mth::kItemFlagTrap, true, row_of, mth::DisplaySurface::World)) ==
            std::string_view(mth::kApItemDisplay.sheet));
}
