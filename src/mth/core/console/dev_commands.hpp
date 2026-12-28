#pragma once

#include <string>
#include <vector>

namespace mth
{

enum class CommandKind
{
    None,    // empty/whitespace-only input
    Unknown, // first token matched no command
    Help,
    Clear,
    Status,
    Gate, // args: [] (show verdict) | [enforce, on|off]
    Items,
    GiveItem,     // args: [ap_item_id]
    RemoveLock,   // args: [slot]
    Modifier,     // args: [idx, on|off]
    ModifierLock, // args: [] (status), [lock|unlock|on|off]
    StatCaps,     // args: [attack, defense, sidearm] per-stat cap-up counts (0 = frozen)
    Ability,      // args: [name, on|off]
    Connect,      // args: [server, slot, (optional) password]
    Disconnect,
    LitLamps,   // args: [lamp indices 0..5 | off] (force Ossex fountain lamps lit; offline test)
    SaveTest,   // args: dump|write|noflush|flush (save-takeover validation; dev only)
    Trap,       // args: [modifier idx, (optional) seconds] (fire an AP trap by hand; offline test)
    Switches,   // args: [] (log every rainbow switch in the live scene; #28 probe)
    Ghost,      // args: [] (toggle the ghost echo of the local player; dev only)
    BoneLabels, // args: [on|off] (label each bone in the room with its location id; dev only)
    Ropes,      // args: [on|off|list] (force rope shuffle on or off, over the seed; list logs this room's shuffled ropes)
    Sidearms    // args: [on|off] (force sidearm shuffle on or off, over the seed)
};

struct ParsedCommand
{
    CommandKind kind{CommandKind::None};
    std::vector<std::string> args; // tokens after the command word
    std::string verb;              // the raw first token (for Unknown messages)
};

// Splits on whitespace, maps first token to CommandKind (case-insensitive). Empty input -> None.
ParsedCommand parse_command(const std::string &line);

} // namespace mth
