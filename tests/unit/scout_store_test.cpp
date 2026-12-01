#include <catch2/catch_test_macros.hpp>

#include "mth/core/ap/scout_store.hpp"

namespace
{

mth::ApScoutInfo reply()
{
    mth::ApScoutInfo info;
    info.our_slot = 1;
    info.items = {{5, 3001, 1, 1u}, {6, 77, 2, 0u}, {10003, 77, 3, 4u}};
    info.players = {{1, {"Mina", "Mina The Hollower"}}, {2, {"Alice", "Tunic"}}, {3, {"Bob", "Celeste"}}};
    info.item_names = {{{1, 3001}, "Burrow"}, {{2, 77}, "Hero Relic"}, {{3, 77}, "Strawberry"}};
    return info;
}

} // namespace

TEST_CASE("scout_store: a scouted location reports the item, its receiver and whether it is ours", "[mth][scout]")
{
    mth::ScoutStore store;
    store.merge(reply());

    const auto ours = store.describe(5);
    REQUIRE(ours);
    REQUIRE(ours->item_name == "Burrow");
    REQUIRE(ours->is_self);
    REQUIRE(ours->item_flags == 1u);

    const auto theirs = store.describe(6);
    REQUIRE(theirs);
    REQUIRE(theirs->item_name == "Hero Relic");
    REQUIRE(theirs->player_alias == "Alice");
    REQUIRE(theirs->player_game == "Tunic");
    REQUIRE_FALSE(theirs->is_self);

    REQUIRE(store.find(6)->item == 77);
    REQUIRE(store.find(6)->player == 2);
    REQUIRE(store.player_game(3) == "Celeste");
}

TEST_CASE("scout_store: the same item id in two games keeps each game's name", "[mth][scout]")
{
    mth::ScoutStore store;
    store.merge(reply());

    REQUIRE(store.describe(6)->item_name == "Hero Relic");
    REQUIRE(store.describe(10003)->item_name == "Strawberry");
}

TEST_CASE("scout_store: an unscouted location has nothing to show", "[mth][scout]")
{
    mth::ScoutStore store;
    store.merge(reply());

    REQUIRE_FALSE(store.find(999));
    REQUIRE_FALSE(store.describe(999));
    REQUIRE(store.player_game(9).empty());
}

TEST_CASE("scout_store: a later reply adds to the earlier ones", "[mth][scout]")
{
    mth::ScoutStore store;
    store.merge(reply());
    mth::ApScoutInfo more;
    more.our_slot = 1;
    more.items = {{8, 3002, 1, 2u}};
    more.item_names = {{{1, 3002}, "Grapple"}};
    store.merge(more);

    REQUIRE(store.describe(8)->item_name == "Grapple");
    REQUIRE(store.describe(8)->is_self);
    REQUIRE(store.describe(6)->item_name == "Hero Relic");
}

TEST_CASE("scout_store: a location is offered for a hint once per connection", "[mth][scout]")
{
    mth::ScoutStore store;
    REQUIRE(store.mark_hinted(5));
    REQUIRE_FALSE(store.mark_hinted(5));
    REQUIRE(store.mark_hinted(6));
}

TEST_CASE("scout_store: forgetting the hints offers a location again and keeps its scouted item", "[mth][scout]")
{
    mth::ScoutStore store;
    store.merge(reply());
    REQUIRE(store.mark_hinted(6));

    store.forget_hints();

    REQUIRE(store.mark_hinted(6));
    REQUIRE(store.find(6)->item == 77);
}
