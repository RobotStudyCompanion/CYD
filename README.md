# CYD — Robot Study Companion firmware

[![License: Apache 2.0](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
[![Latest tag](https://img.shields.io/github/v/tag/RobotStudyCompanion/CYD?sort=semver&label=version)](https://github.com/RobotStudyCompanion/CYD/tags)
[![Build](https://img.shields.io/github/actions/workflow/status/RobotStudyCompanion/CYD/build.yml?label=build)](https://github.com/RobotStudyCompanion/CYD/actions)
![Platform: ESP32](https://img.shields.io/badge/platform-ESP32-orange.svg)
![Framework: arduino-esp32](https://img.shields.io/badge/framework-arduino--esp32-blue.svg)

Animated robot face with on-screen touch menus for the [Cheap Yellow Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) (ESP32-2432S028R), part of the Robot Study Companion (RSC) project. Acts both as a standalone animated companion and as a serial-controlled control surface for a host device (volume / mute / power / reboot). Built on Grobot_Animations, TFT_eSPI, and GUIslice; configured at runtime over UART, persistent across reboots.

<p align="center">
  <img src=".github/assets/main_menu.png" width="320" alt="Main page — power, RSC logo, brightness + volume sliders with toggle icons, burger menu, back arrow">
</p>

---

## Features

- **Animated eyes** via [Grobot_Animations](https://github.com/tanmaywankar/Grobot_Animations) — spring physics, 10 preset moods, fine-tunable per-eye in real time
- **Two-mode UI** — FACE for the eye animation, MENU for on-screen controls; long-press toggles into menu
- **GUIslice touch UI** built with the GUIslice Builder — main page with sliders and toggle icons, burger menu popup, power popup with destructive-action confirm dialog
- **Host control surface** — volume / mute / mic / power / reboot dispatched to host service over UART as `host_*` messages
- **UART command surface** — ~30 commands, dispatch-table parser, auto-generated `help` and `status`
- **NVS persistence with write debounce** — settable values survive reboot; writes batched after 5 s of quiet to spare flash wear
- **LDR-driven auto-brightness** with continuous linear mapping and output-side smoothing
- **Theme command** — `theme:light` / `theme:dark` preset pairs for background and eye colour; arbitrary colours still settable via `bg_colour` / `eye_colour`
- **Idle timeout** — menu auto-returns to face after configurable inactivity; disabled while touch debug is on
- **Random idle animation** — periodic cycling between IDLE1/2/3 moods when enabled
- **Touch event primitives** — TAP / LONG_PRESS state machine with drag-cancel; debug logging on state transitions (low-spam)
- **Live stats overlay** in the burger menu — firmware version, uptime, free heap; refreshes at 1 Hz while open
- **HUD overlay** (Grobot FPS counter), pause/resume, manual blink, canvas look-at, asymmetric eyes
- **Compile-time debug gates** for touch and LDR diagnostics
- **Git-describe versioning** baked at build time

---

## Hardware

- **Board:** ESP32-2432S028R (CYD original variant)
- **MCU:** ESP32-WROOM, no PSRAM, ~302 KB heap free at boot
- **Display:** ILI9341, 320×240 landscape, SPI at 55 MHz, mounted at rotation 3 (180° flipped for the enclosure)
- **Touch:** XPT2046 resistive on its own bitbanged bus (avoids HSPI collision)
- **LDR:** GPIO 34 (after reflow on this variant — most CYDs ship without a working LDR)
- **RGB LED:** GPIO 4 (R), 16 (G), 17 (B) — active low

### Pin mapping

| Signal | GPIO | Notes |
|--------|------|-------|
| TFT DC | 2 | |
| TFT CS | 15 | |
| TFT SCK | 14 | |
| TFT MOSI | 13 | |
| TFT MISO | 12 | |
| TFT Backlight | 21 | LEDC PWM channel 0, 5 kHz, 8-bit |
| Touch CS | 33 | |
| Touch IRQ | 36 | |
| LDR | 34 | ADC1, after hardware reflow |
| LED R / G / B | 4 / 16 / 17 | Active low |

---

## Software stack

Every dependency is pinned in `platformio.ini`; a fresh clone builds the same thing. Keep this table and the pins in step.

| Component | Source | Pinned version |
|-----------|--------|----------------|
| PlatformIO platform | espressif32 | `espressif32@6.4.0` |
| Arduino core | arduino-esp32 | 2.0.11 (comes with the platform) |
| Display driver | [bodmer/TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | `2.5.43` |
| Eye animations | [tanmaywankar/Grobot_Animations](https://github.com/tanmaywankar/Grobot_Animations) | v0.1.3, copied into `lib/Grobot_Animations/` with one addition (`blinkNow()`); see its README. v0.1.4 removed the named moods this firmware uses |
| Touch driver | [hexeguitar/CYD28_Touchscreen](https://github.com/hexeguitar/CYD28_Touchscreen) | commit `80a2e6e0b6074f77933def3f6326b9ae7c4aa017` (no tags) |
| UI framework | [ImpulseAdventure/GUIslice](https://github.com/ImpulseAdventure/GUIslice) | commit `605db3cb26305aa12dce0af35716dc8589728a17` (`master`, 4 Dec 2025; reports as 0.17.2, newer than the `v0.17.2` tag) |
| UI layout | GUIslice Builder | 0.17.b41 |
| NVS | Built-in `Preferences` | — |

---

## Architecture

```
src/
  main.cpp           Pure orchestration — print*, init*, service*
  Config.cpp         Dispatch-table UART parser, NVS load/save with debounce
  FaceRenderer.cpp   Grobot wrapper, splash, mood/colour, pause/resume, idle cycling, show: and THINKING
  DisplayInit.cpp    TFT init, backlight PWM (LEDC channel 0), reattach helper
  UIManager.cpp      FACE/MENU modes, long-press transitions, idle timeout, stats tick
  MenuCallbacks.cpp  GUIslice Builder output — button/slider callbacks, icon swap, stats refresh
  TouchHandler.cpp   initTouch, raw + event-style polls (TAP / LONG_PRESS), state-transition debug logging
  DebugOverlay.cpp   Touch dots, edge detection, diag helpers
  LdrSensor.cpp      LDR sampling + continuous auto-brightness
  LED_Solution.cpp   RGB LED control

lib/
  Grobot_Animations/ Eye library v0.1.3, vendored (MIT) with blinkNow() added

include/
  test_GSLC.h        GUIslice Builder generated — element creation, page layout, image refs
  ... corresponding headers + version.h (auto-generated, gitignored)

scripts/
  version.py         git describe → include/version.h, pre-build hook
```

The `Config` struct is the single source of truth for stateful settings. UART setters and on-screen toggles both mark the config dirty; `serviceNvs()` flushes to NVS after a 5 s debounce window. `UIManager` owns mode and the menu lifecycle; `MenuCallbacks` (the GUIslice Builder output, hand-extended with state tracking and icon swap logic) handles all on-screen widget callbacks and routes through the same `findCommand()` dispatch table that handles typed serial input.

```mermaid
graph TB
    UART[USB UART]
    TS[Touchscreen]
    TFT[TFT display]
    LDR[LDR]
    NVS[(NVS)]
    HOST[Host service]

    UART <-->|commands| Config
    TS --> TouchHandler
    LDR --> LdrSensor
    Config <-->|persist| NVS

    Config[Config<br/>dispatch + NVS debounce]
    UIManager[UIManager<br/>modes / idle timeout / stats tick]
    MenuCallbacks[MenuCallbacks<br/>GUIslice widgets / icon swap]
    TouchHandler[TouchHandler<br/>TAP / LONG_PRESS]
    FaceRenderer[FaceRenderer<br/>Grobot + splash + idle]
    DisplayInit[DisplayInit<br/>TFT + backlight PWM]
    LdrSensor[LdrSensor<br/>auto-brightness]

    TouchHandler -->|events| UIManager
    UIManager -->|gslc_Update| MenuCallbacks
    MenuCallbacks -.findCommand.-> Config
    MenuCallbacks -->|host_*| HOST
    MenuCallbacks -->|setBacklight| DisplayInit
    Config -.dispatch.-> FaceRenderer
    Config -.dispatch.-> UIManager
    Config -.dispatch.-> DisplayInit

    MenuCallbacks -->|menu render| TFT
    FaceRenderer -->|eye animation| TFT
    DisplayInit -->|init / PWM| TFT
    LdrSensor -.brightness.-> DisplayInit
```

Adding a new UART command automatically makes it accessible from on-screen widgets, since menu callbacks invoke through the same dispatch table.

---

## On-screen UI

Three GUIslice pages plus a confirm popup, navigated entirely by touch.

<table align="center">
<tr>
<td align="center"><img src=".github/assets/burger_menu.png" width="240" alt="Burger menu — settings popup"></td>
<td align="center"><img src=".github/assets/pwr_menu.png" width="240" alt="Power popup — Pi and CYD actions"></td>
<td align="center"><img src=".github/assets/confirm_submenu.png" width="240" alt="Confirm popup for destructive actions"></td>
</tr>
<tr>
<td align="center"><sub>Burger menu</sub></td>
<td align="center"><sub>Power popup</sub></td>
<td align="center"><sub>Confirm popup</sub></td>
</tr>
</table>

### Main page (`E_PG_MAIN`)

Default screen after long-pressing into menu mode.

| Element | Position | Action |
|---|---|---|
| Power button | top-left | Opens power popup |
| Burger menu button | top-right | Opens burger menu popup |
| RSC logo | centre-left | Returns to FACE mode |
| Back arrow | right-middle | Returns to FACE mode |
| Volume slider | right column | Posts `host_vol:NN` to UART (throttled to ~10 Hz; the last value is always sent). The host moves it with `vol:NN` |
| Brightness slider | middle column | Sets local backlight via LEDC, turns `auto_bright` off; reports `host_bright:NN` (throttled, last value always sent) |
| Volume mute icon | below volume slider | Posts `host_mute`; icon swaps mute / low / loud. The host sets it with `mute:on\|off` |
| Mic icon | below volume mute | Posts `host_mic`; icon swaps active / muted. The host sets it with `mic_mute:on\|off` |
| Auto-brightness icon | below brightness slider | Toggles `auto_bright` (reports `host_auto_bright`); icon swaps manual / auto |

Sliders are inverted: top = max, bottom = min (matches the 180°-flipped enclosure mount). The brightness slider follows the saved `bright` (at boot and after `bright:`), and the volume slider follows the shown volume (50 until the host sends `vol:`).

### Burger menu (`E_PG_BURGER_MENU`)

Settings popup.

| Element | Action |
|---|---|
| Debug toggle | Flips `touch_debug` (also disables idle timeout while on) |
| Theme toggle | Flips `theme:light` / `theme:dark` |
| Stats text | Firmware version (tag + commits, `+` suffix if dirty), uptime, free heap — refreshes 1 Hz while open |
| Back arrow | Close popup |


### Power popup (`E_PG_PWR`)

2×2 grid for power actions, split by a horizontal line.

| Row | Left | Right |
|---|---|---|
| Raspberry Pi | Poweroff (destructive → confirm) | Reboot (recoverable) |
| Front panel (CYD) | Reset (destructive, wipes NVS → confirm) | Reboot (recoverable) |

Plus a back arrow to dismiss. Destructive actions route through a reusable confirm popup (`E_PG_POPUP_CONFIRM`) with Yes / Cancel; recoverable actions fire immediately.


### Mode transitions

| From | To | Trigger |
|---|---|---|
| FACE | MENU | Long-press (~1 s) anywhere |
| FACE | MENU | `mode:MENU` over serial |
| MENU | FACE | Tap RSC logo or back arrow on main page |
| MENU | FACE | Idle timeout (default 10 s, configurable via `menu_timeout`) |
| MENU | FACE | `mode:FACE` over serial |

Idle timeout is suspended while `touch_debug:on` — useful when debugging touch coordinates without the menu closing on you.

---

## UART commands

All commands travel over USB serial at **115200 baud**, newline-terminated.

- **Setter:** `key:value` — e.g. `mood:HAPPY`, `bright:50`, `eye_colour:00FF00`
- **Getter:** `key?` — e.g. `mood?`, `bright?`
- **Plain action:** `key` — e.g. `blink`, `clear`, `mem`

Type `help` for the full list. `status` prints all current settable values.

A partial line is dropped once the port has been idle for 200 ms, so a stray byte can't glue itself onto the next command.

Boolean values accept any of: `on`/`off`, `true`/`false`, `yes`/`no`, `1`/`0` (case-insensitive).

### Selected commands

| Command | Form | Example | Notes |
|---------|------|---------|-------|
| `mood` | setter+getter | `mood:HAPPY` | NEUTRAL, HAPPY, ANGRY, SAD, EXCITED, ANNOYED, QUESTIONING, IDLE1-3. Saved; `mood?` returns the saved mood, not what cycling, the idle animation or `show:` is showing. `THINKING` is refused: only `show:` knows it |
| `mood_cycle` | toggle | `mood_cycle:on` | Auto-cycle through moods every 5–8 s, in the order above |
| `idle_anim` | toggle | `idle_anim:on` | Random IDLE1/2/3 every 5–15 s when `mood_cycle` is off; doesn't change the saved mood |
| `theme` | setter+getter | `theme:dark` | `light` (white bg / black eyes) or `dark` (black bg / white eyes) |
| `face` | setter+getter | `face:0,50,0,30,45` | Symmetric custom mood: topH,botH,tilt,pR,r |
| `face_l` / `face_r` | setter+getter | `face_l:0,30,0,30,45` | Per-eye asymmetric override |
| `look` | setter+getter | `look:30,-20` | Canvas offset (eye gaze direction). Kept when the eyes are rebuilt (menu, colours). During `show:` it is stored and used after `show:off` |
| `show` | setter+getter | `show:THINKING` | Temporary face: any of the 10 moods, or `THINKING`. Not saved. Cycling and the idle animation wait. A second `show:` swaps the face. `mood`, `face`, `face_l` and `face_r` end it. `show?` gives the face or `off` |
| `show:off` | — | `show:off` | Back to the face and look direction from before. Cycling waits a fresh 5–8 s, the idle animation 5–15 s |
| `blink` | action | `blink` | Blink now |
| `hud` | toggle | `hud:on` | FPS overlay (Grobot built-in) |
| `eye_colour` / `bg_colour` | setters | `eye_colour:00FF00` | RGB565, 6 hex digits; aliases `eye_color` / `bg_color` |
| `bright` | setter+getter | `bright:50` | Manual backlight 1–100 %, saved. Turns `auto_bright` off |
| `auto_bright` | toggle | `auto_bright:on` | LDR-driven. Drives the backlight without changing `bright`; turning it off goes back to `bright` |
| `bright_light` / `bright_dark` | setters | `bright_dark:1` | Auto-brightness endpoints (1–100 %) |
| `menu_timeout` | setter+getter | `menu_timeout:30` | Idle timeout in seconds (0 = disabled) |
| `touch_debug` | toggle | `touch_debug:on` | State-transition debug logging on touch events |
| `touch_dots` | toggle | `touch_dots:on` | Visual touch dots on screen |
| `pause` / `resume` | actions | — | Freeze / unfreeze face renderer |
| `clear` | action | — | Wipe screen with background colour |
| `splash` | action | — | Re-show "RSC-CYD" splash |
| `tap` | action | `tap:160,120,1500` | Inject synthetic touch (debugging) |
| `led` | setter | `led:cyan` | RGB LED: off/on/red/green/blue/white/yellow/cyan/magenta or `r,g,b` |
| `mode` | setter+getter | `mode:MENU` | FACE / MENU; long-press is the touch-side equivalent. `mode:MENU` answers `ERR: screen is off` while `screen:off` |
| `vol` | setter+getter | `vol:40` | 0–100, host volume shown on the slider. Display only, not saved |
| `mute` / `mic_mute` | setter+getter | `mic_mute:on` | Host speaker / mic mute shown on the icons (`on` = muted). Display only, not saved |
| `screen` | setter+getter | `screen:off` | Backlight off, face paused, touch ignored, menu closed, auto-brightness held. Not saved; boots on. A long press while dark turns it back on (without opening the menu), so the panel isn't dead if the host never sends `screen:on` |
| `report` | action | `report` | Sends the four report lines (see below), then `OK` |
| `menu` | action | `menu` | Print current menu state |
| `menu_back` | action | — | Exit menu (returns to FACE) |
| `mem` / `uptime` / `version` | actions | — | Diagnostics |
| `ldr` / `light` / `lux` | actions | — | Light sensor readouts |
| `reboot` / `reset` | actions | — | Soft reboot / NVS wipe + reboot |

### The THINKING face

The normal eyes jump between four corners, clockwise from top left, 1.2 s each. It is timed by the clock, not by frames, and stops while the face is paused (`pause`, the menu, `screen:off`). The numbers are the `THINKING_…` constants near the top of `src/FaceRenderer.cpp`; changing them needs a reflash.

### Examples

```bash
# From a host machine over USB serial:
echo "mood:HAPPY" > /dev/ttyUSB0
echo "theme:dark" > /dev/ttyUSB0
echo "auto_bright:on" > /dev/ttyUSB0
echo "status" > /dev/ttyUSB0
```

---

## Host serial contract

The host daemon (rsc-host) reads every line starting with `host_` and ignores the rest, apart from the reply to its `vol?` probe. The host owns volume, mute and mic mute (the mixer is on the Pi); the screen owns the face, cycling and brightness and reports them.

**Requests, screen → host.** The host acts on these.

| Message | Trigger | Notes |
|---|---|---|
| `host_vol:NN` | Volume slider drag | NN in 0–100; throttled to ~10 Hz, and the last value is always sent |
| `host_mute` | Volume mute icon tap | Toggle request. The screen flips its icon at once; the host's `mute:` push corrects it |
| `host_mic` | Mic icon tap | Toggle request. Same as `host_mute`, corrected by `mic_mute:` |
| `host_reboot` | Pi Reboot menu button | Recoverable; no confirmation needed |
| `host_poweroff` | Pi Poweroff menu button | Confirmed through the Yes/Cancel popup before emission |

**Reports, screen → host.** The host only records these and never answers them.

| Message | Sent when |
|---|---|
| `host_ready` | At the end of start-up, followed by a full report |
| `host_face:MOOD` | The face shown changes: `mood:`, `show:`, `show:off`, cycling, the idle animation, and in every report. One of the 10 mood names, `CUSTOM` after `face` / `face_l` / `face_r`, or `THINKING` during `show:THINKING` |
| `host_cycle:on\|off` | `mood_cycle:` is set, and in every report |
| `host_bright:NN` | The brightness setting changes (`bright:` or the slider), and in every report. Not for auto-brightness's continuous changes |
| `host_auto_bright:on\|off` | It changes (`auto_bright:`, the menu icon, or `bright:` / the slider turning it off), and in every report |

**Host → screen.** `vol:NN` / `vol?`, `mute:on|off` / `mute?`, `mic_mute:on|off` / `mic_mute?`, `screen:on|off` / `screen?`, `show:FACE` / `show:off` / `show?` and `report`, as in the command table. The screen tracks volume, mute and mic mute only to draw them; it never saves them.

**No loops.** The screen never sends a `host_*` line in reply to `vol:`, `mute:` or `mic_mute:` (setting the slider from `vol:` is guarded, because GUIslice calls the slider callback on a programmatic move). The host never sends a command in reply to a report line.

**Host start-up.** `vol?`; if the answer starts with `vol:`, then `vol:NN`, `mute:…`, `mic_mute:…`, `screen:on`; then `report`. Firmware without these commands answers `ERR`, which the host ignores.

---

## Building & flashing

```bash
git clone https://github.com/RobotStudyCompanion/CYD.git
cd CYD
pio run -t upload
pio device monitor
```

`pio device monitor` opens a serial console at the right baud. Type `help` once it boots.

### CI build status (optional)

The build shield in the header references a GitHub Actions workflow. A minimal workflow that runs `pio run` on push:

```yaml
# .github/workflows/build.yml
name: build
on: [push, pull_request]
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-python@v5
        with: { python-version: '3.x' }
      - run: pip install platformio
      - run: pio run
```

Once committed under `.github/workflows/build.yml`, the shield will reflect the latest run.

---

## Desk test

`desk_test/run.sh` builds the firmware's own source with plain `g++` against small stand-ins for the hardware and libraries, then checks its serial behaviour scenario by scenario: the boot report, `vol`/`mute`/`mic_mute` never echoing, the slider throttle, moods and cycling, brightness and auto-brightness, `screen:off`/`on`, the line buffer, `report`, and `show:` with the THINKING face. It needs only `g++` and doesn't touch the hardware. See [desk_test/README.md](desk_test/README.md). Drawing, touch and real UART timing still need the real screen.

---

## Debug builds

`platformio.ini` carries commented build flags for diagnostic features:

```ini
build_flags =
    ; -DTOUCH_DEBUG
    ; -DLDR_DEBUG
```

Uncomment to enable per-module Serial output. Defaults to silent for production builds.

Runtime debug is also available without rebuilding:

```bash
echo "touch_debug:on" > /dev/ttyUSB0    # state-transition logging on touch
echo "touch_dots:on"  > /dev/ttyUSB0    # visual touch dots on screen
```

Symbolised crash backtraces (instead of bare hex addresses) are enabled by default via `monitor_filters = esp32_exception_decoder` in `platformio.ini`. Comment it out if you want raw addresses.

---

## Versioning

Tags follow [SemVer](https://semver.org). The pre-build script `scripts/version.py` runs `git describe` and writes the result to `include/version.h`, so every binary reports its provenance over the `version` UART command and on the in-menu stats overlay:

- Tagged commit: `Firmware: v0.3.0`
- Untagged commit: `Firmware: v0.3.0-3-gabc123`
- Uncommitted changes: `Firmware: v0.3.0-3-gabc123-dirty`

The on-screen stats overlay shortens the version to the tag + commits-since portion and appends a `+` if the working tree was dirty at build.

---

## License

Apache 2.0 — see [LICENSE](LICENSE).

---

## Credits

- **Cheap Yellow Display** community, especially [witnessmenow](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) for the platform reference
- **[Tanmay Wankar](https://github.com/tanmaywankar)** for Grobot_Animations
- **[Bodmer](https://github.com/Bodmer)** for TFT_eSPI
- **[hexeguitar](https://github.com/hexeguitar)** for the CYD touchscreen fork and the [LDR hardware mod reference](https://github.com/hexeguitar/ESP32_TFT_PIO#ldr)
- **[ImpulseAdventure](https://github.com/ImpulseAdventure)** for GUIslice and the GUIslice Builder layout tool