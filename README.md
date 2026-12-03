# TamaPoke

[![Flash in browser](https://img.shields.io/badge/flash-in%20browser-FF6B00?logo=googlechrome&logoColor=white)](https://johanvanhelden.github.io/TamaPoke/)
[![MakerWorld](https://img.shields.io/badge/MakerWorld-3D%20case-00AE42?logo=bambulab&logoColor=white)](https://makerworld.com/es/models/2937822-tamapoke-a-pokemon-pokeball-tamagotchi)
![Board](https://img.shields.io/badge/board-ESP32--S3%20round%20AMOLED-E7352C?logo=espressif&logoColor=white)
![Firmware](https://img.shields.io/badge/firmware-v1.2.0-4F93C4)
![Pokédex](https://img.shields.io/badge/Pok%C3%A9mon-386-E8503A)
![Languages](https://img.shields.io/badge/languages-6-FFCB05)

TamaPoke is a Pokémon-inspired virtual pet for the
**Waveshare ESP32-S3-Touch-AMOLED-1.75**: raise a pet on a round AMOLED screen,
feed it, battle, catch, play minigames and send it on Adventures. All 386
Pokémon of Generations 1–3 are included, in six languages.

This project grew from [socquique/TamaPoke](https://github.com/socquique/TamaPoke)
and [ShadowEnemyx/TamaPoke](https://github.com/ShadowEnemyx/TamaPoke); this
repository is johanvanhelden's fork with its own firmware version (`1.2.0`, based
on upstream firmware `1.36.2`), installer and desktop emulator. See
[Credits and license](#credits-and-license).

**Contents:** [Install](#install-the-current-public-version) ·
[Gen 3 sprites](#gen-3) · [Screens](#screens) · [Highlights](#highlights) ·
[Controls](#basic-controls) · [Hardware](#hardware) · [Developer builds](#developer-builds) ·
[Tests](#tests) · [Credits](#credits-and-license)

## Install the current public version

### [Open the TamaPoke web installer](https://johanvanhelden.github.io/TamaPoke/)

GitHub Actions publishes the installer from every push to `johan` (native tests,
then the public Gen‑3 release build). It serves firmware `1.2.0` with all 386
Pokémon from Generations 1–3. Builds are tagged `<version>-johan-<shortsha>` and
the commit is shown on the page. Use desktop **Chrome or Edge**:

1. Connect the Waveshare board by USB and install the firmware.
2. Leave **Erase device unchecked**. Updates keep the save. Version `1.0.0` does not load older saves
   (from upstream firmware or fork `0.x`): the board notices that by itself and starts a fresh pet, so
   erasing is not needed there either. From `1.0.0` on, minor and patch updates keep the save; a save-breaking
   release needs a major version and the changelog says so under "Compatibility". Erasing only wipes the
   pet and settings on the board, not the sprites on the microSD.
3. Reconnect the board in step 2 and load the sprites onto the microSD.

No ZIP, Arduino project or manual `.bin` download is required.

## Gen 3

The hosted installer uses the tested, debug-free release build. The local
`dev.html` page remains available only for development and hardware diagnostics.

> [!WARNING]
> **A Gen‑3 installation always has two required steps.** Flashing firmware alone
> is incomplete. The sprite button must then copy both `sprites.pak` (#1–251)
> and `sprites-gen3-update.pak` (#252–386 plus the 386-entry thumbnail index) to
> the microSD. There is intentionally no single `sprites-gen3-full.pak` file.

## Screens

Every image below is a real frame of this firmware, captured headlessly from the
[desktop emulator](tools/emu/README.md) (a test build, so the About page shows a
`-local` version). A few were set up with the emulator's debug commands (time of
day, a few Pokédex entries) so the screens are not empty. These are emulator
captures, not photos of a board. Sprites are PMD SpriteCollab art (see credits).

### Starting out

| Region | Starter |
| :---: | :---: |
| <img src="docs/screens/region.png" width="240" alt="Choose your region"> | <img src="docs/screens/starter.png" width="240" alt="Choose your starter"> |

### Your pet

| Day | Night | Profile card |
| :---: | :---: | :---: |
| <img src="docs/screens/main-day.png" width="240" alt="Main screen by day"> | <img src="docs/screens/main-night.png" width="240" alt="Main screen by night"> | <img src="docs/screens/profile.png" width="240" alt="Profile card"> |

The scenery follows the real-time clock, with animated clouds, stars and per-biome motion.

### Adventure

| Hub | Trip | Away | Journal |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/adventure-hub.png" width="160" alt="Adventure hub"> | <img src="docs/screens/adventure-trip.png" width="160" alt="Trip page"> | <img src="docs/screens/adventure-away.png" width="160" alt="Pet away on an Adventure"> | <img src="docs/screens/adventure-journal.png" width="160" alt="Journal"> |

### Battles, Pokédex and minigames

| Wild battle | Pokédex | Minigame picker |
| :---: | :---: | :---: |
| <img src="docs/screens/battle.png" width="240" alt="Wild battle"> | <img src="docs/screens/pokedex.png" width="240" alt="Pokédex"> | <img src="docs/screens/minigame-picker.png" width="240" alt="Minigame picker"> |

| Lanes minigame |
| :---: |
| <img src="docs/screens/minigame-lanes.png" width="240" alt="Lanes minigame"> |

### Settings and guide

| Volume | Language | About | Guide |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/settings-volume.png" width="180" alt="Volume settings"> | <img src="docs/screens/settings-language.png" width="180" alt="Language settings"> | <img src="docs/screens/settings-about.png" width="180" alt="About page"> | <img src="docs/screens/guide-main.png" width="180" alt="In-game guide"> |

## Highlights

- 386 Pokémon from Kanto, Johto and Hoenn, including Shiny variants
- region and starter selection on a new Gen‑3 save
- six UI languages: English, German, Spanish, French, Italian and Portuguese
- evolution with branching, day/night, bond and stat conditions
- evolution care gate: strictly three of four needs above 40
- persistent Pokédex/Box with raised and caught markers, filters for region, raised, caught and Shiny
- wild battles, catching, training, nine minigames and daily goals
- profile, personality, medals, collector ranks and cosmetic frames
- RTC-based day/night and offline progression
- complete browser save backup/restore with an automatic safety backup

### Added in this fork

Details and compatibility notes per change are in [CHANGELOG.md](CHANGELOG.md).

- **Adventure (phase 1):** a badge at the top left opens a hub with three destinations
  (coast, volcano, forest) and trips of 15 / 30 / 60 minutes (the chosen duration has a bright outline and a check mark). The pet is visibly away
  (the destination's scenery, exploring, emotes), comes back with a chest, and the finds fill a
  small persistent item bag. Hoenn seals and optional walking goals (250 / 500 / 1,000 steps)
  earn one extra item. While the pet is away a short story unfolds (a postcard of the last lines on the
  TRIP page, the whole story when you claim, and small reactions on the main screen), and a lucky find
  can add one extra supply (the destination page shows its odds as stars). Further Adventure phases are
  only planned (see [ROADMAP.md](ROADMAP.md)).
- **Four new minigames:** Lanes, Fishing, Tilt balance and Rhythm tap, plus a paginated minigame picker.
- **In-game guide:** 19 short pages in all six languages (Settings > About > Help).
- **Livelier presentation:** synthetic species chirps shaped by type, body size and evolution stage,
  mood sounds, animated day/night scenery per biome (including a graveyard biome), background
  residents, and a pet that idles, hops and shows mood emotes.
- **Settings:** separate pages for time, volume (master plus per-sound-group sliders), brightness
  (with a power-save button), language and about.
- **Shared pager and navigation:** one previous / X / next pager with page dots on every paged
  screen, subtle swipe hints and closed navigation dead ends.
- **Save format version:** the save carries a format version (see the install steps above for what
  that means for the first `1.x` install).
- **Tooling:** the GitHub Pages installer above, a desktop SDL emulator (`make emu`, `make emu-fast`,
  see [tools/emu/README.md](tools/emu/README.md)), agent tooling and the docs
  ([CHANGELOG.md](CHANGELOG.md), [FORKS.md](FORKS.md), [AGENTS.md](AGENTS.md); `make help` lists targets).

All audio is synthetic: no game audio or ROM samples.

### Walking rewards

Walking counts with the display on or off and also while USB is connected once
the cadence filter confirms real rhythmic steps. Single bumps are rejected.

- Daily rewards: **500 / 2,000 / 5,000** steps
- Lifetime trail ranks: **10,000 / 50,000 / 100,000 / 250,000** steps
- Walking slowly raises JOY and BOND within daily/hourly caps
- Daily and lifetime steps improve wild Shiny odds and catching slightly

## Basic controls

- Tap the Pokémon: pet it and play its synthetic chirp.
- Swipe sideways: Pokédex/gallery. Every paged screen (Pokédex, cards, Adventure, settings, guide, minigames) has the same
  bottom row: previous, X (close) and next buttons with page dots; a button is hidden at the first or last page.
  Swiping sideways changes page too (a swipe right from the first Pokédex page still leaves), and a swipe up or down (or X) leaves.
- Swipe up: Profile, Personality, Daily, Box, Battle, Medals and Progress cards.
- Tap the GAMES tab (right edge): the minigame picker. A small orange dot shows while today's play-a-game goal is open.
- Tap the Pokeball button (second in the bottom row: food, Pokeball, bath, sleep): the Battle panel with WILD BATTLE and TRAIN STRENGTH. The Battle card (swipe up) keeps the stats and streaks.
- Tap the ADVENTURE badge (top left): the Adventure hub. Swipe sideways or use the arrows
  for the pages: one per destination (pick a trip length, then GO), TRIP (path, time left,
  walk bonus, the postcard of the story so far, CLAIM the chest), BAG (use the supplies) and JOURNAL (steps, daily step
  goals, trail rank, seals). The X button or a swipe up closes it.
- Swipe down: settings with a page each for time, volume (master slider plus a second page with sliders per sound group), brightness (including
  the PWR SAVE ON/OFF power saving button, explained on the page: longer battery with slower screen updates, not a brightness setting), language and about. Swipe sideways or use the
  arrows to change page. Like every pager the middle button is X and only closes; on the time page
  the separate green APPLY button sets the clock, while X or a swipe up closes without applying it.
- In-game guide: the Help button on the About settings page opens 19 short pages (main screen and
  gestures, pet, care, growth, wild battles, catching, Pokédex, daily goals, minigames, steps, supplies with icons, adventure,
  settings, buttons) in all six languages.
  The chevrons at the screen edges point toward the side where more pages are.
- Hold the Pokémon for three seconds: release dialog.
- Short PWR press: display on/off. Long PWR press: full power-off.

Four needs decay over time: **FOOD, JOY, ENE and HYG**. Evolution requires the
species' level and at least three of those four values strictly above 40.
Evolution, farewell, release and runaway are always shown as decisions and do
not complete unseen in the background.

## Hardware

- Waveshare ESP32-S3-Touch-AMOLED-1.75 Standard or `-G`
- round 466×466 CO5300 AMOLED and CST9217 touch
- 16 MB flash with OPI PSRAM
- microSD, PCF85063 RTC, AXP2101 power management
- QMI8658 IMU and ES8311 audio codec

The `-B` model's supplied protective case does not fit the linked Pokéball case;
the separate `1.75C` is a different board.

## Developer builds

The public release (firmware `1.2.0`, based on upstream `1.36.2`) includes the Hoenn expedition
sites and the optional 250/500/1,000-step tour goals. The local debug build is
`1.2.0-local`; see [local test notes](HOENN_WALK_LOCAL.md).

Board profile:

```bash
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"
```

Validated toolchain: ESP32 Arduino core `3.3.10`, GFX Library for Arduino
`1.6.7`, SensorLib `0.4.1` and XPowersLib `0.3.3`.

Build and validate without replacing installer artifacts:

```bash
bash tools/build_pages.sh --check       # GitHub Pages site of this fork (public release build)
bash tools/build_web_local.sh --check   # Gen 3 debug build for dev.html
bash tools/build_web_gen2_legacy.sh --check # pinned historical Gen 2 check
```

`tools/build_web.sh` and `tools/build_web_gen3.sh` are frozen: they describe the
tracked upstream `1.36.2` artifacts and refuse to run (see `web/README.md`).

Try the firmware on the desktop without flashing (SDL emulator, optional 60× time):

```bash
make emu
```

See [tools/emu/README.md](tools/emu/README.md).

Build the local artifacts, serve the folder and open the required page:

```bash
make build && make server   # build the GitHub Pages site into _site, then serve it on 127.0.0.1:8000 (PORT=)
```

### Flash the board locally (nothing is uploaded)

One-time setup (needs `arduino-cli`, installed from your package manager or the
[official instructions](https://arduino.github.io/arduino-cli/latest/installation/);
the ESP32 core is a download of several hundred MB). The pinned versions are in the `env:` block of
`.github/workflows/pages.yml`, the same ones CI uses:

```bash
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@<ESP32_CORE>
arduino-cli lib install "GFX Library for Arduino@<version>" "SensorLib@<version>" "XPowersLib@<version>"
```

Every time after that:

1. `make build && make server`: builds the same installer page and release firmware as GitHub Pages
   into `_site`, then serves it on `127.0.0.1` (`make server` alone is enough when the site is already
   built; it warns when the sources are newer). A build with uncommitted changes is tagged `-dirty`.
2. Open `http://127.0.0.1:8000/` in desktop **Chrome or Edge** with the board connected by USB.
3. Install the firmware with **Erase device off**, or the pet's save is lost (a save from before
   `1.0.0` is replaced by a fresh pet automatically). A first install also needs
   both sprite packs on the microSD (see Gen 3 above).

The sprite packs in `_site` are copied from `web/*.pak` and never repacked; the microSD keeps its
sprites across firmware flashes, so send the packs from the page only on a first install or when
they change.

The debug build (`TAMAPOKE_LOCAL_TEST`, `TESTMON` etc.) is separate: `make build-dev && make server-dev`
serves `web/` and you open `http://127.0.0.1:8000/dev.html`. `build-dev` skips sprite packing
unless `SPRITES=1` (first SD card or changed sprite data). More detail in
[.claude/skills/firmware-development/SKILL.md](.claude/skills/firmware-development/SKILL.md).

- `http://127.0.0.1:8000/` — current public Gen‑3 installer
- `http://127.0.0.1:8000/dev.html` — Gen‑3 hardware/debug installer
- `http://127.0.0.1:8000/release-gen3.html` — local release reference page

Never enable **Erase device** for an update whose save should be retained. A save-breaking major version
clears the old save by itself (the save format key `savever` no longer matches), so erasing is not needed.

### Sprite pipeline

Sprites come from
[PMD SpriteCollab](https://github.com/PMDCollab/SpriteCollab) and are generated
and transferred with the repository tools:

```bash
python3 tools/pack_pmd.py
python3 tools/make_thumbs.py
python3 tools/pack_bundle.py
python3 tools/pack_bundle.py --gen3
python3 tools/send_sd.py
```

The safe complete Gen‑3 web flow sends the two sub-100-MB bundles sequentially.
The smaller Gen‑3-only button remains available only on the debug page for a
known-complete Gen‑2 card.

## Tests

```bash
make test   # native logic tests and Web Serial tests (cd tests && make test)
make ai-docs-check
make web-check   # build_pages.sh --check + build_web_local.sh --check
bash tools/build_web_gen2_legacy.sh --check
git diff --check
```

Hardware remains the final authority for display clipping, touch edges, IMU,
speaker volume, microSD transfer and save retention. Core Gen‑3 flashing,
sprites and step counting have already passed the owner's hardware smoke test;
the extended release checklist is tracked in `AI_HANDOFF.md`.

## Credits and license

This is a personal, non-commercial fan project and is not affiliated with or
endorsed by Nintendo, Game Freak or The Pokémon Company.

- Original project: [socquique/TamaPoke](https://github.com/socquique/TamaPoke)
- Upstream (the expanded fork this repository is based on): [ShadowEnemyx/TamaPoke](https://github.com/ShadowEnemyx/TamaPoke)
- Animated pixel art: [PMD SpriteCollab](https://github.com/PMDCollab/SpriteCollab), CC BY-NC 4.0
- 3D Pokéball case/remix: [MakerWorld](https://makerworld.com/es/models/2937822-tamapoke-a-pokemon-pokeball-tamagotchi), CC BY-NC-SA
- Desktop emulator: derived from DylanPDao/TamaPoke's `tools/emu` (MIT)
- Screenshots in `docs/screens/`: frames of this firmware showing the PMD SpriteCollab art credited above
- Source code: [MIT](LICENSE)

See [CREDITS.md](CREDITS.md) for complete attribution.
