# 86Box DriveDynamics

A physical storage simulation for 86Box. The C engine models spindle speed, actuator travel, drive readiness, mechanical audio and magnetic recording. It can run independently or alongside the emulator.

This public branch builds on [86Box master at a8b3f3d1](https://github.com/86Box/86Box/commit/a8b3f3d19ac9a016a9cf2613ff3fffac6ade5b8a). See [AUTHORS](AUTHORS) and [COPYING](COPYING).

## Build the engine and file viewer

Use a C11 compiler, CMake, Ninja, SQLite 3 and libzstd development files. The Qt 6 Widgets viewer also needs C++17. On Windows, use an MSYS2 UCRT64 toolchain. From the repository root run

~~~sh
cmake -S src/storage/physical -B build-engine -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS_VIEWER=ON
cmake --build build-engine
ctest --test-dir build-engine --output-on-failure
~~~

On Windows this builds `drivedynamics.dll`, `ps_viewer.exe` and the command-line converters. Keep `ps_compact` and `ps_86h` beside the viewer. Omit `-DPS_VIEWER=ON` for a C-only build.

## Linux build

The emulator, DriveDynamics shared library, command-line tools and Qt 6 media viewer have Linux build targets. Drive Atlas and Drive Labeler currently use Windows APIs. The [Linux build workflow](.github/workflows/drivedynamics-linux.yml) lists the Ubuntu development packages and runs focused storage tests. Use the same Qt 6 and SDL 2 configuration locally.

~~~sh
cmake -S . -B build --preset regular -DQT=ON -DUSE_QT6=ON -DSDL2=ON -DPHYSICAL_STORAGE=ON -DBUILD_TESTING=OFF -DDISCORD=OFF
cmake --build build --parallel
cmake --install build --prefix "$PWD/installed"
./installed/bin/86Box --help
~~~

The Linux executable loads `86box_storage.so` relative to the installed `bin` directory. Keep the installation tree together when moving it. Use the standalone instructions above for the optional viewer and tools.

## Run with 86Box

Follow the upstream build instructions below and add `-DPHYSICAL_STORAGE=ON` to the emulator's CMake configuration. The host uses the same storage sources and copies the DLL beside the Windows executable. Set the following environment variables before launching 86Box as needed.

| Setting | Effect |
| --- | --- |
| `86BOX_STORAGE_MODE=realtime` or `detailed` | Select the mechanics and sound fidelity. |
| `86BOX_STORAGE_FLUX=off`, `detailed`, `tracks`, or `tracks-detailed` | Control the floppy transition channel and continuous magnetic tracks for supported MFM configurations. |
| `86BOX_STORAGE_CD0=quicktray` or `slim` | Select an optional optical drive mechanism profile for CD/DVD drive 0 (substitute the drive index as needed). |
| `86BOX_STORAGE_SCSI_READY=1` | Require physical SCSI spin-up readiness and report sense `02/04/01` during startup. |
| `86BOX_STORAGE_ROMS` | Select a directory of optional drive firmware. |

### Drive firmware

For SCSI disks, select **Automatic** audio and a drive speed preset. The [SCSI setup and timing notes](src/storage/physical/SCSI.md) cover the optional ST-225N 8051 ROM, Cheetah 18LP C166 startup and seek routines from IBM B227, the remaining mechanical models and the `86BOX_STORAGE_SCSI_READY=1` startup check.

Live floppy and CD/DVD changes use the [media loading model](src/storage/physical/LOADING.md). Try ejecting a spinning disc, closing an empty tray, or swapping a floppy. The motion drives the sound and determines when the guest can access the new medium.

Install the [standard 86Box ROMs](https://github.com/86Box/roms). Then merge the four files from [the DriveDynamics firmware repository](https://github.com/neetburst/86Box-DriveDynamics-ROMs/tree/main/hdd/st506) into the same ROM tree under `roms/hdd/st506/`. Keep the case of each filename. For example, an ST-412 uses `roms/hdd/st506/ST412.bin`. Leave `86BOX_STORAGE_ROMS` unset for normal operation. If set, it points directly at a directory containing those files and overrides the normal search.

The ST-412, ST-225, ST-251 and MiniScribe 4020 profiles check firmware length and CRC32. If firmware is absent or invalid, 86Box uses the timing model. The ST-225 image was reconstructed from a listing and awaits comparison with a physical dump.

Use a copy of your media for experiments. Only attach an 86H file to a compatible build. Match the controller, geometry and speed profile. Machine BIOS and host controller ROMs, VM disks and recordings are supplied separately.

## Explore the project

- [Engine and C API](src/storage/physical/physical_storage.h) and [86Box integration](src/storage/host.c)
- [86H format, conversion and recovery](src/storage/physical/86H.md), [PSFlux viewer](src/storage/physical/PSFLUX.md) and [continuous-track model](src/storage/physical/CONTINUOUS_TRACKS.md)
- [86O optical images](src/storage/physical/86O.md), [optical channel](src/storage/physical/OPTICAL_CHANNEL.md), [CD stream](src/storage/physical/CD_STREAM.md) and [DVD stream](src/storage/physical/DVD_STREAM.md)
- [Floppy transition channel](src/storage/physical/ps_floppy_flux.md), [media loading model](src/storage/physical/LOADING.md) and [SCSI drives and firmware](src/storage/physical/SCSI.md)
- [Drive Atlas](tools/drive-atlas/README.md) for interactive 3D mechanisms driven by an independent simulation
- [Drive Labeler](tools/drive-labeler/README.md) for marking recordings, fitting speed curves and comparing synthesized audio
- [Optional drive firmware names, checksums and provenance](https://github.com/neetburst/86Box-DriveDynamics-ROMs)

---

(We need help in developing this emulator! See https://github.com/86Box/86Box/issues/7386 for details. Any and all help is appreciated.)

86Box
=====

[![Build Status](https://ci.86box.net/job/86Box/badge/icon)](https://ci.86box.net/job/86Box/)
[![License](https://img.shields.io/github/license/86Box/86Box)](COPYING)
[![Latest release](https://img.shields.io/github/release/86Box/86Box.svg)](https://github.com/86Box/86Box/releases)
[![Downloads](https://img.shields.io/github/downloads/86Box/86Box/total.svg)](https://github.com/86Box/86Box/releases)
[![Translation status](https://weblate.86box.net/widget/86box/86box/language-badge.svg)](https://weblate.86box.net/engage/86box/)

**86Box** is a low level x86 emulator that runs older operating systems and software designed for IBM PC systems and compatibles from 1981 through fairly recent system designs based on the PCI bus.

Features
--------

* Easy to use interface inspired by mainstream hypervisor software
* Low level emulation of 8086-based processors up to the Mendocino-era Celeron with focus on accuracy
* Great range of customizability of virtual machines
* Many available systems, such as the very first IBM PC 5150 from 1981, or the more obscure IBM PS/2 line of systems based on the Micro Channel Architecture
* Lots of supported peripherals including video adapters, sound cards, network adapters, hard disk controllers, and SCSI adapters
* MIDI output to Windows built-in MIDI support, FluidSynth, or emulated Roland synthesizers
* Supports running MS-DOS, older Windows versions, OS/2, many Linux distributions, or vintage systems such as BeOS or NEXTSTEP, and applications for these systems

Minimum system requirements and recommendations
-----------------------------------------------

* 64-bit Intel Core 2, AMD Athlon 64 or ARMv8 processor or newer
* 4 GB of RAM or higher
* **Windows version:** Windows 7 Service Pack 1 or newer on Intel/AMD systems; Windows 11 or newer on ARM systems
* **Linux version:** Ubuntu 16.04, Debian 9.0 or other distributions from 2016 onwards
* **macOS version:** macOS 10.14 Mojave or newer

Performance may vary depending on host and guest configuration. Most emulation logic is executed in a single thread. Therefore, systems with greater IPC (instructions per clock) capacity should be able to emulate higher clock speeds.

While 86Box already includes a manager for easy handling of multiple machines, some third-party ones exist as well:

* [Avalonia 86](https://github.com/notBald/Avalonia86) by [notBald](https://github.com/notBald) (Windows and Linux)
* [86Box Manager](https://github.com/86Box/86BoxManager) by [Overdoze](https://github.com/daviunic) (Windows only)
* [86Box Manager X](https://github.com/RetBox/86BoxManagerX) by [xafero](https://github.com/xafero) (Cross platform Port of 86Box Manager using Avalonia)
* [sl86](https://github.com/DDXofficial/sl86) by [DDX](https://github.com/DDXofficial) (Command-line 86Box machine manager written in Python)
* [Linbox-qt5](https://github.com/Dungeonseeker/linbox-qt5) by [Dungeonseeker](https://github.com/Dungeonseeker/) (Linux focused, should work on Windows though untested)
* [MacBox for 86Box](https://github.com/Moonif/MacBox) by [Moonif](https://github.com/Moonif) (MacOS only)

To manually use 86Box with multiple machines without a manager, use the `--vmpath`/`-P` command line option.

Routing screenshots
-------------------

Open **Settings → Routing** to see the video, audio, and MIDI routing graphs.

### Route audio to multiple host devices

In **Preferences → Sound**, select the backend and the output that VMs should
use by default. OpenAL supports playback and recording on Windows, macOS and
Linux. XAudio2 on Windows and optional FAudio builds can also select playback
devices and use OpenAL for recording. Available devices depend on the host
driver and backend.

In **Settings → Routing → Audio**, use **Assign outputs…** in the Output pane
or drag a wire from a source to a host output. For example, send **PC speaker**
to the laptop speakers, keep the sound cards on **Follow Preferences** for
headphones, and disconnect **Physical storage**. Saving applies the routes
to this VM. Each source goes to one device, and a device can play many sources.

* In a DriveDynamics build, **Physical storage** routes floppy, hard disk and
  optical drive mechanics together, including the PC speaker when mounted in
  the simulated case. Disconnecting this output silences the entire case mix
  while the drives continue to run. The separate **PC speaker** output is
  for a speaker outside that mix. **CD audio** carries the disc's music.
* Builds with `-DPHYSICAL_STORAGE=OFF` have separate floppy and hard disk
  outputs. The hard disk destination and mute setting double as the physical
  storage destination when switching builds.
* Each of the four sound card slots, the MIDI synth and other system audio
  have their own route. Hardware that mixes the speaker inside another chip,
  such as the Tandy 1000, keeps that chip's route. External MIDI messages use
  the MIDI routing page.
* If a named output cannot open, playback falls back to the preference and
  then the system default. The VM keeps the saved name. After reconnecting a
  device, reopen the output or restart the VM to retry it.

For recording, configure an input-capable card and enable **Enable audio input
(mic/line-in)** under **Settings → Sound**. Grant microphone access to 86Box
if the host asks. In the Audio **Input** pane, right-click empty space and
choose **Add block → Host audio input**. Double-click the block to choose a
device. Wire different inputs to different cards, or combine them with
**Gain** and **Mixer** blocks. One input can feed several cards.

The graph supports the input selected in Sound settings plus seven named
inputs. Missing named inputs contribute silence and retry independently.
Existing VMs keep their previous card connections and default devices.

![Video routing with a monitor clone and two cropped windows](screenshots/86box-monitor-windows.png)

![Audio input and output routing](screenshots/86box-routing-audio-split.png)

![MIDI routing with color-coded MIDI and MPU-401 inputs](screenshots/86box-midi-sockets.png)

Getting started
---------------

See [our documentation](https://86box.readthedocs.io/en/latest/index.html) for an overview of the emulator's features and user interface.

Community
---------

We operate an IRC channel and a Discord server for discussing 86Box, its development, and anything related to retro computing. We look forward to hearing from you!

[![Visit our IRC channel](https://kiwiirc.com/buttons/irc.ringoflightning.net/86Box.png)](https://kiwiirc.com/client/irc.ringoflightning.net/?nick=86box|?#86Box)

[![Visit our Discord server](https://discordapp.com/api/guilds/262614059009048590/embed.png)](https://discord.gg/QXK9XTv)

[Forum: SoftHistory](https://forum.softhistory.org/)

[Wiki: SoftHistory](https://wiki.softhistory.org/)

[Twitter: @86BoxEmulator](https://twitter.com/86BoxEmulator)

[YouTube: 86Box](https://youtube.com/c/86Box)

Contributions
-------------

We welcome all contributions to the project, as long as the [contribution guidelines](CONTRIBUTING.md) are followed.

Building
---------
For instructions on how to build 86Box from source, see the [build guide](https://86box.readthedocs.io/en/latest/dev/buildguide.html).

Licensing
---------

86Box is released under the [GNU General Public License, version 2](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html) or later. For more information, see the `COPYING` file in the root of the repository.

The emulator can also optionally make use of [munt](https://github.com/munt/munt), [FluidSynth](https://www.fluidsynth.org/) and [Ghostscript](https://www.ghostscript.com/), which are distributed under their respective licenses.

Donations
---------

We do not charge you for the emulator but donations are still welcome:
<https://paypal.me/86Box>.
You can also support the project on Patreon:
<https://www.patreon.com/86box>.

Acknowledgments
---------------

### Powered by
[![JetBrains logo.](https://resources.jetbrains.com/storage/products/company/brand/logos/jetbrains.svg)](https://jb.gg/OpenSource)
