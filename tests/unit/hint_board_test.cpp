#include <algorithm>
#include <cstdint>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "mocks/fake_ap_link.hpp"
#include "mth/core/ap/ap_state.hpp"
#include "mth/core/ap/hint_board.hpp"
#include "mth/core/ap/scout_store.hpp"
#include "mth/core/save/ap_save_state.hpp"

namespace
{

mth::ApSaveState detached()
{
    return mth::ApSaveState([] { return std::nullopt; }, [](std::string_view) {});
}

// A slot whose pool is locations 1..pool, none checked on the server.
void connect_with(mth::ApState &s, int pool, std::string seed = "SEED")
{
    std::vector<std::int64_t> missing(static_cast<std::size_t>(pool));
    std::iota(missing.begin(), missing.end(), 1);
    s.apply(mth::ApConnected{std::move(seed), "{}", 1, {}, std::move(missing)});
}

// Checks unchecked pool locations that are not on the board until `count` are checked.
void check_up_to(mth::ApSaveState &save, int count)
{
    for (int loc = 1; static_cast<int>(save.checked().size()) < count; ++loc)
        if (std::find(save.hints().begin(), save.hints().end(), loc) == save.hints().end())
            save.mark_checked(loc);
}

std::size_t visible_chars(const std::string &s)
{
    return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xc0) != 0x80; }));
}

} // namespace

TEST_CASE("hint_board: hint k unlocks at k tenths of the pool, rounded up", "[mth][hints]")
{
    REQUIRE(mth::hints_unlocked(9, 100) == 0);
    REQUIRE(mth::hints_unlocked(10, 100) == 1);
    REQUIRE(mth::hints_unlocked(79, 100) == 7);
    REQUIRE(mth::hints_unlocked(80, 100) == 8);
    REQUIRE(mth::hints_unlocked(100, 100) == 8);

    // 10% of 105 is 10.5, so the first hint needs 11.
    REQUIRE(mth::hints_unlocked(10, 105) == 0);
    REQUIRE(mth::hints_unlocked(11, 105) == 1);

    // A pool under ten still needs a check for the first hint.
    REQUIRE(mth::hints_unlocked(0, 3) == 0);
    REQUIRE(mth::hints_unlocked(1, 3) == 3);
    REQUIRE(mth::hints_unlocked(3, 3) == 8);
}

TEST_CASE("hint_board: the hint order depends only on seed, slot and the locations", "[mth][hints]")
{
    const std::set<std::int64_t> locations{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 1000, 10001};
    const auto order = mth::hint_order("SEED", 1, locations);

    REQUIRE(order == mth::hint_order("SEED", 1, locations));
    REQUIRE(std::set<std::int64_t>(order.begin(), order.end()) == locations);
    REQUIRE(order != mth::hint_order("OTHER", 1, locations));
    REQUIRE(order != mth::hint_order("SEED", 2, locations));
}

TEST_CASE("hint_board: an unlocked hint takes an unchecked, unused location and keeps it", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 100);
    mth::ScoutStore scouts;
    mth::ApSaveState save = detached();

    check_up_to(save, 9);
    mth::update_hint_board(save, state);
    REQUIRE(save.hints().empty());

    check_up_to(save, 10);
    mth::update_hint_board(save, state);
    REQUIRE(save.hints().size() == 1);
    const int first = save.hints()[0];
    REQUIRE_FALSE(save.is_checked(first));
    // The first unchecked location in the seed's order.
    const auto order = mth::hint_order("SEED", 1, state.valid_locations());
    REQUIRE(first == *std::find_if(order.begin(), order.end(), [&](std::int64_t id) { return !save.is_checked(static_cast<int>(id)); }));

    // Finding the hinted location and unlocking two more leaves the first hint alone.
    save.mark_checked(first);
    check_up_to(save, 30);
    mth::update_hint_board(save, state);
    REQUIRE(save.hints().size() == 3);
    REQUIRE(save.hints()[0] == first);
    REQUIRE(std::set<int>(save.hints().begin(), save.hints().end()).size() == 3);
    REQUIRE_FALSE(save.is_checked(save.hints()[1]));
    REQUIRE_FALSE(save.is_checked(save.hints()[2]));

    // The choices survive a save and load.
    mth::ApSaveState reloaded = detached();
    reloaded.deserialize(save.serialize());
    REQUIRE(reloaded.hints() == save.hints());
    mth::update_hint_board(reloaded, state);
    REQUIRE(reloaded.hints() == save.hints());
}

TEST_CASE("hint_board: a hint with no unchecked location left stays without one", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 3);
    mth::ScoutStore scouts;
    mth::ApSaveState save = detached();

    save.mark_checked(1);
    mth::update_hint_board(save, state);
    // Three hints are unlocked and two locations are unchecked.
    REQUIRE(save.hints().size() == 2);
    REQUIRE(mth::hint_board_row(2, save, state, scouts).name == "No hint");
    REQUIRE(mth::hint_board_row(3, save, state, scouts).name == "Locked");
}

TEST_CASE("hint_board: unlocking tells the server nothing, and opening the board hints each unlocked location once", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 100);
    mth::ScoutStore scouts;
    mth::ApSaveState save = detached();

    check_up_to(save, 20);
    mth::update_hint_board(save, state);
    REQUIRE(save.hints().size() == 2);
    const std::vector<std::int64_t> board(save.hints().begin(), save.hints().end());
    REQUIRE(link.scouted_locations.empty());

    mth::announce_hint_board(save, state, scouts, link);
    REQUIRE(link.hinted_locations == board);
    mth::announce_hint_board(save, state, scouts, link);
    REQUIRE(link.hinted_locations == board);

    // A new connection hints the same locations again; the server drops hints it already has.
    scouts.forget_hints();
    link.hinted_locations.clear();
    mth::announce_hint_board(save, state, scouts, link);
    REQUIRE(link.hinted_locations == board);
}

TEST_CASE("hint_board: the connect scout of the board asks for names without hinting", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 100);
    mth::ApSaveState save = detached();

    mth::scout_hint_board(save, state, link);
    REQUIRE(link.scouted_locations.empty());

    check_up_to(save, 20);
    mth::update_hint_board(save, state);
    save.mark_checked(save.hints()[0]);
    mth::scout_hint_board(save, state, link);
    REQUIRE(link.scouted_locations == std::vector<std::int64_t>(save.hints().begin(), save.hints().end()));
    REQUIRE(link.hinted_locations.empty());
}

TEST_CASE("hint_board: an empty pool unlocks nothing", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 0);
    mth::ScoutStore scouts;
    mth::ApSaveState save = detached();

    REQUIRE(mth::hints_unlocked(0, 0) == 0);
    mth::update_hint_board(save, state);
    mth::announce_hint_board(save, state, scouts, link);
    REQUIRE(save.hints().empty());
    REQUIRE(link.scouted_locations.empty());
    REQUIRE(mth::hint_board_row(0, save, state, scouts).name == "No hint");
}

TEST_CASE("hint_board: saved hints outside the pool or past the eighth are ignored", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 100);
    mth::ScoutStore scouts;
    mth::ApSaveState save = detached();
    // 5000 is not one of the slot's locations, and 11 and 12 are the ninth and tenth valid ones.
    save.deserialize("h 3\nh 5000\nh 4\nh 5\nh 6\nh 7\nh 8\nh 9\nh 10\nh 11\nh 12\n");

    REQUIRE(mth::board_hints(save, state) == std::vector<int>{3, 4, 5, 6, 7, 8, 9, 10});
    REQUIRE(mth::hint_board_row(1, save, state, scouts).name == "Hint 2");

    const std::vector<std::int64_t> board{3, 4, 5, 6, 7, 8, 9, 10};
    mth::scout_hint_board(save, state, link);
    REQUIRE(link.scouted_locations == board);
    mth::announce_hint_board(save, state, scouts, link);
    REQUIRE(link.hinted_locations == board);

    // A full board takes no more hints, however many checks come in.
    check_up_to(save, 90);
    const std::string before = save.serialize();
    mth::update_hint_board(save, state);
    REQUIRE(mth::board_hints(save, state) == std::vector<int>{3, 4, 5, 6, 7, 8, 9, 10});
    REQUIRE(save.hints().size() == 11);
    REQUIRE(save.serialize() == before);
}

TEST_CASE("hint_board: Panino shows the board only with a session, and is shut only when locked out without one", "[mth][hints]")
{
    // Never connected: the ordinary vendor.
    REQUIRE_FALSE(mth::hint_board_active(true, false, false));
    REQUIRE_FALSE(mth::fetch_vendor_closed(false, false));
    // Connected with the session's save attached: the board, lockout or not.
    REQUIRE(mth::hint_board_active(true, true, true));
    REQUIRE_FALSE(mth::fetch_vendor_closed(true, true));
    // Connected before the save attaches, or after the link dropped: shut.
    REQUIRE_FALSE(mth::hint_board_active(true, true, false));
    REQUIRE(mth::fetch_vendor_closed(true, false));
    // A build where his event handler cannot be hooked has no board.
    REQUIRE_FALSE(mth::hint_board_active(false, true, true));
}

TEST_CASE("hint_board: rows read as locked, hinted or found", "[mth][hints]")
{
    mth::test::FakeApLink link;
    mth::ApState state;
    connect_with(state, 100);
    mth::ScoutStore scouts;
    mth::ApSaveState save = detached();

    check_up_to(save, 8);
    REQUIRE(mth::hint_board_row(0, save, state, scouts).name == "Locked");
    REQUIRE(mth::hint_board_row(0, save, state, scouts).desc == "Check 2 more locations");
    REQUIRE(mth::hint_board_row(1, save, state, scouts).desc == "Check 12 more locations");
    check_up_to(save, 9);
    REQUIRE(mth::hint_board_row(0, save, state, scouts).desc == "Check 1 more location");

    check_up_to(save, 20);
    mth::update_hint_board(save, state);
    const int theirs = save.hints()[0];
    const int ours = save.hints()[1];
    REQUIRE(mth::hint_board_row(0, save, state, scouts).name == "Hint 1");

    mth::ApScoutInfo reply;
    reply.our_slot = 1;
    reply.items = {{theirs, 77, 2, 0u}, {ours, 3001, 1, 1u}};
    reply.players = {{1, {"Mina", "Mina The Hollower"}}, {2, {"Alice", "Tunic"}}};
    reply.item_names = {{{2, 77}, "Hero Relic"}, {{1, 3001}, "Burrow"}};
    reply.location_names = {{theirs, "Ossex: Sewer Chest"}, {ours, "Bayou: Frog Bone"}};
    scouts.merge(reply);

    REQUIRE(mth::hint_board_row(0, save, state, scouts).desc == "Alice's Hero Relic is at Ossex: Sewer Chest");
    REQUIRE(mth::hint_board_row(1, save, state, scouts).desc == "Your Burrow is at Bayou: Frog Bone");

    save.mark_checked(theirs);
    REQUIRE(mth::hint_board_row(0, save, state, scouts).name == "Hint 1 (found)");
    REQUIRE(mth::hint_board_row(0, save, state, scouts).desc == "Alice's Hero Relic is at Ossex: Sewer Chest");
}

TEST_CASE("hint_board: names cannot open a text tag or break the line", "[mth][hints]")
{
    const std::string text = mth::format_hint("<f cn=mina>Al</f>", "50% [!Mina] <b action=jump>", "Line\nbreak\tTab", false);
    REQUIRE(text.find_first_of("<>\n\t") == std::string::npos);
    // The printf and token characters are inert on the text component path and stay readable.
    REQUIRE(text.find("50% [!Mina]") != std::string::npos);
    REQUIRE(mth::sanitize_game_text("a<b>c") == "a(b)c");
}

TEST_CASE("hint_board: long hints are cut to the description box, location last", "[mth][hints]")
{
    const std::string long_name(60, 'n');
    const std::string long_item(90, 'i');
    const std::string location = "Ossex Sewers: Bone Behind the Cracked Wall";

    // Cutting the owner and the item is enough, so the location is whole.
    const std::string kept = mth::format_hint(long_name, long_item, location, false);
    REQUIRE(visible_chars(kept) <= mth::kHintTextMax);
    REQUIRE(kept.ends_with(" is at " + location));
    REQUIRE(kept.find("...'s ") != std::string::npos);

    const std::string cut = mth::format_hint(long_name, long_item, std::string(200, 'L'), false);
    REQUIRE(visible_chars(cut) == mth::kHintTextMax);
    REQUIRE(cut.ends_with("L..."));

    // Multi-byte characters count once and are never split.
    const std::string wide = mth::format_hint("Zoë", "Épée", std::string(200, 'L') + "é", true);
    REQUIRE(visible_chars(wide) == mth::kHintTextMax);

    const std::string fits = mth::format_hint("Bob", "Sword", "Bayou: Chest", false);
    REQUIRE(fits == "Bob's Sword is at Bayou: Chest");
}

TEST_CASE("hint_board: a save with no hint lines loads, and unknown lines are skipped", "[mth][hints][save]")
{
    mth::ApSaveState old = detached();
    old.deserialize("c 4\nc 9\ng 0\ns 2\n");
    REQUIRE(old.hints().empty());
    REQUIRE(old.is_checked(9));
    REQUIRE(old.game_slot() == 2);

    // An older client reads the h lines the way this one reads a tag it does not know.
    mth::ApSaveState next = detached();
    next.deserialize("c 4\nz 77\nh 12\nh 5\ng 0\ns 2\n");
    REQUIRE(next.hints() == std::vector<int>{12, 5});
    REQUIRE(next.is_checked(4));
    REQUIRE(next.is_granted(0));
    REQUIRE(next.game_slot() == 2);
}
