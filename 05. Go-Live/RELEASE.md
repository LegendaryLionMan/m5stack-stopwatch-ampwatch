# AMP Watch release

The [changelog](../CHANGELOG.md) preserves the 1.0.0 baseline. The stream-allocation correction is scheduled for the next patch, 1.0.1. It remains under Unreleased until the hardware check passes.

- Run [host and ESP32 verification](../03.%20Testing/TESTING.md) on the candidate commit.
- Confirm the low-memory audio fallback and error behavior on a C152 before tagging.
- Review remaining priority [findings](../03.%20Testing/BUG_REPORT.md) and disclose known limitations.
- Package the [owner card](../quick-reference.html) and record source, build profile, firmware hash and device test evidence.
