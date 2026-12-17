# AMP Watch requirements

## PUB-001 · Optional sharing

After the first public stable release, the owner may prepare one release for five destinations.
Reject unpublished tags, private repositories, mismatched revisions and invalid firmware. Never cross-post automatically.

| ID | Need | Acceptance |
|---|---|---|
| AMP-001 | Play internet radio on the C152 speaker. | Test an MP3 and AAC station, start and stop, and confirm channel isolation from UI sounds. |
| AMP-002 | Keep controls usable during streaming and buffering. | Verify buttons, touch playback/EQ/volume and the bezel visualizer on the watch. |
| AMP-003 | Persist owner stations and playback settings. | Test USB and SoftAP setup, reboot persistence and a safe way to clear credentials. |
| AMP-004 | Preserve safe C152 display, USB and battery behavior. | Verify cold boot, display, USB telemetry, idle and battery wake. The watch must stay awake enough for active playback. |
| AMP-005 | Handle unavailable PSRAM audio storage safely. | The 24 KiB fallback uses its real capacity. If no buffer can be allocated, the radio reports a buffer error and remains stopped. |
| AMP-006 | Provide a printable guide and the owner setup hub. | The [HTML card](../quick-reference.html) works offline for instructions and matches the supported live transports. |

## VIS-001 · Identify the main display

The README and offline owner card must describe the same numbered features from one 468 × 468 capture.
The legend remains readable on a phone. The owner card prints on one page.
