#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <limits>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "mocks/fake_game.hpp"
#include "mth/core/game/game_layout.hpp"
#include "mth/features/scene_gates/ladder_door_gate.hpp"
#include "pal/pal_module.hpp"

namespace
{

namespace layout = mth::layout;

constexpr int kWarpTypeStairs = 4;

struct FakeDoor
{
    explicit FakeDoor(int warp_type)
    {
        std::memcpy(bytes.data() + layout::kWarpDoorWarpTypeOff, &warp_type, sizeof(warp_type));
        set_enabled(true);
    }
    void set_enabled(bool on)
    {
        bytes[layout::kWarpDoorEnabledOff] = on ? 1 : 0;
    }
    [[nodiscard]] bool enabled() const
    {
        return bytes[layout::kWarpDoorEnabledOff] != 0;
    }
    std::array<unsigned char, 0x2d0> bytes{};
};

std::vector<FakeDoor *> g_room_doors;

// A FakeGame whose current room holds the given doors.
struct Room
{
    explicit Room(std::vector<FakeDoor *> doors)
    {
        g_room_doors = std::move(doors);
        // The entity lists exist only on builds with the appended API, and an appended entry must lie inside the published .text range.
        game.revision = 200000;
        pal::set_game_text_range(pal::TextRange{1, std::numeric_limits<std::size_t>::max() - 1});
        game.api.WorldGetEntityList = [](World *, const char *list, GameComponent **out, std::size_t cap)
        {
            if (std::string_view(list) != "WarpDoor")
                return std::size_t{0};
            for (std::size_t i = 0; out != nullptr && i < std::min(cap, g_room_doors.size()); ++i)
                out[i] = reinterpret_cast<GameComponent *>(g_room_doors[i]);
            return g_room_doors.size();
        };
    }
    ~Room()
    {
        g_room_doors.clear();
    }
    mth::test::FakeGame game;
};

} // namespace

TEST_CASE("ladder doors: without Climb the player cannot enter a door that leads onto a rope", "[ability][rope]")
{
    FakeDoor well{layout::kWarpTypeOntoRope};
    FakeDoor stairs{kWarpTypeStairs};
    Room room{{&stairs, &well}};
    mth::LadderDoorGate gate;

    gate.tick(/*climb_blocked=*/true);

    REQUIRE_FALSE(well.enabled());
    REQUIRE(stairs.enabled());
}

TEST_CASE("ladder doors: the door opens again once Climb arrives", "[ability][rope]")
{
    FakeDoor well{layout::kWarpTypeOntoRope};
    Room room{{&well}};
    mth::LadderDoorGate gate;

    gate.tick(true);
    gate.tick(false);

    REQUIRE(well.enabled());
}

TEST_CASE("ladder doors: with Climb, a door the game itself closed stays closed", "[ability][rope]")
{
    FakeDoor hatch{layout::kWarpTypeOntoRope};
    Room room{{&hatch}};
    mth::LadderDoorGate gate;
    hatch.set_enabled(false);

    gate.tick(false);

    REQUIRE_FALSE(hatch.enabled());
}

TEST_CASE("ladder doors: a door rebuilt by re-entering the room is closed again", "[ability][rope]")
{
    FakeDoor well{layout::kWarpTypeOntoRope};
    Room room{{&well}};
    mth::LadderDoorGate gate;

    gate.tick(true);
    gate.on_world_destroy();
    well.set_enabled(true);
    gate.tick(true);

    REQUIRE_FALSE(well.enabled());
}
