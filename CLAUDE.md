# TamaPoke

@AGENTS.md

Conventions per path live in `.claude/rules/` (loaded automatically for matching files), domain workflows in `.claude/skills/`.

## UI and UX workflow

The owner cares about UI and UX as much as about the logic; `.claude/rules/ui.md` is the checklist.

- When you brief a developer subagent on UI work, pass on every reference the owner gave (screenshots, "make it look like X") and point it to `.claude/rules/ui.md`.
- After any change to what is drawn or how the user navigates, run the `ux-reviewer` subagent (change review) before reporting done. Brief it with the changed screens and states, the worst case, the references, and how to reach them (taps, or serial commands to prepare a save). Keep it to the changed screens and their direct way in and out; no full navigation walk per change.
- Before a release (when the owner asks to prepare one), run the `ux-reviewer` once as a navigation audit over the whole app. Fix its findings (or have them fixed) and review again until it passes; tell the owner what it could not check.
- Look at the key screenshots yourself too before you show the owner the result.

## Language

Code, identifiers, comments, commit messages and docs are US English. Firmware UI strings are ASCII. `AI_HANDOFF.md` is the only German file.

## Coding standards

- Plain C++17 firmware in a few flat files; match the style of the file you edit.
- Comments only for non-obvious reasons (hardware quirks, timing, memory), never to restate code.
- Firmware must stay within the ESP32-S3 limits: PSRAM for big buffers, no blocking I/O in `loop()`, no heap churn in the render path.

## Review focus

CI (`.github/workflows/pages.yml`) only runs `make validate` and compiles the release firmware; it never runs the firmware. Review what no tool checks:

- **Save safety:** changes to `Pet` persistence or NVS keys must stay backward compatible within a major version (check version and size handling and `SAVE_FORMAT`). A break is only allowed with a MAJOR bump, announced under "Compatibility" in the changelog and in the README, with a `SAVE_FORMAT` bump so old saves are cleared without Erase device. Never break a save by accident.
- **Native tests:** logic changes in `pet.cpp`, `battle.cpp`, `dex.h` or `i18n.cpp` have a matching test in `tests/`.
- **Hardware assumptions:** timing, I2C use, memory and power changes that the emulator cannot show; call them out for a hardware check.
- **Installer consistency:** version strings, manifests and sprite-pack requirements agree (see `AGENTS.md`).
- **Public vs local build:** nothing from `TAMAPOKE_LOCAL_TEST` or `web/dev.html` leaks into the public installer.
- **ASCII UI text** and fonts: no accents in firmware strings.
- **In-game guide:** user-visible changes update the guide table (`help_guide.h`) and its six language strings.
- **Licensing:** third-party code or assets are credited in `CREDITS.md`; forks carry different licenses (see `FORKS.md`).
