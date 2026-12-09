# AVOPSEMU PS1 v71

### An Experimental Sony PlayStation 1 Emulator Written in C++17

**AVOPSEMU PS1** is an experimental Sony PlayStation 1 (PS1 / PSX) emulator written in C++17. The project focuses on CPU execution, GPU rendering, CD-ROM processing, DMA transfers, SPU audio, SIO communication, hardware timing, and real-game compatibility.

Formerly known as **PSLab**, the project is maintained as an independent PS1 repository. The PlayStation 2 project has been separated into **AVOPSEMU_PS2** and is not part of this repository.

| Project Information | Details |
|---|---|
| Project | AVOPSEMU PS1 |
| Version | **v71** |
| Platform | Windows x64 |
| Language | C++17 |
| Build system | CMake |
| Main frontend | Win32 / GDI |
| Optional frontend | Qt 6 Widgets |
| IDE | Visual Studio 2022 or newer |
| Architecture | x64 |
| License | MIT |

---

## Current Performance – BIOS

In the developer's current BIOS test, AVOPSEMU PS1 runs at approximately:

- **60 FPS GDI** — host-side frame submission rate through the Windows GDI renderer.
- **59 Hz PS1** — modeled PlayStation VBlank frequency reported by the emulator.
-<img width="1920" height="1080" alt="Screenshot (1362)" src="https://github.com/user-attachments/assets/5ed66489-4c20-48c5-baec-50416cea31bd" />
 


These are different measurements. GDI FPS describes host rendering submissions; PS1 Hz describes the emulated console's video timing. They are not the monitor's physical refresh rate and do not represent a universal in-game FPS result.

Performance depends on the BIOS, game, host computer, frontend, and test conditions.



## Gran Turismo 2 – In-Game

Gran Turismo 2 has reached in-game execution in AVOPSEMU PS1. This is a real-game compatibility milestone; it is not a claim of full compatibility or full-speed gameplay in every situation.


<img width="1920" height="1080" alt="Screenshot (1364)" src="https://github.com/user-attachments/assets/09d4f650-0ac6-447e-a95d-eed46c7995c8" />

---

## FIFA Football 2005 – Earlier Compatibility Milestone

An earlier development milestone reached the FIFA Football 2005 main menu and entered an actual football match.

The original v51 development capture recorded approximately 19 minutes to reach the main menu and approximately 67 minutes to load a match. These are **historical v51 measurements**, not v71 performance figures.

| Milestone | Historical result |
|---|---|
| PlayStation BIOS initialization | Reached |
| FIFA 2005 boot process | Successful |
| Main menu | Reached |
| Match loading | Completed |
| In-game football match | Reached |
| Full game compatibility | Not confirmed |

This milestone demonstrates progress beyond BIOS-only execution. It does not establish full-speed gameplay or complete emulation accuracy.

---

## Core Emulation Systems

### CPU – MIPS R3000A

The CPU subsystem implements the PlayStation's MIPS R3000A execution environment. Development areas include instruction fetch/decode/execute, register and memory operations, COP0, exceptions, interrupts, and debugging.

### GPU – Graphics Processing

The GPU processes GP0/GP1 commands and renders the PlayStation framebuffer. Development areas include polygons, rectangles, texture and CLUT operations, Gouraud shading, VRAM access, and video timing.

### CD-ROM

Handles CD-ROM commands, sector data, data FIFO operations, disc images, interrupts, and DMA integration.

### DMA – Direct Memory Access

Manages transfers between system memory and hardware devices, including CD-ROM and GPU channels, transfer synchronization, and memory-access behavior.

### SPU – Sound Processing Unit

Handles voice processing, PCM generation, audio buffering, playback synchronization, WSOLA-based processing, and the Windows audio backend.

### SIO – Serial Input/Output

Handles serial communication and digital controller protocol behavior, including data transmission, RX FIFO, ACK behavior, and interrupts.

---

## v68–v71 Development Updates

### CPU execution – v68 and v69

- Added the CPU run-batch path to execute instruction batches while preserving device-timing behavior.
- The Runner uses batches of 2048 instructions, retaining the existing batch size.
- Added deferred device ticks during verified quiet spans, with synchronization before operations that can observe or wake devices.
- v69 distinguishes side-effect-free MMIO loads from reads that have hardware side effects. Pure reads can synchronize pending ticks without unnecessarily ending the current execution phase.
- Added the cpu_run_equivalence_tests target to compare batched execution with single-step execution.

The v69 development report records equivalent final CPU/device state for its documented comparison cases. Some environment-dependent tests require BIOS or disc assets that may not be present in every build environment.

### PS1 clock pacing – v70

- Added pacing against emulated PS1 device clocks rather than relying only on the number of executed instructions.
- The PaceByDeviceClock setting controls this behavior and is enabled by default.
- This is intended to keep emulated hardware timing aligned with the PlayStation clock, independently of the host monitor refresh rate.

### GPU rasterizer – v71

The v71 rasterizer work focuses on textured triangles and Gpu::fragment():

- TexSampler prepares texture-page, texture-window, and CLUT parameters once per primitive.
- Integer scanline clipping reduces work outside the triangle.
- Incremental quotient/remainder stepping reduces repeated per-pixel division.
- An opaque, non-semitransparent path writes pixels directly.
- Gpu::fragment() removes the per-channel loop and simplifies color calculations.
- Direct VRAM reads are retained to preserve behavior when texture and framebuffer regions overlap.

The v71 rasterizer note documents the implementation and a reference build path using AVOPSEMU_TEXTURED_TRIANGLE_REFERENCE. It explicitly records that automated equivalence tests and performance measurements were not run for that particular v71 change in that development pass. Do not interpret the optimization description as a published real-game speedup.

Related development notes:
- CPU_RUN_V68.md
- CPU_RUN_V69.md
- PACE_CLOCK_V70.md
- RASTER_TEXEL_FRAGMENT_V71.md

---

## Windows Frontends

### Win32 / GDI

The primary Windows frontend is a native Win32 application using GDI for display. Its executable is **AVOPSEMU.exe**; the internal CMake target is **pslab**.

The frontend includes the existing Settings Center, Game Library, BIOS configuration, display options, performance information, and diagnostic capture features.

### Optional Qt 6 Widgets frontend

An optional Qt Widgets frontend is included in the source tree. It can be enabled on Windows x64 with the CMake option:

    -DAVOPSEMU_QT=ON

The CMake target is **avopsemu_qt**, and its output executable is **AVOPSEMU_Qt.exe**. Qt 6 Widgets must be installed and discoverable by CMake.

### WPF integration files

The repository also contains the ui/AVOPSEMU.Wpf project and native C API integration used by that frontend. Availability and build status depend on the corresponding .NET and Windows build environment.

---

## Settings and Game Library

The Windows frontend stores settings in:

    %LOCALAPPDATA%\AVOPSEMU\settings.ini

The Game Library stores its entries in:

    %LOCALAPPDATA%\AVOPSEMU\library.tsv

The library supports importing disc images, searching and sorting entries, reading SYSTEM.CNF metadata, displaying supported cover images, mounting discs, and booting games.

For multi-track BIN/CUE images, select the .cue file and keep all referenced BIN files in the same directory with their expected filenames.

---

## Build and Run

### Requirements

- Windows x64.
- Visual Studio 2022 or newer with Desktop development with C++.
- CMake and the Windows SDK.

### Win32 Release build

1. Clone or download this repository.
2. Open the repository folder containing CMakeLists.txt in Visual Studio.
3. Select the appropriate Windows Release configuration or preset.
4. Build the pslab target.
5. Run AVOPSEMU.exe.
6. Load a PlayStation BIOS through the frontend.
7. Import a CUE, BIN, or ISO disc image through the Game Library.

### Optional Qt build

Configure CMake on Windows with Qt 6 Widgets available using the option shown above, then build the avopsemu_qt target. The output executable is AVOPSEMU_Qt.exe.

---

## BIOS and Game Files

AVOPSEMU PS1 does not distribute PlayStation BIOS files or commercial game images. Users must provide their own legally obtained files.

A PlayStation BIOS image is required for the normal BIOS initialization process used by commercial games. Direct homebrew EXE execution is a separate path and does not replace the BIOS initialization process used by commercial games.

---

## Default Digital Controller Mapping

| Keyboard | PlayStation Controller |
|---|---|
| Arrow Keys | D-Pad |
| Z | Cross |
| X | Circle |
| A | Square |
| S | Triangle |
| Enter | Start |
| Shift | Select |
| Q | L1 |
| W | R1 |
| E | L2 |
| R | R2 |

Click the game window before playing. Only digital pad input is currently supported; analog controls and vibration are not claimed as implemented.

---

## Development Status and Validation

The repository contains automated test targets for CPU execution, CPU run equivalence, GPU rendering, raster equivalence, textures, timers, DMA, SIO, SPU, CD-ROM, Runner behavior, and other subsystems.

The presence of a test target does not mean it has passed in every environment. Results depend on the build configuration and required example BIOS/disc assets.

The v68/v69 development notes document CPU run equivalence checks and identify environment-dependent tests. The v71 rasterizer note documents syntax checks but states that tests and speed measurements were not run for that specific change. No whole-suite pass count or universal game-FPS claim is made here.

### GTA 2 test notes

The project includes a ps1_gt2_boot_tests target. A boot-test target alone does not establish full GTA 2 gameplay compatibility.

---

## Crash Diagnostics and Windows Capture

Session logs, crash logs, and diagnostic captures are stored in:

    %LOCALAPPDATA%\AVOPSEMU\Logs

The diagnostic system can record exception information, fault address, loaded module information, thread ID, executable SHA-256, and the last known emulated CPU state.

A complete native call stack may require a Windows Error Reporting (WER) or ProcDump memory dump. Full dumps can contain BIOS data, game RAM, and session information; protect them accordingly.

### Automatic Capture

Use **File → Automatic Capture to AppData** when available in the frontend. Captures are stored under:

    %LOCALAPPDATA%\AVOPSEMU\Captures

### Windows Error Reporting LocalDumps

To configure LocalDumps specifically for AVOPSEMU.exe, run PowerShell as Administrator:

~~~powershell
$dumpDir = Join-Path $env:LOCALAPPDATA 'AVOPSEMU\Logs\Dumps'
New-Item -ItemType Directory -Force -Path $dumpDir | Out-Null
$key = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\AVOPSEMU.exe'
New-Item -Force -Path $key | Out-Null
New-ItemProperty -Force -Path $key -Name DumpFolder -PropertyType ExpandString -Value $dumpDir | Out-Null
New-ItemProperty -Force -Path $key -Name DumpCount -PropertyType DWord -Value 10 | Out-Null
New-ItemProperty -Force -Path $key -Name DumpType -PropertyType DWord -Value 2 | Out-Null
~~~

DumpType=2 creates a full user-mode dump. To remove this configuration:

~~~powershell
Remove-Item -Recurse -Force $key
~~~

Microsoft documentation:  
https://learn.microsoft.com/en-us/windows/win32/wer/collecting-user-mode-dumps

### ProcDump

ProcDump is available from Microsoft Sysinternals:

https://learn.microsoft.com/en-us/sysinternals/downloads/procdump

---

## Project Separation – AVOPSEMU_PS2

AVOPSEMU PS1 and AVOPSEMU_PS2 are independent repositories. This repository contains the PlayStation 1 emulator only; it does not require the PS2 source tree or a parent CMake project.

---

## Roadmap

Ongoing development priorities include:

- Improving CPU execution performance while preserving instruction/device equivalence.
- Investigating CD-ROM FIFO and sector processing.
- Improving DMA transfer behavior and synchronization.
- Improving SPU playback and host audio buffering.
- Optimizing GPU rendering and frontend display.
- Expanding real-game compatibility.
- Improving hardware timing accuracy.
- Expanding diagnostics and automated validation.

The project prioritizes measurable improvements and correctness over unsupported feature claims.

---

## Project Resources

- **Repository:** https://github.com/nguyenthithinhbl88-code/AVOPSEMU_PS1
- **Source code:** https://github.com/nguyenthithinhbl88-code/AVOPSEMU_PS1
- **CPU run v68:** CPU_RUN_V68.md
- **CPU run v69:** CPU_RUN_V69.md
- **Clock pacing v70:** PACE_CLOCK_V70.md
- **Rasterizer v71:** RASTER_TEXEL_FRAGMENT_V71.md

## License

MIT License.

---

## About AVOPSEMU

AVOPSEMU is an independent emulator development project focused on recreating classic PlayStation hardware through software engineering, performance optimization, and compatibility research.

**From BIOS initialization to real-game execution — AVOPSEMU PS1 continues to evolve.**

### Search Keywords

AVOPSEMU, AVOPSEMU PS1, AVOPSEMU_PS1, PlayStation 1 Emulator, PlayStation Emulator, PS1 Emulator, PSX Emulator, Sony PlayStation Emulator, C++ PS1 Emulator, Windows PS1 Emulator, PlayStation 1 Emulation, PSX Emulation, Gran Turismo 2 PS1, FIFA Football 2005 PS1, MIPS R3000A Emulator, PlayStation GPU, PlayStation CD-ROM, PlayStation SPU, Retro Gaming, Open Source Emulator, Experimental Emulator.
