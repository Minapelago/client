#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "mth/core/ap/broadcast.hpp"
#include "mth/core/ap/slot_data.hpp"

namespace mth
{

// NetworkItem classification bits.
inline constexpr unsigned kItemFlagProgression = 1u;
inline constexpr unsigned kItemFlagUseful = 2u;
inline constexpr unsigned kItemFlagTrap = 4u;

// A scouted location as the server reports it. Names live once per player and per item in ApScoutInfo and ScoutStore.
struct ScoutedItem
{
    std::int64_t location{};
    std::int64_t item{};
    int player{};     // receiving slot
    unsigned flags{}; // kItemFlag bits
};

struct ScoutPlayer
{
    std::string alias;
    std::string game;
};

// Display form of one scouted location, built on demand by ScoutStore::describe.
struct ScoutInfo
{
    std::int64_t location{};
    std::string item_name;
    std::string player_alias;
    std::string player_game;
    unsigned item_flags{};
    bool is_self{};
    std::string location_name;
};

// Description-widget text for a scouted location: recipient + their game, or a self form.
[[nodiscard]] inline std::string format_scout_desc(const ScoutInfo &info)
{
    if (info.is_self)
        return "for you";
    return "for " + info.player_alias + " (" + info.player_game + ")";
}

struct ReceivedItem
{
    std::int64_t item_id{};
    int index{}; // monotonic dedup cursor
    int player_from{};
    unsigned flags{};
};

// Inbound events: produced by the net thread, applied on the game thread.
struct ApConnected
{
    std::string seed;      // persistence key (with player_slot)
    std::string slot_data; // raw JSON, logged by size only; config below is the parsed form
    int player_slot{-1};
    std::vector<std::int64_t> checked_locations;
    std::vector<std::int64_t> missing_locations;
    SlotDataConfig config{}; // everything read out of slot_data
    int team{-1};
    std::vector<int> mina_slots; // other slots on our team playing this game
};
struct ApItemReceived
{
    ReceivedItem item;
};
// Locations the server reports checked (Connected full set + RoomUpdate deltas): Collect, same-slot coop, or connect-time self-heal.
// Reconciled locally without re-sending.
struct ApLocationsChecked
{
    std::vector<std::int64_t> ap_location_ids;
};
struct ApConnecting
{
};
struct ApDisconnected
{
};
struct ApConnectionRefused
{
    std::vector<std::string> errors;
};
struct ApStatusChanged
{
    std::string text;
};
struct ApDeathReceived
{
    std::string source; // who died: a slot name, or a character name from within the sender's game
    std::string cause;  // full sentence already naming the dead player; empty when the sender supplied none
};
// Filtered and pre-rendered on the net thread (apclientpp resolves names only there); the coordinator forwards it to the banner.
struct ApPrintBroadcast
{
    std::vector<BannerSegment> segments;
};
// One LocationScouts reply. Names are resolved on the net thread (apclientpp resolves them only there) and sent once per player and per item.
struct ApScoutInfo
{
    std::vector<ScoutedItem> items;
    std::map<int, ScoutPlayer> players;
    std::map<std::pair<int, std::int64_t>, std::string> item_names; // by (receiving slot, item id)
    std::map<std::int64_t, std::string> location_names;             // our own locations, by id
    int our_slot{-1};
};

// One key of a datastore SetReply or Retrieved. Untrusted: any client in the room can Set any key.
struct ApStored
{
    std::string key;
    int slot{-1};                      // the setter the server stamped; -1 for a Retrieved entry
    std::optional<std::int64_t> value; // when it is an integer
    std::vector<std::int64_t> ghost;   // the extra field "g" when it is an int array of at most kMaxWireInts
};

// The server authenticated a different (seed, player_slot) than this process was on. Emitted just before that connection's ApConnected so the old
// session drops first. Not emitted on a same seed+slot reconnect.
struct ApSessionEnded
{
};

using ApEvent = std::variant<ApConnected, ApConnecting, ApItemReceived, ApLocationsChecked, ApDisconnected, ApConnectionRefused, ApStatusChanged,
                             ApDeathReceived, ApPrintBroadcast, ApScoutInfo, ApSessionEnded, ApStored>;

} // namespace mth
