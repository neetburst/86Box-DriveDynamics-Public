# Drive Atlas • Windows x64

Build the viewer as described below, then run **DriveAtlas.exe** and press **Run cycle**. The program opens a local browser tab with the ST-225 selected. No installation, network service or running VM is required. Leave the DLL and scene beside the executable. Close the tab to finish. Its private loopback process exits after 90 seconds of inactivity.

## Operation

- Expand **Magnetic recording bench** on the ST-225 or ST3120A to examine 48 channel cells of a test sector. The green trace shows bipolar write current and the amber trace shows read head voltage. The controller selector on stepper drives can test MFM or RLL (2,7). RLL on an MFM drive is an experiment with a different controller.
- Try a normal 35 mA write, move the read head one track off center, then move it back. A weak 4 mA write needs a fresh recording to recover. The head current and voltage scales are estimates. Playback, profile resets and a new cycle can recreate the fixture. The test sector runs at rated speed separately from the animated head.
- The ST3120A uses an estimated three-zone RLL model. Other IDE drives without a supported recording code keep the mechanical view. The lab works with simulated test data only.

- **Run cycle** starts from rest. The ST-225 begins at cylinder 614 and uses the reconstructed firmware for calibration when installed. After READY and SEEK COMPLETE, it holds for 2.2 seconds and powers down. Other stepper disks use their own startup routines. Floppies, rotary hard drives, Zip, MO and optical media perform four sample accesses once locked. **End cycle** cancels the upcoming automatic actions.
- **Power on** leaves the spindle running. **Seek** requests a position using the selected gate. Position runs from the first logical address to the last. This moves from outside to inside on magnetic disks and outward on CD/DVD. **Write** simulates the gate on writable media and never modifies a disk image. **Butterfly** repeats alternating seeks of decreasing span. Commands wait for the drive to finish its current movement. Optical speed changes use the selected position.
- **Slow rotor** scales visible rotation to 1/60 so 3,600 RPM at 60 frames per second still looks like movement. RPM, elapsed time, the shaft angle readout, head movement and audio stay at engine speed. Turn it off for true phase. Use the bottom speed menu to slow everything together. Slow playback is silent.
- **Pause**, **+1 ms** and the history bar let you inspect up to 90 seconds of calculated motion and audio. **Live** returns to the current simulation. Issuing a command during review returns to the live drive. Switching profile, mechanism or fidelity starts a fresh instance. Changing camera or inspecting a part preserves drive state.
- Use **Heads** to see the moving assembly and **Bearing** on the ST-225 and ST-506 to see the calculated cage and ball motion. Click the plot title to switch quantities. Its bearing trace samples pulses at 1 ms and is intended for visual inspection.
- Keep the tab visible while playing. Playback pauses when the tab is hidden. For best results enable hardware acceleration in your browser. The CPU rendering fallback is slower. The **Surface** link opens the original separate schematic microscope. **Export GLB** captures a static pose.

## What is live

The Windows C bridge owns a drive from the same drivedynamics.dll used by the emulator. Each batch contains 100 ms of 48 kHz mono sound and state every millisecond. The viewer schedules the audio and interpolates the mechanical state on the same clock. A short buffer isolates the solver from graphics frame timing. The drive is independent of any VM running in 86Box.

All 13 original mechanisms keep their detailed geometry, custom optical labels and board views. Physical profiles can share a family model. For example, the ST-225 uses the ST-506-style enclosure, band drive and board. Component placement, bearings and circuits are illustrative. The ST-225 and ST-506 use the DLL's effective rolling geometry, with brass witness dots to reveal spin. Other bearing assemblies are static illustrations. The optical lens moves at its physical scale. Its displacement can be clearer in the numerical readout than in the overview.

The controller readout distinguishes ROM, PROM, reduced control and fallback. To use the [four optional firmware files](https://github.com/neetburst/86Box-DriveDynamics-ROMs), set `86BOX_STORAGE_ROMS` to the existing 86Box `roms/hdd/st506` directory or keep that ROM tree beside DriveAtlas.exe. The standalone viewer runs without 86Box and cannot read its configured search paths.

## Building Drive Atlas

Use 64-bit Windows, MSYS2 UCRT64 with GCC, CMake and Ninja, plus Node.js. The renderer dependencies are included. Run build.ps1 in PowerShell, then launch build/DriveAtlas.exe. The optional regression needs Node 22 or later and the ST-225 firmware. Set `86BOX_STORAGE_ROMS` as described above, then run `node test.cjs` from this directory. The test exercises all media and checks ST-225 startup timing and step counts. For a custom build directory, pass the path to DriveAtlas.exe as the first argument.
