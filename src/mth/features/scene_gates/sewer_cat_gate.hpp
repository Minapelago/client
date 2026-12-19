#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "mth/features/scene_gates/scene_walk.hpp"

namespace mth
{

// Makes the sewer-cat fetch vendor ("Panino") non-interactible while should_disable() is true (#88). Vanilla, he takes an order for an item still in the world
// and later spawns the real pickup, handing over an item AP never routed.
//
// Found by scene walk. Only the prompt is suppressed: his UpdateState still delivers orders already in the save. When should_disable() turns false
// the gate gives the prompt back if it was the one that took it.
//
// The walk repeats because he is reconstructed on each appearance. No game pointer is dereferenced across ticks.
class SewerCatGate
{
  public:
    explicit SewerCatGate(std::function<bool()> should_disable);

    void tick();             // game thread; walks nothing unless should_disable() or a vendor it disabled may need enabling
    void on_world_destroy(); // re-walk on the next tick

  private:
    void set_vendor(void *behavior, void *sibling_interact, bool sibling_unique, bool disable);

    std::function<bool()> should_disable_;
    bool warned_no_interact_{false};   // found him, could not attribute an interact component to him
    void *disabled_interact_{nullptr}; // the interact component this gate disabled; compared, never dereferenced
    SceneWalker walker_{"panino", "the fetch vendor", " (#88)"};
};

} // namespace mth
