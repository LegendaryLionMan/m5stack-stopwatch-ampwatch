# AMP Watch plan

1. Keep the radio, power, and station setup paths in their existing locations. Use [modules](../02.%20Implementation/MODULES.md) to find the code.
2. Verify the 256 KiB audio path, the 24 KiB fallback and the no-buffer path. The original audit is linked from the [bug register](../03.%20Testing/BUG_REPORT.md). Keep other findings open until checked independently.
3. Treat real station playback, controlled reconnect and USB/SoftAP provisioning as separate acceptance checks.
4. Record the exact source and C152 evidence before publishing the [next version](../05.%20Go-Live/RELEASE.md).

## PUB-001 · One release at a time

Use explicit manual preparation to keep public submissions independent from routine releases.
Revisit persistent activation only if the owner requests it. Preserve the separate hardware and publication decisions.
