AVOPSEMU PS1 v65
An Experimental Sony PlayStation 1 Emulator Written in C++17
AVOPSEMU PS1 is an experimental Sony PlayStation 1 (PS1 / PSX) emulator written in C++17 for Windows x64. The project now provides two optional desktop frontends over the same PS1 emulation codebase:
- Win32 / GDI — the original native Windows frontend, built as AVOPSEMU.exe.
- Qt 6 Widgets — an additional Windows frontend, built as AVOPSEMU_Qt.exe when AVOPSEMU_QT=ON.
The emulator focuses on software emulation of the original PlayStation hardware, including CPU execution, GPU rendering, CD-ROM processing, DMA transfers, SPU audio, SIO communication, timers, interrupts, and game compatibility. The project is experimental: hardware accuracy, game compatibility, and performance continue to evolve, and the project does not claim cycle-perfect emulation or full compatibility with every commercial game.

Formerly known as PSLab, the project evolved into AVOPSEMU PS1. The PlayStation 2 work was separated into the independent AVOPSEMU_PS2 project. This repository contains the PS1 project only and does not require or build the PS2 repository.
Project Information	Details
Project	AVOPSEMU PS1
Current source snapshot	v65
Platform	Windows x64
Programming language	C++17
Emulation core	Native C++ software emulator
Frontends	Win32 / GDI and optional Qt 6 Widgets
Build system	CMake / CMake Presets
Main Windows executable	AVOPSEMU.exe
Optional Qt executable	AVOPSEMU_Qt.exe
License	MIT


Highlights in v65
- The repository now includes an optional Qt 6 Widgets frontend alongside the existing Win32/GDI frontend.
- The Qt frontend uses the existing PS1 core, settings implementation, and game-library implementation; it is not a disconnected UI mock-up.
- CPU, GPU video, CD-ROM, and frontend source updates from the v56–v65 development sequence are present in the repository.
- The CD image reader includes a read-ahead cache for raw sectors. The v64 development note states that the modeled 75/150-sector-per-second rates were not changed.
- The Qt v65 update reduces some frontend work performed while holding the machine lock and exposes additional lock-wait measurements. It does not claim a measured gameplay speedup.
Development notes and their validation caveats are linked in Development Notes.
FIFA Football 2005 — Historical Compatibility Milestone
One of the project's earlier milestones was reaching the main menu and an in-game football match in FIFA Football 2005 for PlayStation 1.

This is a historical test result from an earlier development stage. It demonstrates that the emulator progressed beyond BIOS-only execution for this title, but it is not a v65 performance benchmark or a claim of full-speed gameplay.
Actual emulator screenshot
<img width="1920" height="1080" alt="Screenshot (1357)" src="https://github.com/user-attachments/assets/a3fe9170-dac4-496b-8bff-7486a57cbe96" />

Recorded compatibility status
Test	Recorded result
PlayStation BIOS initialization	Working in the recorded test
FIFA 2005 boot process	Successful in the recorded test
FIFA 2005 main menu	Reached
Match loading	Completed
In-game football match	Reached
Graphics rendering	Working in the recorded test
Full-game compatibility	Not confirmed
Full-speed gameplay	Not established


Historical performance observations
During the recorded test session:
- Reaching the FIFA 2005 main menu took approximately 19 minutes.
- Loading an actual football match took approximately 67 minutes.
- CPU performance fluctuated during loading.
- Video timing and frame submission still required investigation.
These timings describe that historical test environment only. They must not be interpreted as v65 measurements or as a prediction of performance on another computer.
Project Goals
The long-term goals of AVOPSEMU PS1 are to:
- Improve PlayStation 1 hardware-behavior accuracy.
- Improve CPU execution performance without changing device timing accidentally.
- Optimize software GPU rendering and VRAM operations.
- Improve CD-ROM command handling, sector reading, and FIFO behavior.
- Preserve correct DMA transfer ordering and synchronization.
- Improve SPU audio generation, buffering, and host playback.
- Expand commercial-game and homebrew compatibility.
- Improve frontend usability and diagnostics.
- Keep performance claims tied to reproducible measurements and clearly identified workloads.
Core Emulation Systems
CPU — MIPS R3000A
The CPU subsystem implements the PlayStation's MIPS R3000A execution environment. Development areas include:
- Instruction fetch, decode, and execution.
- CPU registers and memory access.
- COP0 system control, exceptions, and interrupts.
- CPU debug registers, breakpoints, and diagnostic tracing.
- Profiling of CPU execution and device-tick overhead.
- Fast paths for selected RAM and scratchpad accesses.
GPU — Graphics Processing
The GPU subsystem processes GP0/GP1 commands and renders the PlayStation framebuffer using a software-rendering path.

Development areas include:
- Polygon, rectangle, and line processing.
- Texture and CLUT handling.
- Gouraud shading.
- VRAM access and framebuffer presentation.
- Video timing, scanlines, HBlank, and VBlank behavior.
- Rendering and display-submission performance.
The v57 development note describes arithmetic and early-exit changes in Gpu::tick_video(). It explicitly does not provide a measured game-FPS improvement.
CD-ROM and Disc Images
The CD-ROM subsystem handles disc commands, sector data, FIFO behavior, and interrupt signaling.

The repository includes support for CUE/BIN and ISO disc-image workflows. For multi-track BIN/CUE images, select the .cue file and keep the referenced BIN files together with their expected filenames.

The v64 development note records a 32-sector read-ahead cache in the disc-image reader. It states that the modeled 75/150-sector-per-second rates were not changed.
DMA — Direct Memory Access
The DMA subsystem handles transfers between system memory and PlayStation devices, including:
- DMA channel control and synchronization.
- CD-ROM data transfers.
- GPU transfers.
- Transfer diagnostics and compatibility tests.
SPU — Sound Processing Unit
The SPU subsystem handles PlayStation audio generation and host playback, including:
- Voice processing and PCM generation.
- Audio buffering and playback synchronization.
- Reverb and interpolation-related processing.
- Windows audio output integration.
- Audio resampling and time-stretching components.
SIO — Serial Input / Output
The SIO subsystem provides digital controller communication, including serial transfer behavior, RX FIFO handling, ACK behavior, and interrupt signaling.

The current frontends provide keyboard-based digital-pad input. Analog input and controller vibration are not implemented.
Timers, Interrupts, and Hardware Timing
The emulator models the three PlayStation timers and their interactions with GPU timing sources, blanking signals, and interrupts. Timing-sensitive changes are treated separately from host UI work; a frontend optimization is not intended to silently change emulated hardware timing.
Diagnostics and Performance Counters
The project includes CPU diagnostic output, instruction-trace export, event logging, breakpoints, profiling counters, and Windows crash-diagnostic support. Available counters depend on the frontend and the active debug settings.
Windows Frontend — Win32 / GDI
The original native Windows frontend remains available and is built as AVOPSEMU.exe. Its internal CMake target is pslab for build compatibility.

Main features include:
- Settings Center and Game Library.
- 4:3 game display and window-size controls.
- Dark, Light, and AMOLED themes.
- Accent-color and font-size settings.
- Toolbar and status-bar visibility settings.
- FPS/performance HUD.
- Sidebar and existing debugger visibility controls.
- Keyboard mapping and controller-input presets.
- Audio mute and frame-pacing options.
- BIOS path configuration.
Win32 keyboard shortcuts
Key	Function
F5	Run / Pause
F9	Toggle the existing debugger
F11	Toggle theater mode


Win32 settings and game library
Settings are stored under:
%LOCALAPPDATA%\AVOPSEMU\settings.ini
The game library is stored under:
%LOCALAPPDATA%\AVOPSEMU\library.tsv
The library supports importing CUE, BIN, and ISO images, searching and sorting entries, reading SYSTEM.CNF metadata, displaying PNG/JPEG/BMP covers, mounting discs, and starting a game session. Per-game host overrides are limited to the options implemented by the frontend, including speed limiting and mute.

Playtime is recorded for a game-disc session while the Runner is running. BIOS-only execution and direct homebrew EXE execution are not counted as game-library play sessions.
Win32 frontend limitations
The following features are not implemented as complete frontend features:
- Physical gamepad and analog-controller support.
- Controller vibration.
- Per-game controller profiles.
- A complete dockable debugger studio.
- Memory hex editor.
- GPU command monitor.
The project does not label these unfinished features as working options.
Qt Frontend — Qt 6 Widgets
The repository includes an additional Qt 6 Widgets frontend in qt/main.cpp. It is an alternative Windows desktop frontend that links to the existing ps1_core and avopsemu_frontend libraries. The original Win32/GDI frontend remains in the project and is not replaced by Qt.

The Qt executable is named AVOPSEMU_Qt.exe. Its CMake target is avopsemu_qt. Qt support is optional and is disabled by default; enable it with -DAVOPSEMU_QT=ON on Windows.
Qt interface screenshot
<img width="1920" height="1080" alt="image" src="https://github.com/user-attachments/assets/e0ec181c-4d58-4c9a-804b-eb8d5dbb50cc" />

<img width="1920" height="1080" alt="image" src="https://github.com/user-attachments/assets/820adf2a-b71e-49d7-8e07-e20e9fb2db21" />


-->Qt frontend features present in the source
Game Library
- Import CUE, BIN, and ISO disc images.
- Search and sort the game list.
- Display available game metadata and cover images.
- Remove an entry without deleting the original disc image.
- Select a BIOS image and check that it is 512 KiB.
- Set a cover image for a library entry.
- Configure the implemented per-game host options, including speed limiting and mute.
Emulation window
- The library window and game-display window are separate.
- Start a selected disc after a valid BIOS is configured.
- Start the BIOS without a disc.
- Load a PS1 homebrew EXE directly.
- Pause, resume, reset, stop, and switch the display window to fullscreen.
- Display optional on-screen performance information.
Settings
The Qt frontend uses the existing preferences implementation and stores settings in the same per-user AVOPSEMU settings location. Available settings include:
- Dark, Light, and AMOLED themes.
- Accent color and font size.
- Toolbar, status bar, library, and debugger visibility.
- On-screen performance information.
- Speed limiting, mute, display stretching, and fullscreen preference.
- Keyboard mapping presets.
- CPU profiler and instruction-trace settings.
- Reserved-instruction and CPU-exception break options.
- PC breakpoint and diagnostic logging settings.
The Qt frontend uses the same game-library data file:
%LOCALAPPDATA%\AVOPSEMU\settings.ini
%LOCALAPPDATA%\AVOPSEMU\library.tsv
Performance and debugger pages
The Qt source provides a performance dashboard with modeled VBlank rate, MIPS, frame-submission timing, CPU usage indicators, GPU counters, memory capacities, audio state, CD-ROM state, DMA registers, timer/interrupt state, and profiler counters where enabled.

The debugger page provides diagnostic text, instruction-trace export, event-log output, breakpoint access through settings, log saving, and VRAM image export. It is not a complete debugger studio and does not include a memory hex editor or a full GPU command viewer.
Qt keyboard shortcuts
Key	Function
F5	Resume
F6	Pause
F11	Toggle fullscreen
Esc	Exit fullscreen


The game window also includes toolbar actions for reset, stop, and short Start/Cross input tests.
Qt frontend scope and limitations
- The Qt frontend is Windows-specific in the current CMake configuration.
- It uses keyboard-based digital-pad input; physical gamepad, analog controls, and vibration are not implemented.
- A performance dashboard reports emulator and host measurements; those values are not equivalent to the monitor's physical refresh rate.
- The existence of a dashboard or debugger page does not imply that every advanced debugging tool is implemented.
BIOS, Disc Images, and Legal Notes
AVOPSEMU PS1 does not distribute PlayStation BIOS files or commercial game images. Users must provide their own legally obtained files.

A PlayStation BIOS image is required for the normal BIOS initialization flow used by commercial games. The frontends validate the BIOS file expected by this project as 512 KiB. Direct homebrew EXE execution is a separate development workflow and does not replace the BIOS initialization process required by commercial games.

For multi-track BIN/CUE discs, select the .cue file and keep all BIN files referenced by the cue sheet in the same directory with their expected filenames.
Default Keyboard Mapping
The common digital-pad mapping is:
Keyboard	PlayStation Controller
Arrow Keys	D-Pad
Z	Cross
X	Circle
A	Square
S	Triangle
Enter	Start
Shift	Select
Q	L1
W	R1
E	L2
R	R2


The frontends provide keyboard mapping presets, including a WASD-based layout. Click or activate the game window before sending keyboard input. Only digital-pad input is currently supported; analog controls and vibration are not implemented.
Development Notes and Validation
The repository contains development notes from several version milestones. Their validation status is specific to the time and environment recorded in each file. A source change, a successful compile, a passing unit test, and verified commercial-game compatibility are different levels of evidence and should not be treated as interchangeable.
Milestone	Source-area summary	Reference
v51	CPU, GPU, and WSOLA improvements from the earlier release	[PS1_PERFORMANCE_CPU_UPDATE_V51.md](PS1_PERFORMANCE_CPU_UPDATE_V51.md), [BENCHMARK_V51.txt](BENCHMARK_V51.txt), [VALIDATION_V51.txt](VALIDATION_V51.txt)
v56	CPU interrupt/REGIMM handling and selected memory/tick fast paths	[CPU_FIX_V56.md](CPU_FIX_V56.md)
v57	GPU video-tick arithmetic and early-exit changes; the note does not claim a measured game-FPS improvement	[GPU_VIDEO_V57.md](GPU_VIDEO_V57.md)
v58–v63	Qt Widgets frontend development: library, separate emulation window, performance page, settings, and BIOS-only start	[QT_UI_V58.md](QT_UI_V58.md), [QT_UI_V60.md](QT_UI_V60.md)
v62	Optional GCC/MinGW profile-guided optimization configuration	[CPU_STEP_V62.md](CPU_STEP_V62.md)
v64	32-sector read-ahead cache in the disc-image reader	[CDROM_V64.md](CDROM_V64.md)
v65	Qt frontend lock-scope and lock-wait instrumentation changes	[LOCK_V65.md](LOCK_V65.md)


Benchmark interpretation
- The v51 benchmark file describes synthetic CPU, GPU, and audio workloads. Its results are not real-game FPS measurements.
- The v62 note records an experimental Linux synthetic PGO result. It was trained on the same synthetic benchmark workload and must not be presented as a general game-performance improvement.
- The v57 and v65 notes do not provide a measured game-performance gain.
- No performance number in this README should be interpreted as proof of full-speed gameplay.
Compatibility and test status
The repository retains earlier BIOS, Game Library, FIFA 2005, GTA 2 library, and automated-test records. Those are historical records tied to their original test environment and version. In particular, an earlier GTA 2 library test confirmed import, metadata extraction, and disc mounting; it did not prove GTA 2 gameplay compatibility.

This README does not claim a new aggregate v65 CTest pass count or full commercial-game compatibility matrix. Check the versioned validation files and the current build/test output when reporting a specific test result.
Crash Diagnostics and Windows Capture
Windows session logs and diagnostic files are stored under:
%LOCALAPPDATA%\AVOPSEMU\Logs
Known log names include session.log, crash.log, and capture.log. Diagnostic records may include the exception code, fault address, loaded-module information, thread ID, executable SHA-256, host instruction pointer, and last known emulated CPU PC/opcode. A complete call stack generally requires a Windows Error Reporting or ProcDump memory dump.

The Win32 frontend's automatic capture function, where available, can save diagnostic logs, raw VRAM, a VRAM image, and a framebuffer image under:
%LOCALAPPDATA%\AVOPSEMU\Captures
Windows Error Reporting LocalDumps
To enable LocalDumps specifically for AVOPSEMU.exe, run PowerShell as Administrator:
$dumpDir = Join-Path $env:LOCALAPPDATA 'AVOPSEMU\Logs\Dumps'
New-Item -ItemType Directory -Force -Path $dumpDir | Out-Null
$key = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\AVOPSEMU.exe'
New-Item -Force -Path $key | Out-Null
New-ItemProperty -Force -Path $key -Name DumpFolder -PropertyType ExpandString -Value $dumpDir | Out-Null
New-ItemProperty -Force -Path $key -Name DumpCount -PropertyType DWord -Value 10 | Out-Null
New-ItemProperty -Force -Path $key -Name DumpType -PropertyType DWord -Value 2 | Out-Null
DumpType=2 requests a full user-mode dump. Dumps may contain BIOS data, game RAM, and session information. Protect the dump directory and do not publish dump files publicly.

To remove the configuration:
Remove-Item -Recurse -Force $key
Microsoft documentation: Collecting User-Mode Dumps.
ProcDump
To monitor a Release execution with ProcDump from Sysinternals:
$dumpDir = Join-Path $env:LOCALAPPDATA 'AVOPSEMU\Logs\Dumps'
.\procdump64.exe -accepteula -e -ma -w AVOPSEMU.exe "$dumpDir"
- -e captures unhandled exceptions.
- -ma requests a full dump.
- -w waits for the target process to start.
Avoid configuring competing automatic-debugging mechanisms when WER LocalDumps collection is required. See Microsoft Sysinternals ProcDump.
Build and Run
Requirements — Win32 frontend
- Windows x64.
- Visual Studio 2022 with Desktop development with C++.
- Windows SDK.
- CMake and Ninja.
- Git, if cloning the repository.
The committed CMakePresets.json uses preset schema version 3, which requires CMake 3.21 or newer. The top-level CMakeLists.txt declares CMake 3.16 as the project minimum, but use CMake 3.21+ when invoking the committed presets.
Get the source
git clone https://github.com/nguyenthithinhbl88-code/AVOPSEMU_PS1.git
cd AVOPSEMU_PS1
Build the Win32 / GDI frontend with the Visual Studio 2022 generator
Run these commands from a Visual Studio 2022 Developer PowerShell or a terminal where the MSVC x64 build tools are available:
cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64
cmake --build build-vs --config Release --target pslab
.\build-vs\Release\AVOPSEMU.exe
The internal target is pslab; the output executable is AVOPSEMU.exe.
Build the Win32 / GDI frontend with the repository preset
The windows-release preset uses the Ninja generator and configures a Release x64 build:
cmake --preset windows-release
cmake --build build/windows-release --target pslab --parallel
The resulting executable is build/windows-release/AVOPSEMU.exe.

To open the project in Visual Studio, open the repository folder containing CMakeLists.txt, select the windows-release CMake preset, select the AVOPSEMU.exe startup item (target pslab), and run with Ctrl+F5.
Run the automated test suite
Build the test targets first, then run CTest. For the Visual Studio generator:
cmake --build build-vs --config Release
ctest --test-dir build-vs -C Release --output-on-failure
For the Ninja preset:
cmake --build build/windows-release --parallel
ctest --test-dir build/windows-release --output-on-failure
The test count depends on platform and configuration. Windows-only C API and frontend tests are not all available in non-Windows builds.
Build the Qt 6 Widgets frontend with MinGW-w64 x64
Qt is optional. The Qt target is enabled only when configuring a Windows build with AVOPSEMU_QT=ON.
Install the matching Qt kit
Install a Qt 6.x Desktop MinGW 64-bit kit and its matching MinGW-w64 compiler tools. The Qt and compiler kits must match: do not combine a Qt MSVC package with a MinGW compiler, or a Qt MinGW package with an MSVC compiler.

The v65 Qt build was recorded with Qt 6.12.1 MinGW 64-bit. For Qt 6.12, Qt's supported Windows x86_64 configurations include MSVC 2022 and MinGW-w64 15.1. See Qt for Windows — Supported Configurations.
Configure and build
Open a CMD or PowerShell session with the matching MinGW toolchain on PATH. Adjust the example Qt and MinGW directories to the paths installed on your computer:
set "QT_ROOT=C:\Qt\6.12.1\mingw_64"
set "PATH=C:\Qt\Tools\mingw1510_64\bin;%QT_ROOT%\bin;%PATH%"

cmake -S . -B build-qt-mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DAVOPSEMU_QT=ON -DCMAKE_PREFIX_PATH="%QT_ROOT%"
cmake --build build-qt-mingw --target avopsemu_qt --parallel
Replace the sample paths with the actual Qt kit and matching MinGW toolchain paths on your PC. If you use PowerShell, set environment variables with Env: Path and Env: Qt Root or run the commands from the Qt-provided MinGW environment.

The CMake target is avopsemu_qt; the executable is named AVOPSEMU_Qt.exe. The project CMake configuration invokes Qt's windeployqt after the Qt executable is built to copy the Qt runtime dependencies into the output directory. For more information, see Qt for Windows — Deployment.
Qt Creator workflow
Alternatively, open the repository's CMakeLists.txt in Qt Creator, select the matching Desktop Qt 6.x MinGW 64-bit kit, set the CMake cache variable AVOPSEMU_QT to ON, configure the project, and build the avopsemu_qt target.
Note about the vs2026-qt preset
The repository also contains a vs2026-qt preset. It selects the Visual Studio 18 2026 CMake generator and reads the Qt install prefix from QT_ROOT_DIR. This is a different toolchain from the MinGW instructions above. Do not select that preset when using a MinGW Qt kit; use a matching Visual Studio generator and MSVC-built Qt package only when that exact environment is installed and verified.
Project Separation — AVOPSEMU_PS2
AVOPSEMU PS1 became an independent repository after the v46 project separation. The PlayStation 2 source, tests, ELF demos, and PS2-specific documentation belong to the separate AVOPSEMU_PS2 project.

This repository is exclusively for AVOPSEMU PS1. It does not require a parent CMake project, and the PS1 and PS2 directories do not need to be placed next to each other.
Roadmap
AVOPSEMU PS1 remains an experimental emulator project. Development priorities include:
- Improving CPU execution correctness and performance.
- Investigating CD-ROM command, FIFO, and sector-processing behavior.
- Improving DMA transfer ordering and synchronization.
- Improving audio playback and host buffering.
- Optimizing GPU timing, rasterization, and frontend presentation.
- Expanding PlayStation game compatibility.
- Improving diagnostics and reproducible automated validation.
- Continuing frontend usability work while preserving the existing Win32 frontend.
The project prioritizes measurable correctness and clearly documented limitations over unsupported feature claims.
Project Resources
- Repository: https://github.com/nguyenthithinhbl88-code/AVOPSEMU_PS1
- Qt frontend source: [main.cpp](qt/main.cpp)
- CMake configuration: [CMakeLists.txt](CMakeLists.txt)
- CMake presets: [CMakePresets.json](CMakePresets.json)
- Visual Studio guide: [OPEN_IN_VISUAL_STUDIO.md](OPEN_IN_VISUAL_STUDIO.md)
- v51 performance notes: [PS1_PERFORMANCE_CPU_UPDATE_V51.md](PS1_PERFORMANCE_CPU_UPDATE_V51.md), [BENCHMARK_V51.txt](BENCHMARK_V51.txt)
- v51 validation record: [VALIDATION_V51.txt](VALIDATION_V51.txt)
- v56 CPU update: [CPU_FIX_V56.md](CPU_FIX_V56.md)
- v57 GPU video update: [GPU_VIDEO_V57.md](GPU_VIDEO_V57.md)
- v58 Qt UI update: [QT_UI_V58.md](QT_UI_V58.md)
- v60 Qt UI update: [QT_UI_V60.md](QT_UI_V60.md)
- v62 CPU/PGO note: [CPU_STEP_V62.md](CPU_STEP_V62.md)
- v64 CD-ROM update: [CDROM_V64.md](CDROM_V64.md)
- v65 Qt lock update: [LOCK_V65.md](LOCK_V65.md)
External build references
- Qt 6 — Getting Started with CMake
- Qt 6 — Making Qt Available in CMake Projects
- Qt 6.12 — Supported Windows Configurations
- Qt 6.12 — Windows Deployment
- CMake — Presets Version Reference
License
MIT License. See LICENSE.
AVOPSEMU PS1 is an independent emulator development project focused on recreating classic PlayStation hardware through software engineering, compatibility research, performance analysis, and iterative frontend development.

From BIOS initialization to commercial-game experiments, AVOPSEMU PS1 continues to evolve.

Search keywords: AVOPSEMU, AVOPSEMU PS1, AVOPSEMU_PS1, PlayStation 1 Emulator, PS1 Emulator, PSX Emulator, Sony PlayStation Emulator, C++ PS1 Emulator, Windows PS1 Emulator, Qt PS1 Emulator, MIPS R3000A Emulator, PlayStation GPU, PlayStation CD-ROM, PlayStation SPU, Retro Gaming, Open Source Emulator.
