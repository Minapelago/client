#include <array>
#include <cstdint>
#include <cstring>
#include <set>

#include <catch2/catch_test_macros.hpp>

#include "mth/core/ap/ap_ids.hpp"
#include "mth/core/ap/ap_state.hpp"
#include "mth/core/game/game_layout.hpp"
#include "mth/core/game/rope_table.hpp"
#include "mth/features/rope_shuffle.hpp"

namespace
{

namespace layout = mth::layout;

// Left out of the table.
constexpr std::uint64_t kWellRopeKey = 0xe46c7d80ae3b7f08ull;     // Septemburg well
constexpr std::uint64_t kEngineerRopeKey = 0x1619f0f6bec71573ull; // one of the two the Engineer boss fight locks

// A ClimbingRope as the game builds it (idle, enabled), with the entity and spawn point its name key is read through.
struct FakeRope
{
    explicit FakeRope(std::uint64_t name_key)
    {
        std::memcpy(spawn.data() + layout::kSpawnPointNameKeyOff, &name_key, sizeof(name_key));
        void *p = spawn.data();
        std::memcpy(entity.data() + layout::kEntitySpawnPointOff, &p, sizeof(p));
        p = entity.data();
        std::memcpy(bytes.data() + layout::kKeyBlockEntityRefOff, &p, sizeof(p));
        set_state(layout::kRopeStateIdle);
        bytes[layout::kRopeEnabledOff] = 1;
    }
    void set_state(int s)
    {
        std::memcpy(bytes.data() + layout::kRopeStateOff, &s, sizeof(s));
    }
    // The game's own lock on a boss rope.
    void boss_lock()
    {
        bytes[layout::kRopeEnabledOff] = 0;
        set_state(layout::kRopeStateHidden);
    }
    // The game's state machine: it takes a pending request, and the hidden state goes back to idle once the rope is enabled.
    void run_state_machine()
    {
        if (bytes[layout::kRopeStatePendingOff] != 0)
        {
            std::memcpy(bytes.data() + layout::kRopeStateOff, bytes.data() + layout::kRopeNextStateOff, sizeof(int));
            bytes[layout::kRopeStatePendingOff] = 0;
        }
        if (hidden() && enabled())
            set_state(layout::kRopeStateIdle);
    }
    [[nodiscard]] bool hidden() const
    {
        int s = 0;
        std::memcpy(&s, bytes.data() + layout::kRopeStateOff, sizeof(s));
        return s == layout::kRopeStateHidden;
    }
    [[nodiscard]] bool enabled() const
    {
        return bytes[layout::kRopeEnabledOff] != 0;
    }
    [[nodiscard]] bool uncoiled() const
    {
        return bytes[layout::kRopeUncoiledOff] != 0;
    }

    std::array<unsigned char, 0x360> bytes{};
    std::array<unsigned char, 0x48> entity{};
    std::array<unsigned char, 0xd8> spawn{};
};

// ApState is not movable, so a helper cannot return one.
struct Session
{
    explicit Session(bool rope_shuffle)
    {
        state.apply(mth::ApConnected{.slot_data = "{}", .player_slot = 1, .config = {.rope_shuffle = rope_shuffle}});
    }
    mth::ApState state;
};

// One frame for one rope: the session tick, the rope's UpdateState pre-hook, then the game's state machine.
void frame(mth::RopeShuffle &ropes, const mth::ApState &state, FakeRope &rope, bool enforce = true)
{
    ropes.tick(state, enforce);
    ropes.before_update_state(rope.bytes.data());
    rope.run_state_machine();
}

} // namespace

TEST_CASE("rope shuffle: a rope whose item has not arrived is hidden and takes no player", "[rope_shuffle]")
{
    Session session{true};
    FakeRope rope{mth::kRopeNameKeys[0]};
    mth::RopeShuffle ropes;

    frame(ropes, session.state, rope);

    REQUIRE(rope.hidden());
    REQUIRE_FALSE(rope.enabled());
}

TEST_CASE("rope shuffle: receiving a rope's item brings that rope back and no other", "[rope_shuffle]")
{
    Session session{true};
    FakeRope rope{mth::kRopeNameKeys[3]};
    FakeRope other{mth::kRopeNameKeys[4]};
    mth::RopeShuffle ropes;
    frame(ropes, session.state, rope);
    frame(ropes, session.state, other);

    session.state.inject_received_item(mth::kRopeItemBase + 3);
    frame(ropes, session.state, rope);
    frame(ropes, session.state, other);

    REQUIRE(rope.enabled());
    REQUIRE_FALSE(rope.hidden());
    REQUIRE_FALSE(other.enabled());
}

TEST_CASE("rope shuffle: a coiled rope drops by itself once its item arrives", "[rope_shuffle]")
{
    Session session{true};
    FakeRope rope{mth::kRopeNameKeys[3]};
    mth::RopeShuffle ropes;
    frame(ropes, session.state, rope);
    REQUIRE_FALSE(rope.uncoiled());

    session.state.inject_received_item(mth::kRopeItemBase + 3);
    frame(ropes, session.state, rope);
    frame(ropes, session.state, rope);

    REQUIRE(rope.uncoiled());
}

TEST_CASE("rope shuffle: a rope dropped by its item is saved as dropped", "[rope_shuffle]")
{
    static float saved = 0.0f;
    static void *saved_for = nullptr;
    saved = 0.0f;
    saved_for = nullptr;
    Session session{true};
    FakeRope rope{mth::kRopeNameKeys[3]};
    mth::RopeShuffle ropes;
    ropes.set_ref_save_data(
        [](void *spawn_point, int)
        {
            saved_for = spawn_point;
            return &saved;
        });

    session.state.inject_received_item(mth::kRopeItemBase + 3);
    frame(ropes, session.state, rope);

    REQUIRE(saved == 1.0f);
    REQUIRE(saved_for == rope.spawn.data());
}

TEST_CASE("rope shuffle: with the shuffle off a coiled rope waits for the player", "[rope_shuffle]")
{
    Session session{false};
    FakeRope rope{mth::kRopeNameKeys[3]};
    mth::RopeShuffle ropes;

    frame(ropes, session.state, rope);

    REQUIRE_FALSE(rope.uncoiled());
}

TEST_CASE("rope shuffle: a rope item id past the table unlocks nothing", "[rope_shuffle]")
{
    Session session{true};
    session.state.inject_received_item(mth::kRopeItemBase + mth::kRopeCount);
    session.state.inject_received_item(mth::kRopeItemBase + 999);
    FakeRope rope{mth::kRopeNameKeys[mth::kRopeCount - 1]};
    mth::RopeShuffle ropes;

    frame(ropes, session.state, rope);

    REQUIRE(rope.hidden());
    REQUIRE_FALSE(rope.enabled());
}

TEST_CASE("rope shuffle: a rope outside the table is left alone", "[rope_shuffle]")
{
    Session session{true};
    FakeRope well{kWellRopeKey};
    FakeRope boss{kEngineerRopeKey};
    boss.boss_lock();
    const auto well_before = well.bytes;
    const auto boss_before = boss.bytes;
    mth::RopeShuffle ropes;

    frame(ropes, session.state, well);
    frame(ropes, session.state, boss);

    REQUIRE(well.bytes == well_before);
    REQUIRE(boss.bytes == boss_before);
}

TEST_CASE("rope shuffle: nothing is locked when the seed does not shuffle ropes or the save is not the session's", "[rope_shuffle]")
{
    FakeRope rope{mth::kRopeNameKeys[0]};
    mth::RopeShuffle ropes;

    frame(ropes, Session{false}.state, rope);
    REQUIRE(rope.enabled());
    REQUIRE_FALSE(rope.hidden());

    const Session shuffled{true};
    frame(ropes, shuffled.state, rope);
    REQUIRE_FALSE(rope.enabled());
    frame(ropes, shuffled.state, rope, /*enforce=*/false);
    REQUIRE(rope.enabled());
    REQUIRE_FALSE(rope.hidden());
}

TEST_CASE("rope shuffle: the console switch locks ropes without a session", "[rope_shuffle]")
{
    const mth::ApState offline;
    FakeRope rope{mth::kRopeNameKeys[0]};
    mth::RopeShuffle ropes;

    ropes.set_console_shuffle(true);
    frame(ropes, offline, rope);
    REQUIRE(rope.hidden());

    ropes.set_console_shuffle(false);
    frame(ropes, offline, rope);
    REQUIRE(rope.enabled());
}

TEST_CASE("rope shuffle: the console switch wins over a seed without the option", "[rope_shuffle]")
{
    Session session{false};
    FakeRope rope{mth::kRopeNameKeys[0]};
    mth::RopeShuffle ropes;

    ropes.set_console_shuffle(true);
    frame(ropes, session.state, rope);

    REQUIRE(rope.hidden());
}

TEST_CASE("rope table: every rope has its own key and its own item id inside the rope segment", "[rope_shuffle][contract]")
{
    std::set<std::uint64_t> keys;
    std::set<std::int64_t> ids;
    for (const std::uint64_t key : mth::kRopeNameKeys)
    {
        const std::int64_t id = mth::kRopeItemBase + mth::rope_index_for_key(key);
        INFO(std::hex << key);
        CHECK(key != 0);
        CHECK(id >= mth::kRopeItemBase);
        CHECK(id < mth::kRopeItemBase + 1000);
        CHECK(keys.insert(key).second);
        CHECK(ids.insert(id).second);
    }
    CHECK(mth::rope_index_for_key(mth::kRopeNameKeys[0]) == 0);
    CHECK_FALSE(mth::is_trap_item(mth::kRopeItemBase));
    CHECK_FALSE(mth::is_vanilla_game_item(mth::kRopeItemBase));
}

TEST_CASE("rope table: the boss ropes, the train ladder, Pinky's ladder and the well rope are not shuffled", "[rope_shuffle][contract]")
{
    const std::uint64_t left_out[] = {
        kEngineerRopeKey,
        0x2a8d6a4aaab9b343, // the other Engineer rope
        0x6436498a6ac58250, // train roof ladder
        0xfbaa257845b11968, // Pinky's ladder
        kWellRopeKey,
    };
    for (const std::uint64_t key : left_out)
    {
        INFO(std::hex << key);
        CHECK(mth::rope_index_for_key(key) < 0);
    }
}
