# Architecture

The host layer and the console implementation are deliberately separate:

```text
qnemu/
├── main.cpp            QGuiApplication + QML engine setup
├── core/               console-neutral contracts: EmulationCore/EmulationLoop,
│                       EmulatorSession/SessionHost, PlatformId,
│                       RomMetadata/RomInspector
├── ui/                 Qt/QML host layer
│   ├── *.qml           library, game window, settings and shared components
│   ├── AppController.* QML-facing C++ controller (sessions, link play, input)
│   ├── AppSettings.*   persistent global/platform settings
│   ├── GameLibrary.*   ROM scan, metadata and library models
│   ├── RomDatabase.*   built-in No-Intro metadata index
│   ├── RomArchive.*    libarchive-backed zip/7z/rar reader
│   ├── SaveSlotService.* save-slot paths, validation, backups and import/export
│   └── EmulatorItem.*  QQuickPaintedItem frame view and key mapping
├── display/            DisplayInterface, FrameView and FrameBuffer headers
├── input/              InputInterface and platform-neutral InputButton
├── sound/              Qt Multimedia audio output (shared host service)
├── save/               battery-save and RTC persistence (shared service)
└── gb/                 Game Boy implementation
    ├── cpu/            SM83 core
    ├── interrupt/      IF/IE and interrupt priority
    ├── gpu/            PPU timing core, DMG/CGB video paths, FIFO, renderer
    ├── apu/            APU and four channels
    ├── timer/          DIV/TIMA timer
    ├── cartridge/      cartridge header, MBCs
    ├── memory/         DMG/CGB work RAM and high RAM
    ├── joypad/         FF00 joypad matrix
    ├── mmu/            DMG/CGB address decoding and CPU bus adapters
    ├── platform/       DMG/SGB/CGB platform assemblies
    ├── sgb/            SGB command receiver, colorizer and frame sink
    ├── GbSessionHost.* GB SessionHost implementation (load/link/launch policy)
    ├── LaunchPolicy.*  GB hardware model selection policy
    └── Gb.cpp          Game Boy system facade
```

Each hardware block is a separate Qt-free static library:

- `qnemu_core` (shared host contracts, `EmulationCore`, `EmulationLoop`)
- `gb_cpu`
- `gb_interrupt`
- `gb_ppu`
- `gb_sgb`
- `gb_apu`
- `gb_timer`
- `gb_cartridge`
- `gb_memory`
- `gb_joypad`
- `gb_mmu`

`gb` is the complete GB system library. It links the device libraries and
`qnemu_core` publicly and only the save service privately. The host display,
audio sink and optional input backend are injected by the executable, so `gb`
itself does not depend on Qt Quick, Qt Widgets or Multimedia. The QML host
code is built as the static library `qnemu_ui`, shared by the `qnemu`
executable and the UI test binary, so both use the same compiled UI sources.
The headless ROM runner links the device libraries it needs without pulling in
Qt Multimedia or the GUI.

Platform selection is separate from cartridge capability. `Gb` owns the
platform and save service and wires the host interfaces, while
`GameBoyPlatform` owns an assembled device graph. Every console core
implements the small `EmulationCore` contract (`step`, `isCpuStopped`,
`frameCount`, `frameRate`); the shared `EmulationLoop` owns the emulation
thread, pause/resume and frame pacing, and blanks the display while the CPU is
stopped. Future consoles can reuse the loop and host contracts without copying
threading or pacing code.

`Gb` uses an `EmulationLoop` instead of owning a thread directly. The DMG/SGB/
CGB platforms provide the device graph:

- `DmgPlatform` builds `DmgMmu`/`DmgCpuBus`/`DmgWorkRam` and the `DmgPpu`
  timing/video path.
- `SgbPlatform` extends `DmgPlatform` with `GbSgb` and installs
  `SgbColorizer`/`SgbFrameSink`. The PPU itself only knows `PpuColorizer` and
  `PpuFrameSink`, so `gb_ppu` no longer depends on `gb_sgb`.
- `CgbPlatform` builds `CgbMmu`/`CgbCpuBus`/`CgbWorkRam` and `CgbPpu`, keeping
  the CGB boot ROM's DMG compatibility path for grey cartridges.

The PPU is split into a shared timing core (`GbPpu`) and a `PpuVideo`
implementation: `DmgPpuVideo` owns the monochrome path, while `CgbPpuVideo`
owns VRAM banking, palette RAM, HDMA and DMG-compatibility rendering. The dot
clock, mode transitions, OAM DMA and interrupts remain shared, so the
timing-sensitive code is not duplicated.

## User interface

The application shell is QML and uses two top-level windows. `Main.qml` is the
library/home window; `GameWindow.qml` hosts the `EmulatorItem` and opens only
when a ROM is running. `AppController` owns the active `EmulatorSession` and
exposes only a small property/action surface, while `EmulatorItem` implements
`DisplayInterface` and `InputInterface` and paints the frame (160×144, or
256×224 with an SGB border) through a `QQuickPaintedItem`. The Quick Controls
style is platform-selected: `macOS` on macOS, `FluentWinUI3` on Windows, `iOS`
on iOS, and `Fusion` as the portable fallback. Native Quick Controls styles
require a recent Qt (`macOS` in 6.7+, `FluentWinUI3` in 6.8+); older Qt
versions use Fusion. ROM selection uses the native `FileDialog`; the File/View
menus live in the `ApplicationWindow` menu bar, which maps to the system menu
bar on macOS and appears in-window on other platforms.

The library window has a fixed comfortable size and is not affected by the
game scale. The game window is resized to the 100/150/200% preset. Closing the
game window or returning to the library pauses the emulator; the paused frame
stays visible behind a **Paused** overlay. The settings window is positioned
once when it opens and stays put when the game window is resized.

`GameLibrary` scans the configured platform folders and reads cartridge
headers for title, publisher, region and platform. Metadata parsing is behind
the platform-neutral `RomInspector` interface (`RomMetadata`/`PlatformId` in
`qnemu/core/`); the default `GbRomInspector` maps CGB-only cartridges (`0xC0`)
to the GBC library, while DMG and dual-mode (`0x80`) cartridges stay in the GB
library so they can be launched as DMG, SGB or CGB. Archives are filtered with
the inspector's extension list, and tests can inject a custom inspector to
prove the library models and scanner are not tied to GB headers. ROMs opened
from other folders are stored as references, so the original collection is
never copied or reorganized.

Platform collections are dynamic: `GameLibrary` builds one model/proxy pair per
`PlatformId` and exposes them through the `platforms` list model (roles
`platformId`, `name`, `displayName`, `games`, `count`, `libraryPath`). The
library segmented tabs, the list stacks and the Settings platform pages are
generated from that model, and `AppSettings::libraryPath(id)` /
`setLibraryPath(id, path)` provide the generic per-platform folder storage
(migrating the historical `paths/gbLibrary` and `paths/gbcLibrary` keys). The
`gbGames`/`gbcGames`/`gbCount`/`gbcCount` properties remain as compatibility
accessors. Adding a platform descriptor/collection extends the tabs, settings
pages and storage without editing the existing page layout.

`AppController` keeps QML compatibility while `SaveSlotService` owns the save
slot paths, validation, slot names, backups, restore, import/export and
"game/link is running" edit blockers. The controller supplies the running
session state through a callback and only forwards QML calls plus status text.

### Session loading boundary

`AppController` talks to an abstract `SessionHost` (`qnemu/core/SessionHost.h`)
and an `EmulatorSession` handle (`qnemu/core/EmulatorSession.h`), not to `Gb`
or GB cartridge headers. A `SessionLoadRequest` carries the ROM path or
archive bytes, save identity/directory, display/input/sound backends and a
host-provided display name; `SessionLoadContext` carries the normalized launch
override and host-defined preference keys. `LoadedSession` returns the session
plus host-facing capability flags (fixed launch platform, camera active,
infrared capable).

The GB implementation is `GbSessionHost` (in `qnemu/gb/`): it parses GB
headers, applies `LaunchPolicy` with the `dmgOnly`/`dualMode` preferences,
builds local serial or infrared link endpoints, wires HuC1/HuC3 cartridge IR
and reports Game Boy Camera activation. `main.cpp` is the composition root
that creates `GbSessionHost` and passes a normalized CLI launch override;
`AppController` only stores the opaque override string and asks the host for
its preference keys, so another console can plug in a different `SessionHost`
without changing the controller. `LaunchPolicy.*` now lives under `qnemu/gb/`
with the rest of the GB launch policy.

When a DMG-only cartridge is launched on the GBC platform, the PPU keeps the
DMG tile/attribute path but maps the four shades through the CGB compatibility
palettes. A dual-mode cartridge launched on the GBC platform uses the native CGB
PPU path instead. The CGB boot ROM performs the per-game selection: Nintendo
license check, title checksum, duplicate checksums disambiguated by the fourth
title character, and the palette combination table. Holding a direction,
optionally with A/B, during the logo overrides it with one of the 16 manual
combinations.

Window backgrounds, controls and text follow the platform palette, so the UI
adapts to light and dark appearance automatically. The game viewport keeps a
black background so the 160×144 frame is not tinted by the theme.

## CPU

The SM83 core lives in `qnemu/gb/cpu` and is independent of Qt, the MMU and the
GUI thread:

- `GbCpu` executes one instruction per `step()` and talks to the rest of the
  machine through `CpuBus` (`read` / `write` / `tick`).
- Every memory access is one machine cycle, so instruction timing is expressed
  directly in the instruction implementation instead of a separate table.
- `Registers` is a portable plain struct; flags use the usual `Z N H C` byte,
  with no anonymous unions or endianness assumptions.
- Interrupts are handled at instruction boundaries: IME, the EI
  one-instruction delay, IF/IE priority, HALT, the HALT bug and STOP. When an
  interrupt dispatch takes over the next fetch, any armed HALT bug is cleared
  so it cannot corrupt the first instruction of the handler. The interrupt
  vector is sampled again after the PC pushes, so a source asserted during
  dispatch can take over and an empty IF & IE jumps to address 0.
- `GbCpuBus` adapts the MMU's 1 T-cycle `step()` to the CPU's 4 T-cycle bus
  accesses. The emulation thread lives in `Gb`, not in the CPU.

Unit tests are in `tests/gb/cpu/GbCpuTest.cpp` and use a flat `TestBus`.

## PPU

The PPU is split into four Qt-free pieces under `qnemu/gb/gpu`:

- `GbPpu` owns the dot/line clock, LCDC/STAT/LY/LYC state, OAM DMA, HDMA,
  palette RAM and the frame boundary. Mode 3 is driven dot by dot by
  `PpuFifo`; fine-scroll startup, window activation and object fetch penalties
  extend the line as they occur.
- `PpuFifo` is a background/window pixel FIFO. It fetches eight-pixel rows,
  emits one pixel per dot, handles SCX discard and window restarts, and keeps
  the per-pixel background colour/priority data used for object compositing.
  Moving the LCD from off to on restarts line 0 in mode 0 and shortens that
  first line, matching the DMG `lcdon` timing tests.
- `PpuMemory` owns both VRAM banks, OAM and the CGB palette RAM.
- `PpuRenderer` is a stateless pixel/scanline renderer. It is the reference
  implementation used by unit tests and by `PpuFifo` for per-pixel background
  fetches and the final object-compositing pass.

STAT interrupts use an edge/blocking line rather than firing on every mode
change. An LYC match keeps the line asserted through the next line's mode 2
entry so the handoff does not create a fresh edge. On CGB, the mode-2 STAT
source is pulsed on the final dot of line 143, one dot before VBlank;
DMG/SGB pulse it at the VBlank boundary instead.
Writing STAT on DMG/SGB briefly acts as if `$FF` were written (all STAT
interrupt enables set) for one M-cycle before the actual value lands, even
when the written enable bits are unchanged, reproducing the spurious STAT
interrupt relied on by Xerd no Densetsu and Road Rash; CGB hardware
(including its DMG compatibility mode) does not have this quirk. The LY=LYC
comparator latches line 144 together with the VBlank transition, so a LYC=144 STAT request cannot outrun the VBlank
interrupt (Final Fantasy Legend II relies on the VBlank handler running
first).
`GbCpuBus` also implements CGB `KEY0`/`KEY1` and double-speed switching,
including halving the number of peripheral dots per CPU T-cycle. Object fetch
penalties follow the tile-wait rule from Pan Docs; sprites at the left edge
share one alignment cost derived from `OAM X & 7`.

The PPU never touches Qt or `GbCartridgeInterface`. External memory needed by
OAM DMA/HDMA is supplied through a callback, and finished frames are pushed to
`DisplayInterface` as a non-owning `FrameView` (160×144 for DMG/CGB, 256×224
when the SGB border is active; the SGB `SgbFrameBuffer` remains a Game Boy
implementation detail). The QML `EmulatorItem` paints that buffer into the
scene without blocking the emulation thread and accepts any frame resolution.

PPU tests live in `tests/gb/gpu/` and cover background/window addressing,
signed tile indexes, DMG/CGB palettes, sprite priority, OAM DMA/HDMA, mode
transitions, STAT/LYC behaviour, the pixel FIFO, LCD enable/disable timing and
full-frame acid2 comparison.

## APU

The APU implements all four hardware channels:

- **CH1**: pulse wave with duty, envelope, length timer and frequency sweep.
- **CH2**: pulse wave with duty, envelope and length timer.
- **CH3**: 32-sample 4-bit wave-table channel with 100/50/25% output levels.
- **CH4**: LFSR noise with 15-bit/7-bit modes, envelope and length timer.

A 512 Hz frame sequencer clocks the length timers at 256 Hz, the CH1 sweep at
128 Hz and the volume envelopes at 64 Hz. It is driven by the DIV-APU falling
edge, so writing DIV synchronises the APU exactly like the hardware (including
the power-on DIV glitch).

The mixer applies NR51 panning and NR50 master volume, models the DACs'
negative slope, high-pass filters the DC offset like the hardware's output
capacitor, and downsamples to 44100 Hz stereo signed 16-bit samples. A 20 ms
fade-in on DAC enable suppresses the power-on click, and a gentle second-order
10 kHz Butterworth low-pass softens the raw square waves. Qt Multimedia plays
the samples through a small ring buffer; when the buffer is full the emulation
thread blocks, which also acts as the speed limiter. Loading a ROM flushes the
audio buffer so the previous game cannot leak into the next one.

Unit tests are in `tests/gb/apu/`. The headless runner can attach the APU with
`--apu`; curated `dmg_sound` / `cgb_sound` tests run with
`ctest --preset debug -L sound`.

The emulation thread is paced to the Game Boy's ~59.7 fps frame rate. The audio
ring drops new samples if the sink stalls instead of blocking the emulator, so
a slow or missing audio device cannot freeze the game.

## Memory and MMU

`GbWorkRam` models the CGB's 8 × 4 KiB work RAM banks:

- Bank 0 is fixed at `C000-CFFF`.
- `SVBK` (`FF70`) selects bank 1–7 at `D000-DFFF`; writing 0 selects bank 1.
- `SVBK` reads back as `0xF8 | bank` and resets to `0xF8`.
- Echo RAM mirrors the selected banks at `E000-FDFF`.
- In DMG compatibility mode `FF70` reads `FF`, writes are ignored, and
  `D000-DFFF` is the fixed upper 4 KiB.

`GbHighRam` owns `FF80-FFFE`. `GbMmu` decodes the full address space and routes
requests to the cartridge, PPU, APU, timer, joypad, RAM and interrupt
controller. `GbCpuBus` adds the CGB `KEY0`/`KEY1` registers and speed switching.

The MMU and memory blocks have their own tests in `tests/gb/mmu/` and
`tests/gb/memory/`.

## Cartridges

| Mapper | Status | Notes |
| ------ | ------ | ----- |
| No MBC | ✅ | ROM only |
| MBC1   | ✅ | unit + Mooneye MBC tests |
| MBC1M  | ✅ | detected from the extra header in bank `$10` |
| MBC2   | ✅ | built-in 512×4 RAM |
| MBC3   | ✅ | RTC register/latch, 1 Hz tick |
| MBC30  | ✅ | MBC3 with 64 KiB SRAM / 4 MiB ROM |
| MBC5   | ✅ | 9-bit ROM bank, 16 RAM banks, rumble bit |
| MBC6   | ✅ | Net de Get; dual ROM/flash windows, RAM banking, persisted flash contents |
| MBC7   | ✅ | Kirby Tilt 'n' Tumble; 256-byte EEPROM + latched accelerometer |
| HuC1   | ✅ | ROM/RAM/battery; cartridge IR link (GB KISS game-to-game) |
| MMM01  | ✅ | menu header in the last 32 KiB; game-select masks; multiplex mode |
| M161   | ✅ | Mani 4 in 1; one-shot 32 KiB bankswitch across 0000-7FFF |
| HuC3   | ✅ | ROM/RAM banking, RTC mailbox/register file, event time, on-cartridge speaker tones, cartridge IR link |
| TAMA5  | ✅ | Bandai custom mapper; 16 KiB ROM banking, 32-byte RAM, TAMA6 commands, TC8521AM-compatible RTC |
| Camera | ✅ | Game Boy Camera (Pocket Camera); 6-bit ROM banking, 16 RAM banks, M64282FP registers/capture timing and image pipeline |

MBC3's RTC protocol and persistence via a timestamped `.rtc` file are
implemented. MBC30 is selected for MBC3 headers with 64 KiB SRAM (or a 4 MiB
ROM). In IR mode HuC1 exposes its IR register at `$A000-$BFFF` when
`$0000-$1FFF` is written with `$0E`: bit 0 drives the LED, and reads return
`$C1` when the link peer's LED is lit or `$C0` otherwise. HuC3 implements the
MBC5-style 7-bit ROM and RAM banking, the
A000-BFFF mode window (RAM read-only/RW, RTC command/response/semaphore and
IR), the 256-nybble RTC register file with its 7-bit mailbox command protocol,
minute/day counters, atomic time copy/set with event-time adjustment and the
two-step `$6E` tone trigger. Its RAM is persisted in `.sav` and the RTC
register file and sub-minute seconds in a variable-length `.rtc` blob. The
four built-in tones play through `GbHuc3Speaker`, a shared per-T-cycle
`SoundSourceInterface` mixed by `GbApu` (even while the APU is powered off);
the RTC semaphore reports busy while a tone is playing. The exact MCU tone ROM
is undocumented, so the built-in tone waveforms are approximated. HuC3 mode
`$E` exposes the same IR register at `$A000-$BFFF` as HuC1. Both HuC1 and HuC3
receive a shared `GbInfraredLink` endpoint through `GbMbcFactory`, so cartridge
IR works on DMG, SGB and CGB platforms and pairs with CGB `FF56` infrared
sessions. External IR devices (GB KISS LINK, TV remotes) are still not
emulated.

MBC6 models the MX29F008 flash command set (ID, status,
128-byte page program, sector/chip erase, sector 0 protection and the hidden
256-byte map) in memory; Net de Get boots to its title screen, and the SRAM
plus 1 MiB main flash are persisted in the standard mGBA-compatible `.sav`
layout. The hidden service region and sector-0 protection bit are not part of
that save layout. The Mobile Adapter download path is not emulated.

MBC7 models the two-stage register enable, 7-bit ROM banking, the ADXL202E
latch sequence and the 93LC56 serial EEPROM command set. Its 256-byte EEPROM is
battery-backed. The host updates a thread-safe normalized accelerometer state;
`GbMbc7` samples it only after the `$55` erase / `$AA` latch sequence and maps
the axes around `$81D0` with roughly `$70` per g.

MMM01 cartridges store their boot menu and cartridge header in the last 32 KiB
of the ROM. `GbCartridge` reads the header from that menu bank when the usual
start-of-ROM header belongs to the first contained game. Later Mani 4 in 1
carts (Taito/Tomy/irem/Hudson collections) also use MMM01 but their footer
header still claims MBC3 (`$11`); those menus are recognized by their known
title/checksum signatures and normalized to MMM01. `GbMmm01` boots in
unmapped mode with the last two 16 KiB banks visible, implements the maskable
ROM/RAM bank registers, the MBC1 mode-write lock, multiplex mode and the
game-bank-0 to bank-1 remapping, then behaves like an MBC1 once Mapping Enable
is set. Battery-backed (`$0D`) RAM uses the standard `.sav` layout.

M161 has no cartridge type code of its own: the only known cartridge (Mani's
4 in 1) declares type `$10` and the title `TETRIS SET`. `GbMbcFactory` detects
that signature, and generic 2-8 bank images with a valid plain-ROM header in
the second 32 KiB bank, as `GbM161`. The first write to `$0000-$7FFF` latches
the low three data bits into the 74HC161A and maps the selected 32 KiB bank
over the whole ROM window; the latch then stays locked until reset. There is
no SRAM or battery.

TAMA5 is Bandai's custom hardware used only by Game de Hakken!! Tamagotchi -
Osutchi to Mesutchi. `GbTama5` implements the `$A000`/`$A001` nibble register
interface: registers 0/1 select the 16 KiB ROM bank mapped at `$4000-$7FFF`,
registers 4-7 issue 32-byte RAM transfers, TAMA6 commands (timer enable/disable,
minute/hour set/get, alarm enable/disable) and transparent RTC register
transfers. The TC8521AM-compatible RTC models the timer, alarm and two free
pages, 12/24-hour clock, weekday, month lengths and leap-year nibble, ticking
at 1 Hz while its timer-enable bit is set. The 32-byte RAM is persisted in
`.sav` and the four 13-nibble pages plus the shared PAGE register in a
variable-length `.rtc` blob. TAMA6 commands seen only during start-up/clock
initialization (`$02`, `$03`, `$12`) are accepted without additional state.

The Game Boy Camera (POCKET CAMERA, type `$FC`) uses an MBC3-like mapper with
6-bit ROM banking (bank 0 is selectable, initial bank 1) and 16 banks of
battery-backed 8 KiB SRAM. Bit 4 of the `$4000` bank register selects the
camera register window in `$A000-$BFFF`; registers mirror every `$80` bytes.
`GbCamera` implements the `$A000` trigger/status register, sensor registers
`$A001-$A005`, the 4×4×3 comparator/dither matrix at `$A006-$A035`, the capture
busy timing (`4 × (32446 + 512·!N + 16·exposure)` T-cycles), pause/resume with
latched parameters, and the RAM lockout while a capture is running. On
completion it renders a 128×128 frame into SRAM bank 0 (the visible photo is
lines 8-119) from the host's thread-safe 128×112 grayscale `CameraState`,
applying exposure, gain, offset, zero-point, edge enhancement/extraction and
the 3-threshold comparator matrix. The SRAM contains photos, album data and the
calibration vector, and is persisted in the standard 128 KiB `.sav` layout.
`SystemCamera` converts system-camera frames or a user-configured virtual image
to the 128×112 grayscale sensor input.

## Saves

Battery-backed cartridges are saved as raw cartridge state, without interpreting
the game's save format:

```text
<save folder>/<ROM stem>.sav   raw SRAM/EEPROM (plus MBC6 flash, when applicable)
<save folder>/<ROM stem>.rtc   MBC3 RTC registers / HuC3 register file / TAMA5 RTC pages + timestamp
```

`.sav` files are written for battery-backed MBC1/MBC2/MBC3/MBC5/MBC6/MBC7,
MBC30, MMM01, HuC1, HuC3, TAMA5, Camera and no-MBC carts. MBC3, HuC3 and TAMA5 RTC
carts additionally get an `.rtc` file; when the ROM is loaded again, elapsed
wall-clock time is applied unless the RTC was halted (MBC3) or its timer is
disabled (TAMA5). MBC3 uses the 5-byte version-1 payload; HuC3 writes a
version-2 blob holding the 256 nybbles and sub-minute seconds; TAMA5 writes
53 bytes (four 13-nibble pages plus the PAGE register). Saves are written when
a ROM is switched or the emulator closes. The save folder is configured in
**Settings → General**.

## Input

Host input is separate from rendering. `EmulatorItem` implements
`InputInterface` and maps Qt keys to platform-neutral `InputButton` values
(`GbButton` is a Game Boy alias, so the GB joypad only consumes the eight
buttons it has and ignores future console buttons such as L/R/X/Y);
`GbJoypad` only models the `FF00/P1` matrix and its edge-triggered interrupt.
The same input interface also carries normalized accelerometer samples and
128×112 grayscale camera frames. `SystemAccelerometer` uses the Qt Sensors
backend, while configurable arrow keys provide a fallback. `SystemCamera` uses
Qt Multimedia for a system camera when one is available and enabled, otherwise
it loads the configured virtual image (or the built-in test card) through
`CameraImage`. The camera is only started while a Game Boy Camera cartridge is
active. The joypad, accelerometer and camera state remain Qt-free, so future
gamepad, replay or network backends can feed them without touching the
renderer.

## CMake notes

Boot ROM binaries are embedded into generated C++ sources by the
`qnemu_embed_boot_rom` helper in `qnemu/gb/CMakeLists.txt`. Device and test
source lists are explicit (no `aux_source_directory` globbing), so adding a
file is a visible build change and CMake IDEs can index it. Game Boy mapper
implementations share the raw RAM-bank persistence helpers in
`qnemu/gb/cartridge/mbc/GbRamBanks.h`. `qnemu_test` links the same `qnemu_ui`
static library as the application, so UI tests exercise the exact compiled
host code used by the app.

## Remaining host work for other consoles

The core/host contracts (emulation loop, display frame view, input buttons,
save target, sound sink), ROM metadata inspection, archive extension filtering,
dynamic platform collections and session loading (`SessionHost` /
`EmulatorSession`) are console-neutral. Remaining Game Boy assumptions are in
the composition root and UI preferences: `main.cpp` currently creates
`GbSessionHost` directly, the General settings page still describes and edits
GB launch-platform preferences (`dmgOnly`/`dualMode`), and some platform
settings notes/open-dialog filter labels still mention Game Boy hardware.
Adding another console means implementing its `SessionHost`/`RomInspector`,
extending `PlatformId`/descriptors and QML settings flavour, and adding its
host modules to the composition root; the controller and library models stay
unchanged.
