# Bug report

Use this file to resume a debug session, track defects, and keep the evidence behind a fix. Record release and acceptance checks in [Testing](TESTING.md) and link them from the finding when relevant.

## During a debug session

1. Read the active findings before testing. Update the matching case when a defect is already recorded. Assign the next unused `BUG-###` ID to a new finding and keep the ID if it is closed or reopened. Reread the index before saving if other sessions may be writing to it.
2. Record what you tested, what you saw, and how to repeat it. Distinguish source inspection, reported behavior, simulator or host tests, and physical device tests. Record the exact revision or working changes, build profile, and relevant setup with each result.
3. Update the case and active index together. Add a short session entry with the affected IDs, what changed, and the next useful check. A session can close with an open finding or an inconclusive result.
4. Close a defect as fixed after the relevant retest passes. Record the fix revision and the test outcome. If you cannot perform the retest, use **Fixed, retest pending**. If a defect is duplicated or ruled out, close it with the supporting evidence or link. Reopen the same ID if it returns.

**Status.** Open, Fixed, retest pending, Deferred, or Closed. Keep deferred cases in the active index with the condition that would bring them back.

**Severity.** Critical for severe data loss or an unusable device with no practical recovery. High for a blocked core workflow or major failure. Medium for an important problem with a workaround. Low for minor or cosmetic behavior. Choose the severity based on impact and record any uncertainty in the case.

Keep credentials and raw device dumps out of Git. Link to a redacted excerpt or give the location of an ignored local artifact when it helps someone repeat the check.

Keep project findings and sessions below the entry templates. New projects inherit these instructions and start with an empty log.

<details>
<summary>Copyable entries</summary>

**Active index row**

```markdown
| [BUG-001](#bug-001) | Short title | Severity | Status | Next action |
```

Replace the example with the case ID and use its lowercase form in the link.

**Finding**

```markdown
### BUG-###

**Title.** Short description of the symptom.
**Current state.** Severity, status, and latest verification date and revision.
**Impact.** Who or what is affected. Link a requirement if applicable.
**Setup.** Revision or working changes, profile, host or board, power and transport if relevant.
**Reproduction.** Steps or command, expected behavior, observed result, and frequency if known.
**Evidence.** Date, evidence type, and result. Link a file and line, test, or sanitized log.
**Diagnosis.** Suspected cause and what would confirm it. Record a confirmed cause when supported.
**Next action.** One concrete check or fix.
**Fix and retest.** Fix revision, retest setup and result, or what is still pending.
```

**Debug session**

```markdown
### YYYY-MM-DD · Short goal

- **Scope.** Profile, revision, and board or host tested.
- **Result.** Checks that ran, outcomes, and affected BUG IDs.
- **Handoff.** Next action or missing evidence.
```

</details>

<!-- project-bug-log -->

## Active findings

| ID | Title | Severity | Status | Next action |
| --- | --- | --- | --- | --- |
| [AMP-BUG-001](#amp-bug-001) | Fallback allocation size disagreed with the radio stream buffer | Critical | Fixed, retest pending | Force the 24 KiB and no-buffer paths on a C152. |
| [AMP-BUG-002](#amp-bug-002) | Provisioning and stream lifecycle findings in the earlier audit | High | Open | Reproduce the settings, starvation and cleanup findings individually. |
| [AMP-BUG-003](#amp-bug-003) | Setup JSON framing needs transport-specific verification | Medium | Open | Verify full-frame consumption for USB and SoftAP. |

## Finding details

### AMP-BUG-001

**Baseline.** In `a8a218d`, the engine allocated 24 KiB in the fallback branch and passed a 256 KiB capacity to the stream library. A startup target of 48 KiB also exceeded the fallback's capacity. This is finding 1 in the [original audit](../BUG_AUDIT.md).

**Fix.** The engine passes the actual capacity to the library and uses it for thresholds, telemetry and allocation diagnostics. Default thresholds are 48 and 12 KiB. Fallback thresholds are 18 and 6 KiB. A failed allocation reports a memory error and does not start the stream. Static assertions cover both buffer configurations and a live C152 retest remains pending.

### AMP-BUG-002

Findings 2 through 10 remain in the [original audit](../BUG_AUDIT.md) with source and reproduction detail. Several affect separate settings and audio state paths. Confirm or close each separately before using that area's behavior in the release notes.

### AMP-BUG-003

Review the parser in [device_portal.cpp](../src/hw/device_portal.cpp) with this firmware's serial commands and endpoint body format. Verify valid legacy settings and actions before hardening parser boundaries. The starter's protocol is different.

## Debug sessions

### 2026-12-04 · Lifecycle migration and audio capacity fix

Preserved the complete original audit and addressed its confirmed buffer-capacity finding. Performed compile and host verification separately from the pending C152 memory and streaming exercise.
