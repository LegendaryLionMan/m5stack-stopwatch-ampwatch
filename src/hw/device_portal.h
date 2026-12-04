#pragma once

#include <cstddef>
#include <cstdint>

#include "perf_bench.h"
#include "watch/watch_state.h"

namespace watch {
namespace hw {

enum class PortalAction : uint8_t {
  ApplyConfig = 0,
  ResetConfig = 1,
  EraseCoredump = 2,
  PortalOn = 3,
  PortalOff = 4,
  TestBeep = 5,
  TestHaptic = 6,
  ToggleEl = 7,
  CycleMode = 8,
  RadioToggle = 9,
  RadioNext = 10,
  RadioPrev = 11,
  RadioTune = 12,
  VolumeUp = 13,
  VolumeDown = 14,
  SleepCycle = 15,
  ResetSteps = 16,
  LcdTest = 17,
  AlarmToggle = 18,
  AlarmHour = 19,
  AlarmMin = 20,
  AlarmRadioToggle = 21,
#if STOPWATCH_BENCH
  ResetPerf = 22,
  BenchModeRadio = 23,
  BenchFreezeUi = 24,
  BenchUnfreezeUi = 25,
#endif
};

struct PortalEvents {
  static constexpr size_t kMaxQueuedActions = 32;
  PortalAction actions[kMaxQueuedActions] = {};
  uint8_t action_count = 0;
  bool network_changed = false;
  bool ssid_cleared = false;
  bool feedback_changed = false;
  bool station_changed = false;

  bool enqueue_action(PortalAction action) {
    if (action_count >= kMaxQueuedActions) return false;
    actions[action_count++] = action;
    return true;
  }
};

struct PortalRuntimeContext {
  const State* state = nullptr;
  WatchConfig* config = nullptr;
  const char* coredump_summary = "";
  const char* reset_reason = "";
};

bool start_portal(bool start_softap);
void stop_portal();
bool portal_is_active();
bool portal_softap_active();
const char* portal_ssid();
const char* portal_password();
const char* portal_setup_key();
void portal_address(char* out, size_t out_size);

PortalEvents poll_portal_and_serial(const PortalRuntimeContext& ctx);

}  // namespace hw
}  // namespace watch
