#pragma once

#include "pal/scoped_hook.hpp"

namespace mth
{

class ApState;
class IApLink;
class RandoBridge;
class ScoutStore;

// While connected, Panino's shop opens as the hint board (core/ap/hint_board.hpp): unbuyable text rows plus Exit, and his two opening lines are
// reworded. Disconnected, every hook here passes through.
class PaninoHints
{
  public:
    PaninoHints(RandoBridge &rando, ScoutStore &scouts, ApState &state, IApLink &link);

    void tick(); // game thread; unlocks hints about once a second while connected

  private:
    pal::ScopedHook on_npc_event_;
    pal::ScopedHook replace_text_;
    int ticks_{0};
};

// True while Panino shows the board: connected, the session's save attached and his OnNPCEvent hooked. The vendor lockout yields to it.
[[nodiscard]] bool panino_hints_active();

// Shop::IsOutOfStock detour branch. True for the board's own ShopDef, which must read as stocked or ShopMenu::UpdateState leaves the menu, and for
// Panino's vanilla def while the board is active, so an exhausted vanilla stock does not send him to SewerCat_Out.
[[nodiscard]] bool panino_hints_in_stock(const void *shop_def);

// ShopMenu::SetCursor post-hook branch: writes the selected row's text. False when the menu is not the board.
bool panino_hints_set_text(void *shop_menu);

} // namespace mth
