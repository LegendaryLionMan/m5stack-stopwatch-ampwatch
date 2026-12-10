# AMP Watch development

Read the C152 invariants in [AGENTS.md](../AGENTS.md). Follow the existing [developer setup](../README.md#quick-start-for-developers) for SDL2 and PlatformIO. Copy the example config for firmware when needed and keep the local copy outside Git.

M5IOE1 G4 resets touch, G5 resets the OLED and G8 controls OLED power. Keep the 468 × 468 panel and its PSRAM-backed drawing buffers. For telemetry and sleep, see the [ecosystem source map](M5STACK-ECOSYSTEM.md#5-where-our-power-telemetry-came-from).

Use the AMP-specific [C152 skills](SKILLS.md) before changing audio scheduling, setup, display, or low-power behavior.
