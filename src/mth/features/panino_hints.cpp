#include "mth/features/panino_hints.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

#include "mod/mod_api.hpp"
#include "mth/core/ap/ap_state.hpp"
#include "mth/core/ap/hint_board.hpp"
#include "mth/core/ap/rando_bridge.hpp"
#include "mth/core/ap/scout_store.hpp"
#include "mth/core/game/shop_ui.hpp"
#include "mth/features/menus/shop_menu.hpp"
#include "pal/pal_mem.hpp"

namespace
{

// Panino's lines while the board is active. Game markup works here: <f cn=pani>...</f> is his name colour.
constexpr const char *kGreetingText = "Psst. I hear things about what's buried around here. The more you dig up, the more I remember.";
constexpr const char *kPromptText = "At <f cn=pani>Panino's</f>, we pile on the gossip. Wanna see what I know?";
constexpr const char *kGreetingKey = "SewerCat_01";
constexpr const char *kPromptKey = "SewerCat_02";

constexpr int kTickPeriod = 60; // fixed updates between unlock passes

mth::RandoBridge *g_rando = nullptr;
mth::ScoutStore *g_scouts = nullptr;
mth::ApState *g_state = nullptr;
mth::IApLink *g_link = nullptr;
bool g_hooked = false;

struct ShopItemDef
{
    std::uint64_t id;
    std::int32_t item_type;
    std::int32_t price;
    std::int32_t stock;
    std::int32_t alt_key;
    std::uint32_t flags;
    std::uint32_t pad;
};
static_assert(sizeof(ShopItemDef) == 0x20);

// Stock 0 with flag 0x1 clear is the sold-out box, whose confirm does nothing. The ids match no s_rItemCollection key, so OpenShop gets collection
// index -1 and skips its IsItemCollected pass. The last row is the game's own Exit row; OpenShop stops counting at flag 0x10.
constexpr std::uint64_t kHintIdBase = 0x4150'4849'4e54'0000ULL;
constexpr ShopItemDef kExitRow = {0x9268a1e75fe67a44ULL, 1, 0, -1, 0, 0x12, 0};
ShopItemDef g_rows[mth::kHintBoardRows + 1];

// Same on both builds. NPCBehavior_SewerCat embeds its ShopDef at +0xc0 and its next field is at +0x520. OnNPCEvent hands the def to OpenShop
// through the event 0x1e info, and OpenShop stores it in the menu.
constexpr std::size_t kShopDefSize = 0x460;
constexpr std::ptrdiff_t kShopDefNameOff = 0x0;       // char*
constexpr std::ptrdiff_t kShopDefItemsOff = 0x440;    // ycVector<ShopItemDef>: data, count, capacity, allocator
constexpr std::ptrdiff_t kShopOpenEventDefOff = 0x40; // InteractEventInfo -> ShopDef*
constexpr std::ptrdiff_t kShopMenuDefOff = 0x1b0;     // ShopMenu -> ShopDef*
constexpr unsigned kOpenShopEvent = 0x1e;

// Copy of Panino's ShopDef pointing at g_rows. His own def keeps the vanilla list, which UpdateShopItems goes on rebuilding.
alignas(16) unsigned char g_def[kShopDefSize];
bool g_just_opened = false; // the next SetCursor moves the cursor off Exit

std::uintptr_t (*g_orig_on_npc_event)(void *, unsigned, void *) = nullptr;

// OpenShop sends event 0x1e and uses the ShopDef the listener leaves in the event info. On Windows self is the listener base at behaviour+0x38.
std::uintptr_t repl_on_npc_event(void *self, unsigned event, void *info)
{
    const std::uintptr_t r = g_orig_on_npc_event(self, event, info);
    if (event != kOpenShopEvent || info == nullptr || !mth::panino_hints_active())
        return r;
    void *&def = pal::at<void *>(info, kShopOpenEventDefOff);
    if (def == nullptr)
        return r;

    std::memcpy(g_def, def, kShopDefSize);
    for (int i = 0; i < mth::kHintBoardRows; ++i)
        g_rows[i] = {kHintIdBase + static_cast<std::uint64_t>(i), 1, 0, 0, 0, 0, 0};
    g_rows[mth::kHintBoardRows] = kExitRow;
    // ycVector {data, count, capacity, allocator}. Capacity 0 makes the game's free paths skip the buffer.
    pal::at<ShopItemDef *>(g_def, kShopDefItemsOff) = g_rows;
    pal::at<std::uint64_t>(g_def, kShopDefItemsOff + 0x8) = mth::kHintBoardRows + 1;
    pal::at<std::uint64_t>(g_def, kShopDefItemsOff + 0x10) = 0;
    // The rows share an item type, and OpenShop stacks those into one box without this bit.
    pal::at<std::uint32_t>(g_def, mth::kShopFlagsOff) |= mth::kShopNeverStackBit;
    g_just_opened = true;
    def = g_def;

    // Opening the board is what tells the server, so a hint reaches trackers only after the player has talked to him.
    mth::announce_hint_board(*g_rando->save_state(), *g_state, *g_scouts, *g_link);
    return r;
}

// ycString starts {char *data; size_t length; char *owned; allocator *; size_t capacity} (ycString::Set, Linux 0x332910).
constexpr std::ptrdiff_t kStringDataOff = 0x0;
constexpr std::ptrdiff_t kStringLengthOff = 0x8;
constexpr std::ptrdiff_t kStringCapacityOff = 0x20;

void (*g_orig_replace_text)(void *, const char *, int) = nullptr;

// DialogueManager::ReplaceText(ycString &text, const char *key, int) runs once per queued line, after the printf pass and before the line's text
// component is built. The line is rewritten in place when the string's capacity holds it, and left vanilla otherwise.
void repl_replace_text(void *text, const char *key, int arg)
{
    if (key != nullptr && text != nullptr && mth::panino_hints_active())
    {
        const char *line = std::strcmp(key, kGreetingKey) == 0 ? kGreetingText : std::strcmp(key, kPromptKey) == 0 ? kPromptText : nullptr;
        char *data = pal::at<char *>(text, kStringDataOff);
        // The length check fails if the layout ever moves, which leaves the vanilla line.
        if (line != nullptr && pal::pointer_looks_valid(data) && std::strlen(data) == pal::at<std::uint64_t>(text, kStringLengthOff) &&
            pal::at<std::uint64_t>(text, kStringCapacityOff) > std::strlen(line))
        {
            std::memcpy(data, line, std::strlen(line) + 1);
            pal::at<std::uint64_t>(text, kStringLengthOff) = std::strlen(line);
        }
    }
    g_orig_replace_text(text, key, arg);
}

} // namespace

namespace mth
{

PaninoHints::PaninoHints(RandoBridge &rando, ScoutStore &scouts, ApState &state, IApLink &link)
{
    g_rando = &rando;
    g_scouts = &scouts;
    g_state = &state;
    g_link = &link;
    on_npc_event_ = pal::ScopedHook("_ZN20NPCBehavior_SewerCat10OnNPCEventEjP17InteractEventInfo", &repl_on_npc_event, &g_orig_on_npc_event,
                                    "NPCBehavior_SewerCat::OnNPCEvent");
    g_hooked = on_npc_event_.installed();
    // Without it he keeps his vanilla lines and the board still works.
    replace_text_ =
        pal::ScopedHook("_ZN15DialogueManager11ReplaceTextER8ycStringPKci", &repl_replace_text, &g_orig_replace_text, "DialogueManager::ReplaceText");
}

void PaninoHints::tick()
{
    if (++ticks_ < kTickPeriod)
        return;
    ticks_ = 0;
    if (panino_hints_active())
        update_hint_board(*g_rando->save_state(), *g_state);
}

bool panino_hints_active()
{
    return g_state != nullptr && hint_board_active(g_hooked, g_state->phase() == ConnectionPhase::Connected, g_rando->save_state() != nullptr);
}

bool panino_hints_in_stock(const void *shop_def)
{
    if (shop_def == g_def)
        return true;
    // The save thread reaches this detour too, and the session state below belongs to the game thread.
    if (shop_def == nullptr || !mod::on_game_thread() || !panino_hints_active())
        return false;
    const char *name = pal::at<const char *>(shop_def, kShopDefNameOff);
    return pal::pointer_looks_valid(name) && std::strcmp(name, "SewerCat") == 0;
}

bool panino_hints_set_text(void *shop_menu)
{
    if (shop_menu == nullptr || pal::at<void *>(shop_menu, kShopMenuDefOff) != g_def)
        return false;
    if (std::exchange(g_just_opened, false))
        shop_set_cursor(shop_menu, 0); // OpenShop starts on Exit, the only stocked row
    const int row = shop_cursor(shop_menu);
    const ApSaveState *save = g_rando->save_state();
    if (row < 0 || row >= kHintBoardRows || save == nullptr)
        return true; // Exit keeps its vanilla text
    const HintRow text = hint_board_row(row, *save, *g_state, *g_scouts);
    if (void *name_w = shop_name_widget(shop_menu))
        mod::set_text(name_w, text.name.c_str());
    if (void *desc_w = shop_desc_widget(shop_menu))
        mod::set_text(desc_w, text.desc.c_str());
    return true;
}

} // namespace mth
