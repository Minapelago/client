#pragma once

#include <cstddef>
#include <cstdint>

// Build-specific struct offsets/strides for the Linux game binary, shared by the hook
// modules. Offsets whose value differs on Windows are in pal/pal_layout.hpp. Where a runtime self-check guards
// an offset, it is noted; update this file first when the game updates.
namespace mth::layout
{

// s_rItems: per-itemType row table.
inline constexpr int kItemTypeCount = 195;
inline constexpr int kItemEntryStride = 0x68;
inline constexpr std::ptrdiff_t kItemKindOff = 0x28;          // storage-kind (int)
inline constexpr std::ptrdiff_t kItemAtlasOff = 0x30;         // icon atlas (char*)
inline constexpr std::ptrdiff_t kItemAnimOff = 0x38;          // anim name (char*)
inline constexpr std::ptrdiff_t kItemSpritePaletteOff = 0x48; // sprite palette override (char*), empty on most rows
inline constexpr std::ptrdiff_t kItemPaletteOff = 0x58;       // palette (char*)

// s_rItemCollection: per-location row table.
inline constexpr int kLocationCount = 361;
inline constexpr int kCollectionEntryStride = 0x50;
inline constexpr std::ptrdiff_t kCollectionNameKeyOff = 0x00;   // u64 name-hash key
inline constexpr std::ptrdiff_t kCollectionItemTypeOff = 0x18;  // int vanilla itemType
inline constexpr std::ptrdiff_t kCollectionBitIdxOff = 0x1c;    // u8 unlock-bit index within SaveSlot u64
inline constexpr std::ptrdiff_t kCollectionWarpRemapOff = 0x4c; // int warp remap (<0 = none)
inline constexpr int kCollectionScanCap = 0x168;                // name-scan upper bound (SetSaveUnlocked mirror)

// StatusMenu: the pause screen. Setup builds the three stat panels in one loop, so each panel is a
// 0x40-stride block; the level label is the first pointer in it. Confirmed in-game on r149150.
inline constexpr std::ptrdiff_t kStatusPanelBase = 0x128;
inline constexpr std::ptrdiff_t kStatusPanelStride = 0x40;

// Byte offset of stat's level-label ycTextComponent* within StatusMenu, or -1 for a row that is not
// one of the three real stats. Pure.
[[nodiscard]] constexpr std::ptrdiff_t status_lvl_widget_offset(int stat) noexcept
{
    return (stat >= 0 && stat < 3) ? kStatusPanelBase + kStatusPanelStride * stat : -1;
}
static_assert(status_lvl_widget_offset(0) == 0x128 && status_lvl_widget_offset(1) == 0x168 && status_lvl_widget_offset(2) == 0x1a8);
static_assert(status_lvl_widget_offset(-1) < 0 && status_lvl_widget_offset(3) < 0);

// LevelUpMenu (the bone-up panel on the pause screen) and the display it owns. The cursor index is
// uninitialised until the state machine reaches the interactive state, so reads of it must be gated.
inline constexpr std::ptrdiff_t kLevelUpMenuStateOff = 0x64; // state machine (int)
inline constexpr int kLevelUpMenuInteractiveState = 3;
inline constexpr std::ptrdiff_t kLevelUpMenuStatOff = 0xb8;     // cursor stat: 0=attack 1=defense 2=sidearm, 3=bank, 4=exit
inline constexpr std::ptrdiff_t kLevelUpMenuDisplayOff = 0x98;  // LevelUpDisplay*, null while the menu is off screen
inline constexpr std::ptrdiff_t kLevelUpDisplayDescOff = 0x120; // ycTextComponent* (LevelUpDisplay+0x98 is a different one)

// Component/entity idiom: ycEntity* at component+0x10, ycWorld* at entity+0x50.
inline constexpr std::ptrdiff_t kComponentEntityOff = 0x10;
inline constexpr std::ptrdiff_t kEntityWorldOff = 0x50;
// ycWorld -> AreaManager*. Null through the ending sequence and between area teardown and AreaManagerNewArea; the title and profile-select
// worlds bind none either but carry no live player. Player::InitDeath dereferences it without a null check, so a death requested while it is
// null faults on the tick the state machine flushes.
inline constexpr std::ptrdiff_t kWorldAreaManagerOff = 0x1758;
// u8. World::World sets it only for the first game World built on an empty world stack, which is the gamestate World (title, menus, levels, death
// screen); popup, dialogue, prompt and overlay Worlds read 0. Same offset in the Windows exe.
inline constexpr std::ptrdiff_t kWorldGamestateFlagOff = 0x1864;

[[nodiscard]] inline bool is_gamestate_world(const void *world)
{
    return world != nullptr && static_cast<const std::uint8_t *>(world)[kWorldGamestateFlagOff] != 0;
}

// Pickup entity (verified by the startup self-check in the Pickup::Init hook).
inline constexpr std::ptrdiff_t kPickupLocIdxOff = 0x380;
inline constexpr std::ptrdiff_t kPickupItemTypeOff = 0x384;
inline constexpr std::ptrdiff_t kPickupPaletteComponentOff = 0x128; // ycPaletteComponent*
inline constexpr std::ptrdiff_t kPickupSeqNameOff = 0x328;          // const char*; InitState/UpdateState replay it
inline constexpr std::ptrdiff_t kPickupKilledFlagOff = 0x160;       // unsigned; bit 0 = killed
// Bits of the same word. With all three groups set, GameAnim::Init loads "<sheet>_Tower.anb.yc", and a missing file aborts the game.
inline constexpr unsigned kComponentInTowerFlag = 0x8000;
inline constexpr unsigned kComponentTowerScrollFlags = 0x110000;
inline constexpr unsigned kComponentTowerSheetFlag = 0x200000;
inline constexpr std::ptrdiff_t kPickupSaveTrackedFlagOff = 0x3ac; // u8; nonzero = collected-state self-kill gate armed (#93)

// AP dummy item: itemType 1 (Shop_Exit, dead data) patched to kind 0 with sprite
// assets borrowed from donor row 40 (kItemType_Treasure_Smallest).
inline constexpr int kApDummyItemType = 1;
inline constexpr int kDummyAssetDonor = 40;

inline constexpr int kMagicSmallItemType = 37; // kItemType_Magic_Small

// The only two item types that reach Player::AddVialUpgrade, which ORs bits into the durable vial
// bitfield (#171). HealingVialFirst is the one-time story grant and ORs the whole 3-bit base.
inline constexpr int kItemHealingVialFirst = 0x12;
inline constexpr int kItemVialUpgrade = 0x47;

// WarpDoor. Same on both builds.
inline constexpr std::ptrdiff_t kWarpDoorEnabledOff = 0x2a5;  // bool: at 0 the door takes no player; ctor sets 1, some bosses clear it
inline constexpr std::ptrdiff_t kWarpDoorWarpTypeOff = 0x2ac; // int
inline constexpr int kWarpTypeOntoRope = 7;                   // the arriving player is attached to the nearest rope

// ClimbingRope (every rope and ladder). Same on both builds.
inline constexpr std::ptrdiff_t kRopeAnimOff = 0x120;         // GameAnim* of the rope's top, which plays "coiled" or "uncoiled"
inline constexpr std::ptrdiff_t kRopeStateOff = 0x1ac;        // int: current state of the rope's state machine
inline constexpr std::ptrdiff_t kRopeNextStateOff = 0x1b4;    // int: requested state
inline constexpr std::ptrdiff_t kRopeStatePendingOff = 0x1b8; // bool: the request is taken on the next state machine update
inline constexpr std::ptrdiff_t kRopeUncoiledOff = 0x2e0;     // bool: at 1 the idle state drops the segments one by one, then takes climbers
inline constexpr std::ptrdiff_t kRopeLadderOff = 0x2e8;       // int: 1 for a ladder, which has its own anim names
inline constexpr std::ptrdiff_t kRopeEnabledOff = 0x353;      // bool: at 0 no player can uncoil, climb or grab the rope
// The game's own state for a rope that exists but is not there yet: not drawn, and it only waits for the enabled byte to return to idle.
inline constexpr int kRopeStateIdle = 0;    // waits for a player; drops the segments of an uncoiled rope
inline constexpr int kRopeStateHidden = 10; // not drawn; goes back to idle once the enabled byte is set

// KeyBlock / SaveSlot lock bits.
inline constexpr std::ptrdiff_t kKeyBlockSlotOff = 0x2d0;     // int: cached slot, -1 = name-scan (non-PairLock)
inline constexpr std::ptrdiff_t kKeyBlockEntityRefOff = 0xa8; // start of the +0xa8 -> +0x40 -> +0xd0 name-key chain
inline constexpr std::ptrdiff_t kEntitySpawnPointOff = 0x40;  // ycEntity -> SpawnPoint*, the second hop of that chain
inline constexpr std::ptrdiff_t kSaveBlockUnlockOff = 0x200;  // u64 lock-unlocked bitfield in SaveSlot
inline constexpr std::ptrdiff_t kSaveKearBitsOff = 0x1f0;     // u64 kear-collected bitfield in SaveSlot
inline constexpr std::ptrdiff_t kSaveKearSpentOff = 0x1f8;    // int spent-counter (see kPlayerKearSpentOff for the mirror)
// Player mirrors the kear counters: Player+0x11a8 (u64 bits) / Player+0x11b0 (int spent), synced by Player::RestoreSave/WriteSave. Gameplay
// (KeyBlock/Chest gate, HUD) reads usable = popcount(Player+0x11a8) - SaveSlot+0x1f8, and the spend gate snaps SaveSlot+0x1f8 = Player+0x11b0+1,
// so a key-count edit must move both. (Player+0x119c/+0x11a0 are money current/cap; Player+0x1190 is the vial capacity bitmask.)
inline constexpr std::ptrdiff_t kPlayerKearSpentOff = 0x11b0; // int spent-counter mirror in Player (runtime source of truth)

// KeyMiser (Kear Institute) trade latch, set by NPCBehavior_KeyMiser on a successful trade. KeyReward's ctor spawns the location-150 reward
// pickup from this bit on room load, its only spawner (#174). The binary has four readers and no other use for it.
inline constexpr std::ptrdiff_t kSaveKeyMiserFlagOff = 0xb08; // u64 flags word in SaveSlot
inline constexpr unsigned kSaveKeyMiserTradeBit = 62;

// Goal-completion SaveSlot state (polled; the bitfields are popcounted for the count goals).
inline constexpr std::ptrdiff_t kSaveGeneratorBitsOff = 0x290; // u64 generator-fixed bitfield (BossComponent::SetGeneratorFixed sets a bit per generator)
inline constexpr std::ptrdiff_t kSaveGameClearOff = 0xd30;     // u8 game-cleared flag (set by GigaLionelBoss::EndingTransition)

// Chosen starting weapon (the SaveSlot ctor writes -1 = none); Weapons::GetStarterReplacement keys its collection-slot remap on it (see
// tables::should_clear_starter_swap). Ownership lives in the +0xc24/+0xc38 bits (name string at +0x138), so clearing this costs nothing.
inline constexpr std::ptrdiff_t kSaveStarterWeaponTypeOff = 0xc60; // int: starter weapon type, -1 = no swap

// Weapon ownership, one entry per family (Whip, Hammer, Daggers, Buster Bat, Casket). +0xc24 is the owned-tier bitfield Items::IsItemCollected
// reads for a kind-1 item, bit (itemType - 2) % 3 per tier; +0xc38 is the active tier, a bit index into it (see game_tables.hpp). Three tiers
// exist, so nothing above bit 2 is ours.
inline constexpr std::ptrdiff_t kSaveWeaponOwnedBitsOff = 0xc24;  // u32[5]: per-family owned-tier bitfield
inline constexpr std::ptrdiff_t kSaveWeaponActiveTierOff = 0xc38; // int[5]: per-family active tier (a bit index into the above)
inline constexpr std::uint32_t kWeaponTierBits = 0x7;             // the three tier bits; any other bit of the field is left alone

// WeaponMerchant (Legovich) forge mold (#67): the pending weapon-upgrade index; -1 = none.
inline constexpr std::ptrdiff_t kSaveWeaponIndexOff = 0xc70;     // int: pending weapon index the forge keys on
inline constexpr std::ptrdiff_t kSaveWeaponMoldLatchOff = 0xc74; // byte: "mold pending pickup" latch

// KeyBlockChain (multi-block lock). Build-drift; opened by req-state 2 + commit. Slot resolves from
// the chain's SpawnPoint name-key (no cached slot).
inline constexpr std::ptrdiff_t kChainSpawnPointOff = 0x1c0;  // SpawnPoint* the chain gates (0 if none found)
inline constexpr std::ptrdiff_t kSpawnPointNameKeyOff = 0xd0; // u64 name-hash on the SpawnPoint (fallback: *(sp)+0x28)
inline constexpr std::ptrdiff_t kSpawnPointChildOff = 0x50;   // SpawnPoint*: a chest's contents
inline constexpr std::ptrdiff_t kSpawnPointTypeOff = 0xa4;    // int entity type
inline constexpr int kEntityTypePickup = 0x24;
inline constexpr std::ptrdiff_t kChainStateCurOff = 0x18c;     // int current state (2 = opening/kill)
inline constexpr std::ptrdiff_t kChainStateReqOff = 0x194;     // int requested next state
inline constexpr std::ptrdiff_t kChainStatePendingOff = 0x198; // u8 transition-pending flag (set 1 to commit)
inline constexpr int kChainOpenState = 2;                      // state whose UpdateState Kills the chain

// Kear-locked Chest. Slot resolves via the +0xa8 -> +0x40 -> +0xd0 SpawnPoint name-key chain (no cached slot).
inline constexpr std::ptrdiff_t kChestLockedFlagOff = 0x265; // u8 (0x101 word): nonzero = needs a kear to open

// Any Chest.
inline constexpr std::ptrdiff_t kChestTrinketStyleOff = 0x268; // u8: nonzero = trinket chest; also picks the break particles
inline constexpr int kChestBodyPaletteIndex = 2;               // the one index the vanilla red chest recolours

// GameComponent fields, same on both builds: the main GameAnim, a Player's body (Player::IsBurrowAnim, Linux 0xd81784, Windows 0x1409f45f1), and the
// collision layer that sets the sprite's depth bias (Linux 0xbe43fa, Windows 0x1408d6fcb).
inline constexpr std::ptrdiff_t kGameComponentAnimOff = 0x120;
inline constexpr std::ptrdiff_t kGameComponentCollisionLayerOff = 0x15c; // int

// AnimParent, same on both builds: GameAnim::RecalcWorldTransform composes the transform at +0x78 before the anim's own and adds +0xc0 to its sort y
// (Linux 0xce369a, 0xce36cc; Windows 0x14098914d, 0x14098918e).
inline constexpr std::ptrdiff_t kAnimParentTransformOff = 0x78;
inline constexpr std::ptrdiff_t kAnimParentSortOff = 0xc0; // float

// GameAnim +0x40 -> ycCutterAnim (engine_hash of the sheet path at +0x0) +0x10 -> data, with the sequence count in the top 30 bits of +0x28 and a
// table at +0x30 of 0x38-byte entries holding the name's engine_hash and char* name. Same on both builds (ycCutterAnimComponent::Play, Linux
// 0x1f93ea, Windows 0x14009694e; ycCutterAnimCache::AddRef, Linux 0x1f73e3).
inline constexpr std::ptrdiff_t kCutterAnimOff = 0x40;
inline constexpr std::ptrdiff_t kCutterAnimNameHashOff = 0x0;
inline constexpr std::ptrdiff_t kCutterAnimDataOff = 0x10;
inline constexpr std::ptrdiff_t kCutterAnimSeqCountOff = 0x28;
inline constexpr unsigned kCutterAnimSeqCountShift = 34;
inline constexpr std::ptrdiff_t kCutterAnimSeqTableOff = 0x30;
inline constexpr std::ptrdiff_t kCutterSeqStride = 0x38;
inline constexpr std::ptrdiff_t kCutterSeqHashOff = 0x0;
inline constexpr std::ptrdiff_t kCutterSeqNameOff = 0x10;

// Player (deathlink).
inline constexpr std::ptrdiff_t kPlayerDeathGuardOff = 0x1380; // once-per-death guard byte (0 = fresh)
inline constexpr std::ptrdiff_t kPlayerStateOff = 0x254;       // StateMachine current state (Player+0x340 + 0x14)

// HubFountain::Bulb (Ossex fountain lamp pre-light).
inline constexpr std::ptrdiff_t kBulbIndexOff = 0x10; // HubFountain::Bulb+0x10: u32 lamp index (0..6)

// TitleScreen menu. Identical on Linux r148821 and Windows r148905, so no PAL split. The three options are fixed sub-objects in one block whose
// only per-option state is visibility, so a disabled option has nothing game-side to reuse.
inline constexpr std::ptrdiff_t kTitleOptionBlockOff = 0x120;   // TitleScreen -> option block ptr
inline constexpr std::ptrdiff_t kTitleSelectedIndexOff = 0x160; // int, wrapped 0..2 unconditionally
inline constexpr std::ptrdiff_t kTitleOptionStride = 0x8a0;
inline constexpr int kTitleOptionStartGame = 0;
inline constexpr int kTitleOptionCount = 3;

// ProfileSelectMenu. Identical on Linux r148821 and Windows r148905 (Ghidra decompiles the Windows one against this+0x38; add 0x38 to its
// offsets). Its launch state is the only code that sets the launched flag the intro cinematic polls, so a launch that bypasses this menu
// leaves the title screen up and the cutscene parked.
inline constexpr std::ptrdiff_t kProfileMenuStateOff = 0x5c;     // int: current state
inline constexpr std::ptrdiff_t kProfileMenuNextStateOff = 0x64; // int: requested state
inline constexpr std::ptrdiff_t kProfileMenuStateReqOff = 0x68;  // u8: transition-pending flag
inline constexpr std::ptrdiff_t kProfileMenuSlotOff = 0x3fc;     // int: save slot the launch reads
inline constexpr int kProfileMenuLaunchState = 8;                // activates and starts the slot
inline constexpr int kProfileMenuBackState = 2;                  // returns to the title
// Browse state; the only one safe to launch from. The earlier states run while the intro cinematic
// is still in its own scroll state (0x1a) parallaxing backdrop layers out of the resident region.
inline constexpr int kProfileMenuBrowseState = 3;
// Bounds both dispatch tables accept (UpdateState state-1 <= 9, InitState state-2 <= 8).
inline constexpr int kProfileMenuStateMin = 1;
inline constexpr int kProfileMenuStateMax = 10;

// Vanilla SaveSlot array: the files profile-select lists, and what its launch copies into the live
// working slot. The base pointer offset diverges per platform; these two do not.
inline constexpr std::ptrdiff_t kSaveSlotArrayOff = 0x680;
inline constexpr std::ptrdiff_t kSaveSlotStride = 0x11c8;

// TicketMachine (the station's train-pass donation machine) and the InteractComponent it owns. InteractComponent::IsInteractable returns false
// on the disable byte, suppressing both prompt and interaction. It is the game's own switch (NPCBehavior_Brainless flips it) and the machine
// never writes it; the prompt byte at +0x231 is rewritten every tick by TicketMachine::UpdateState from IsItemCollected(149).
inline constexpr std::ptrdiff_t kTicketMachineInteractOff = 0x1b0; // TicketMachine -> InteractComponent*
inline constexpr std::ptrdiff_t kInteractDisabledOff = 0x23a;      // u8: nonzero = never interactable

// CheckpointChest and the WeaponsChestMenu it builds when opened. The starter-mode byte makes the shared menu the intro's starting-weapon
// chest; only NPCBehavior_IntroWeaponSelect sets it, and the chest copies it into the menu at build time. All three are identical on Linux and
// Windows (Ghidra decompiles the Windows chest against this+0x170 and the menu against this+0x38; add those to its offsets). The menu hop is
// RTTI-validated at use, since it is null while the chest is closed.
inline constexpr std::ptrdiff_t kCheckpointChestMenuOff = 0x1e0;     // CheckpointChest -> WeaponsChestMenu*, null while closed
inline constexpr std::ptrdiff_t kCheckpointChestStarterOff = 0x1ec;  // u8: nonzero = intro starter chest
inline constexpr std::ptrdiff_t kWeaponsChestMenuStarterOff = 0x279; // u8: the menu's copy of the above

// NPCEntity holds its InteractComponent at the same offset as TicketMachine (shared base). Linux-derived: NPCBehavior_SewerCat is multiply
// inherited (four vptrs), so MSVC may place +0x50 elsewhere. Both hops are validated at use; a Windows mismatch falls back to the gate's sibling.
inline constexpr std::ptrdiff_t kSewerCatEntityOff = 0x50;     // NPCBehavior_SewerCat -> NPCEntity*
inline constexpr std::ptrdiff_t kNpcEntityInteractOff = 0x1b0; // NPCEntity -> InteractComponent*

// ShopItem / ShopItemDef. A slot is a chain of ShopItemDef variants (one per level, rising price)
// linked via +0x28, each carrying its own cached loc_idx. Same offsets on both platforms.
inline constexpr std::ptrdiff_t kShopItemIconOff = 0x40;             // ycCutterAnimComponent*, not a GameAnim
inline constexpr std::ptrdiff_t kShopBoxItemTypeOff = 0xcc;          // ShopItem -> the itemType its box displays
inline constexpr std::ptrdiff_t kShopItemIconOffsetOff = 0xd0;       // float x, y; ShopItem::Update places the icon from it every frame
inline constexpr std::ptrdiff_t kShopItemPaletteComponentOff = 0xe0; // ycPaletteComponent*
inline constexpr std::ptrdiff_t kShopItemVisibleOff = 0xe9;          // u8
inline constexpr int kShopIconPaletteGroup = 3;
inline constexpr std::ptrdiff_t kShopItemDefOff = 0xf8;   // ShopItem -> active ShopItemDef*
inline constexpr std::ptrdiff_t kShopItemStockOff = 0xec; // ShopItem stock count; 0 renders the "sold out" box
inline constexpr std::ptrdiff_t kShopDefTypeOff = 0x8;    // ShopItemDef game item type
inline constexpr std::ptrdiff_t kShopDefFlagsOff = 0x18;  // ShopItemDef flags; bit 0 = never shows sold out
inline constexpr std::ptrdiff_t kShopDefLocOff = 0x48;    // ShopItemDef cached GetCollectionIndex == loc_idx
inline constexpr std::ptrdiff_t kShopDefNextOff = 0x28;   // ShopItemDef -> next variant (level chain), null-terminated

// ycTextComponent text coloring. SetColor only stores a color; the render object (a base subobject at +0x40, so these offsets are its own plus
// 0x40) resolves outputPalette.colors[GetIndex(lookupPalette, storedColor)], and GetIndex returns 0 for a color the palette lacks. Same on both
// platforms.
inline constexpr std::ptrdiff_t kTextOutputPaletteOff = 0x128;  // ycTextComponent -> ycPaletteTexture* the final RGBA is read from
inline constexpr std::ptrdiff_t kTextLookupPaletteOff = 0x130;  // ycTextComponent -> ycPaletteTexture* GetIndex runs against
inline constexpr std::ptrdiff_t kTextPaletteVersionOff = 0x1c0; // cached output-palette version; a stale value forces a re-resolve

// ycPaletteTexture. Refcount is managed by hand because the engine's SetPalette is inlined on Linux and would have to be carved on Windows.
inline constexpr std::ptrdiff_t kPaletteRefCountOff = 0x34;
inline constexpr std::ptrdiff_t kPaletteVersionOff = 0x38;

} // namespace mth::layout
