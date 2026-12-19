#pragma once

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace mth
{

class ApSaveState;
class ApState;
class IApLink;
class ScoutStore;

// Panino's hint board: kHintBoardRows hints, hint k unlocking once k * kHintStepPercent percent of the slot's location pool is checked.
inline constexpr int kHintBoardRows = 8;
inline constexpr int kHintStepPercent = 10;
// Three lines of the shop's description box hold about 145 characters.
inline constexpr std::size_t kHintTextMax = 140;

// Checks hint `hint` (1-based) needs, rounded up so a small pool never unlocks a hint with nothing checked.
[[nodiscard]] constexpr int hint_threshold(int hint, int pool) noexcept
{
    return static_cast<int>((static_cast<std::int64_t>(pool) * hint * kHintStepPercent + 99) / 100);
}
static_assert(hint_threshold(1, 100) == 10 && hint_threshold(8, 100) == 80 && hint_threshold(1, 101) == 11);
static_assert(hint_threshold(1, 3) == 1 && hint_threshold(8, 3) == 3 && hint_threshold(1, 0) == 0);

// How many hints `checked` checks have unlocked. An empty pool unlocks none.
[[nodiscard]] constexpr int hints_unlocked(int checked, int pool) noexcept
{
    if (pool <= 0)
        return 0;
    int n = 0;
    while (n < kHintBoardRows && checked >= hint_threshold(n + 1, pool))
        ++n;
    return n;
}

static_assert(hints_unlocked(0, 0) == 0 && hints_unlocked(5, 0) == 0 && hints_unlocked(80, 100) == kHintBoardRows);

// Whether Panino shows the board. Without his OnNPCEvent hook the board cannot open, so he stays a vendor.
[[nodiscard]] constexpr bool hint_board_active(bool hooked, bool connected, bool save_attached) noexcept
{
    return hooked && connected && save_attached;
}

// Whether Panino takes no customers: the vendor lockout applies and he has no board to show.
[[nodiscard]] constexpr bool fetch_vendor_closed(bool vendor_lockout, bool board_active) noexcept
{
    return vendor_lockout && !board_active;
}

// `locations` in the order hints take them: by hash64 of seed, slot and id, so it is the same on every run of a seed and slot.
[[nodiscard]] std::vector<std::int64_t> hint_order(std::string_view seed, int slot, const std::set<std::int64_t> &locations);

// AP names are untrusted and '<' opens a tag in the game's text renderer, which has no escape for it. Angle brackets become parentheses and
// control characters become spaces.
[[nodiscard]] std::string sanitize_game_text(std::string_view text);

// "<owner>'s <item> is at <location>", or "Your ..." for our own item, sanitized and at most kHintTextMax characters. Over that, the owner is cut
// first, then the item, then the location, each ending in "...".
[[nodiscard]] std::string format_hint(std::string_view owner, std::string_view item, std::string_view location, bool is_self);

struct HintRow
{
    std::string name;
    std::string desc;
};

// The save's hint locations that are on the board: ids in the slot's pool, and the first kHintBoardRows of those.
[[nodiscard]] std::vector<int> board_hints(const ApSaveState &save, const ApState &state);

// Text of board row `row` (0-based).
[[nodiscard]] HintRow hint_board_row(int row, const ApSaveState &save, const ApState &state, const ScoutStore &scouts);

// Gives each newly unlocked hint the first location in hint_order that is unchecked and not on the board. Call only while connected.
void update_hint_board(ApSaveState &save, const ApState &state);

// Scouts the board locations without a hint. The connect-time scout covers only unchecked locations, and a board location may be checked.
void scout_hint_board(const ApSaveState &save, const ApState &state, IApLink &link);

// The player opened the board: has the server hint every board location not yet hinted on this connection.
void announce_hint_board(const ApSaveState &save, const ApState &state, ScoutStore &scouts, IApLink &link);

} // namespace mth
