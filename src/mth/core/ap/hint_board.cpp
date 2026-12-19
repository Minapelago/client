#include "mth/core/ap/hint_board.hpp"

#include <algorithm>
#include <utility>

#include "mth/core/ap/ap_ids.hpp"
#include "mth/core/ap/ap_link.hpp"
#include "mth/core/ap/ap_state.hpp"
#include "mth/core/ap/scout_store.hpp"
#include "mth/core/game/hook_hash.hpp"
#include "mth/core/save/ap_save_state.hpp"
#include "pal/pal_log.hpp"

namespace mth
{
namespace
{

[[nodiscard]] bool is_utf8_continuation(char c)
{
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

[[nodiscard]] std::size_t char_count(std::string_view s)
{
    return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](char c) { return !is_utf8_continuation(c); }));
}

// Cuts to `max` characters, the last three of them "...", on a UTF-8 boundary.
[[nodiscard]] std::string clip(std::string s, std::size_t max)
{
    if (char_count(s) <= max)
        return s;
    const std::size_t keep = max > 3 ? max - 3 : 0;
    std::size_t bytes = 0;
    for (std::size_t chars = 0; bytes < s.size(); ++bytes)
        if (!is_utf8_continuation(s[bytes]) && chars++ == keep)
            break;
    s.resize(bytes);
    return s + "...";
}

[[nodiscard]] int checked_in_pool(const ApSaveState &save, const ApState &state)
{
    return static_cast<int>(std::count_if(save.checked().begin(), save.checked().end(), [&](int slot) { return state.is_valid_location(ap_loc_id(slot)); }));
}

[[nodiscard]] int pool_size(const ApState &state)
{
    return static_cast<int>(state.valid_locations().size());
}

} // namespace

std::vector<std::int64_t> hint_order(std::string_view seed, int slot, const std::set<std::int64_t> &locations)
{
    const std::string prefix = std::string(seed) + ":" + std::to_string(slot) + ":";
    std::vector<std::pair<std::uint64_t, std::int64_t>> keyed;
    keyed.reserve(locations.size());
    for (std::int64_t id : locations)
        keyed.emplace_back(hookhash::hash64(prefix + std::to_string(id)), id);
    std::sort(keyed.begin(), keyed.end());
    std::vector<std::int64_t> out;
    out.reserve(keyed.size());
    for (const auto &[hash, id] : keyed)
        out.push_back(id);
    return out;
}

std::string sanitize_game_text(std::string_view text)
{
    std::string out(text);
    for (char &c : out)
    {
        if (c == '<')
            c = '(';
        else if (c == '>')
            c = ')';
        else if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
            c = ' ';
    }
    return out;
}

std::string format_hint(std::string_view owner, std::string_view item, std::string_view location, bool is_self)
{
    constexpr std::size_t kOwnerClip = 20;
    constexpr std::size_t kItemClip = 40;

    std::string who = is_self ? std::string("Your") : sanitize_game_text(owner) + "'s";
    std::string what = sanitize_game_text(item);
    std::string where = sanitize_game_text(location);
    const auto total = [&] { return char_count(who) + char_count(what) + char_count(where) + std::string_view("  is at ").size(); };

    if (total() > kHintTextMax && !is_self)
        who = clip(sanitize_game_text(owner), kOwnerClip) + "'s";
    if (total() > kHintTextMax)
        what = clip(std::move(what), kItemClip);
    if (const std::size_t over = total() > kHintTextMax ? total() - kHintTextMax : 0; over != 0)
        where = clip(where, char_count(where) - over);
    return who + " " + what + " is at " + where;
}

std::vector<int> board_hints(const ApSaveState &save, const ApState &state)
{
    std::vector<int> out;
    for (int loc : save.hints())
        if (out.size() < static_cast<std::size_t>(kHintBoardRows) && state.is_valid_location(ap_loc_id(loc)))
            out.push_back(loc);
    return out;
}

HintRow hint_board_row(int row, const ApSaveState &save, const ApState &state, const ScoutStore &scouts)
{
    const std::vector<int> hints = board_hints(save, state);
    if (row >= 0 && static_cast<std::size_t>(row) < hints.size())
    {
        const int loc = hints[static_cast<std::size_t>(row)];
        HintRow out{"Hint " + std::to_string(row + 1) + (save.is_checked(loc) ? " (found)" : ""), "Still asking around. Come back in a moment."};
        if (const auto info = scouts.describe(ap_loc_id(loc)); info && !info->location_name.empty())
            out.desc = format_hint(info->player_alias, info->item_name, info->location_name, info->is_self);
        return out;
    }
    const int need = hint_threshold(row + 1, pool_size(state)) - checked_in_pool(save, state);
    if (need <= 0)
        return {"No hint", "Nothing is left to hint at."};
    return {"Locked", "Check " + std::to_string(need) + (need == 1 ? " more location" : " more locations")};
}

void update_hint_board(ApSaveState &save, const ApState &state)
{
    std::vector<int> hints = board_hints(save, state);
    const int checked = checked_in_pool(save, state);
    const auto unlocked = static_cast<std::size_t>(hints_unlocked(checked, pool_size(state)));
    const auto unchecked_hints = std::count_if(hints.begin(), hints.end(), [&](int loc) { return !save.is_checked(loc); });
    // Nothing to do unless a hint is owed and a location is free for it, which keeps the pool scan off the ticks where the board cannot change.
    if (hints.size() >= unlocked || pool_size(state) - checked - unchecked_hints <= 0)
        return;

    std::set<std::int64_t> open;
    for (std::int64_t id : state.valid_locations())
        if (!save.is_checked(static_cast<int>(id)) && std::find(hints.begin(), hints.end(), static_cast<int>(id)) == hints.end())
            open.insert(id);
    for (std::int64_t id : hint_order(state.seed(), state.player_slot(), open))
    {
        if (hints.size() >= unlocked)
            break;
        hints.push_back(static_cast<int>(id));
        save.add_hint(static_cast<int>(id));
        pal::logf(pal::LogLevel::Info, "hints: hint %zu unlocked at location %lld", hints.size(), static_cast<long long>(id));
    }
    // Staged state reaches disk with the next game save, so a choice is durable from then on.
    save.stage();
}

void scout_hint_board(const ApSaveState &save, const ApState &state, IApLink &link)
{
    const std::vector<int> hints = board_hints(save, state);
    if (!hints.empty())
        link.scout_locations(std::vector<std::int64_t>(hints.begin(), hints.end()), false);
}

void announce_hint_board(const ApSaveState &save, const ApState &state, ScoutStore &scouts, IApLink &link)
{
    std::vector<std::int64_t> ids;
    for (int loc : board_hints(save, state))
        if (scouts.mark_hinted(ap_loc_id(loc)))
            ids.push_back(ap_loc_id(loc));
    if (!ids.empty())
        link.scout_locations(ids, true);
}

} // namespace mth
