#pragma once

#include <functional>
#include <string>
#include <vector>

#include "mth/core/ap/ap_events.hpp"

namespace mth
{

class IApLink;
class ApState;
struct BannerSegment;
struct ApScoutInfo;

// Folds transport events into AP state on the game thread. Testable with a fake link.
class ApCoordinator
{
  public:
    // Callbacks run on the game thread from tick(). on_session_reset: an ApConnected or ApDisconnected was drained.
    // on_session_end: the link reports a different (seed, slot), just before that connection's ApConnected applies; never on a same seed+slot reconnect.
    // on_death gets the bounce's source (who died) and cause. on_event gets every event after the rest have run.
    ApCoordinator(IApLink &link, ApState &state, std::function<void(const std::string &source, const std::string &cause)> on_death = {},
                  std::function<void(const std::vector<BannerSegment> &)> on_broadcast = {}, std::function<void(const ApScoutInfo &)> on_scout = {},
                  std::function<void()> on_session_reset = {}, std::function<void()> on_session_end = {}, std::function<void(const ApEvent &)> on_event = {});

    // Drains the link's events. An ApConnected also scouts every unchecked location, without hints, so features can show what a location holds.
    void tick();

  private:
    IApLink &link_;
    ApState &state_;
    std::function<void(const std::string &source, const std::string &cause)> on_death_;
    std::function<void(const std::vector<BannerSegment> &)> on_broadcast_;
    std::function<void(const ApScoutInfo &)> on_scout_;
    std::function<void()> on_session_reset_;
    std::function<void()> on_session_end_;
    std::function<void(const ApEvent &)> on_event_;
};

} // namespace mth
