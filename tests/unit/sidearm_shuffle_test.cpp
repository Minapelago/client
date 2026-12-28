#include <cstdint>

#include <catch2/catch_test_macros.hpp>

#include "mth/core/ap/ap_ids.hpp"
#include "mth/core/ap/ap_state.hpp"
#include "mth/features/sidearm_shuffle.hpp"

namespace
{

constexpr int kVoltHatchet = 21;
constexpr int kMistJar = 31;
constexpr int kDeflectorParasol = 33;
constexpr int kFishingRod = 34;

void connect(mth::ApState &state, bool sidearm_shuffle)
{
    state.apply(mth::ApConnected{.slot_data = "{}", .player_slot = 1, .config = {.sidearm_shuffle = sidearm_shuffle}});
}

void receive(mth::ApState &state, int index, std::int64_t item_id)
{
    state.apply(mth::ApItemReceived{.item = {.item_id = item_id, .index = index}});
}

} // namespace

TEST_CASE("sidearm shuffle: every sidearm but the Fishing Rod is locked until its item arrives", "[sidearms]")
{
    mth::ApState state;
    connect(state, true);
    mth::SidearmShuffle locks;
    locks.tick(state, true);
    for (int type = kVoltHatchet; type <= kDeflectorParasol; ++type)
        CHECK(locks.locked(type));
    CHECK_FALSE(locks.locked(kFishingRod));
    CHECK_FALSE(locks.locked(kVoltHatchet - 1));

    receive(state, 0, 7010); // Mist Jar Unlock
    locks.tick(state, true);
    CHECK_FALSE(locks.locked(kMistJar));
    CHECK(locks.locked(kMistJar - 1));
    CHECK(locks.locked(kMistJar + 1));

    receive(state, 1, 7000);
    receive(state, 2, 7012);
    locks.tick(state, true);
    CHECK_FALSE(locks.locked(kVoltHatchet));
    CHECK_FALSE(locks.locked(kDeflectorParasol));
}

TEST_CASE("sidearm shuffle: nothing is locked without the option, a session, or its own save", "[sidearms]")
{
    mth::SidearmShuffle locks;
    mth::ApState offline;
    locks.tick(offline, true);
    CHECK_FALSE(locks.locked(kMistJar));

    mth::ApState option_off;
    connect(option_off, false);
    locks.tick(option_off, true);
    CHECK_FALSE(locks.locked(kMistJar));

    mth::ApState option_on;
    connect(option_on, true);
    locks.tick(option_on, false); // a save the session does not own
    CHECK_FALSE(locks.locked(kMistJar));
    locks.tick(option_on, true);
    CHECK(locks.locked(kMistJar));
}

TEST_CASE("sidearm shuffle: another item with the sidearm's own id is not its unlock", "[sidearms]")
{
    mth::ApState state;
    connect(state, true);
    receive(state, 0, kMistJar);
    mth::SidearmShuffle locks;
    locks.tick(state, true);
    CHECK(locks.locked(kMistJar));
}
