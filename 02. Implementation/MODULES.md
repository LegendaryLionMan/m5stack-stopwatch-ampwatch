# AMP Watch modules

| Area | Source | Notes |
|---|---|---|
| Station model and validation | [watch state](../src/watch/watch_state.cpp) | Shared with the native replay. |
| Audio and stream transport | [radio engine](../src/hw/device_radio.cpp), [feedback](../src/hw/device_feedback.cpp) | Core-0 decoder, speaker channel 0 for PCM, channel 1 for UI sounds. |
| Panel and power | [display](../src/hw/device_display.cpp), [power](../src/hw/device_power.cpp) | C152 expander setup, LVGL buffers, USB-aware battery sleep and M5Unified telemetry. |
| Settings and companion | [storage](../src/hw/device_storage.cpp), [portal](../src/hw/device_portal.cpp), [HTML card](../quick-reference.html) | NVS settings and native transports specific to AMP Watch. |
| Preview and test fixtures | [native runner](../src/main_native.cpp), [screenshots](../qa_screenshots) | SDL test and golden-frame verification. |
