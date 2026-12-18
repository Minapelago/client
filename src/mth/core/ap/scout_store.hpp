#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

#include "mth/core/ap/ap_events.hpp"

namespace mth
{

// What the server placed at each scouted location. Entries hold ids; names are stored once per player and per item. Game thread only.
class ScoutStore
{
  public:
    void merge(const ApScoutInfo &info)
    {
        our_slot_ = info.our_slot;
        for (const ScoutedItem &it : info.items)
            items_[it.location] = it;
        for (const auto &[slot, player] : info.players)
            players_[slot] = player;
        for (const auto &[key, name] : info.item_names)
            item_names_[key] = name;
        for (const auto &[id, name] : info.location_names)
            location_names_[id] = name;
    }

    // What the location holds; nullopt when it has not been scouted. Returned by value, so a later merge cannot invalidate it.
    [[nodiscard]] std::optional<ScoutedItem> find(std::int64_t location) const
    {
        const auto it = items_.find(location);
        return it != items_.end() ? std::optional<ScoutedItem>(it->second) : std::nullopt;
    }

    // The game a slot plays; empty for a player no scout reply has named.
    [[nodiscard]] std::string player_game(int slot) const
    {
        const auto it = players_.find(slot);
        return it != players_.end() ? it->second.game : std::string();
    }

    // Display strings for a scouted location; nullopt when it has not been scouted.
    [[nodiscard]] std::optional<ScoutInfo> describe(std::int64_t location) const
    {
        const std::optional<ScoutedItem> it = find(location);
        if (!it)
            return std::nullopt;
        ScoutInfo out;
        out.location = location;
        if (const auto name = item_names_.find({it->player, it->item}); name != item_names_.end())
            out.item_name = name->second;
        if (const auto p = players_.find(it->player); p != players_.end())
        {
            out.player_alias = p->second.alias;
            out.player_game = p->second.game;
        }
        if (const auto loc = location_names_.find(location); loc != location_names_.end())
            out.location_name = loc->second;
        out.item_flags = it->flags;
        out.is_self = it->player == our_slot_;
        return out;
    }

    // True the first time a location is asked about since the last forget_hints, so a caller hints each location once per connection.
    bool mark_hinted(std::int64_t location)
    {
        return hinted_.insert(location).second;
    }

    // True the first time a location is asked about since the last forget_hints. The hint board scouts its locations once per connection with it.
    bool mark_requested(std::int64_t location)
    {
        return requested_.insert(location).second;
    }

    // Called when a connection begins or ends. The scouted items stay.
    void forget_hints()
    {
        hinted_.clear();
        requested_.clear();
    }

  private:
    std::unordered_map<std::int64_t, ScoutedItem> items_;
    std::map<int, ScoutPlayer> players_;
    std::map<std::pair<int, std::int64_t>, std::string> item_names_; // by (receiving slot, item id): item ids are only unique within a game
    std::map<std::int64_t, std::string> location_names_;
    std::set<std::int64_t> hinted_;
    std::set<std::int64_t> requested_;
    int our_slot_{-1};
};

} // namespace mth
