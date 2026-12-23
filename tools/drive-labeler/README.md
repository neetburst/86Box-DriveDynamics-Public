# Drive Labeler

Drive Labeler is a standalone native Qt 6 Widgets application using icons from 86Box. It supports labeling, curve tracing, profile export, and DriveDynamics audio comparison for hard disks (IDE/SCSI and ST-506/MFM), 3.5" and 5.25" floppy drives, CD/DVD optical drives, Iomega Zip and Jaz drives, Magneto-Optical (MO) drives, other removable disks (SyQuest, LS-120, PD), tape/QIC drives, and custom mechanisms. The interface uses C++. The WAV decoder, FFT, playback, curve solver and deterministic modeler use C. You can use the editor without the storage DLL. The optional profile preview and A/B audition use `drivedynamics.dll`.

## A first pass

1. Open a WAV, open a `.labels` file directly, drop either on the window, or press **New project (no WAV)** (`Ctrl+N`, or pass `--new`) to design a profile from scratch without a reference WAV. In WAV-less mode you can set the **Timeline (s)** length, draw curves against the dashed rated-frequency guide, audition directly through **Synthesized** playback, save `.labels`, and export `.profile`.
2. On the **Drive** tab, choose the **Drive type** (HDD, ST-506/MFM, 3.5" or 5.25" Floppy, CD/DVD, Iomega Zip, Iomega Jaz, MO, Removable disk, Tape, or Other) and optionally press **Load type defaults** to fill typical RPM, speed mode, geometry, and mechanical design values without altering your labels. Enter rated speed and frequency order when tracking a spindle ramp. An order is the ratio of the tracked frequency to the shaft frequency (`steady Hz × 60 / rated RPM`). For purely mechanical recordings with no speed curves (such as tray open/close, floppy insert/eject, or Zip clicks), RPM and order may be left at zero.
3. Drag over the waveform to select the start and end of spin-up (or any mechanical event). Pick the event type and press **Add**. Use the wheel to zoom, right drag to pan, and **Loop** to audition a region. The frequency and FFT menus control the view.
4. Choose **Draw curve** and place points directly on the spectrogram. Drag to edit. Hold Ctrl for local peak snapping. Escape leaves drawing mode. Outside drawing mode, double-click snaps to a nearby peak and Shift + double-click places the exact point. A point with order 0 uses the project order. A positive override converts it to the equivalent frequency at the project order. Use additional points to shape curvature, change slope, define plateaus or draw overshoot. For a complete preview, place points at both boundaries.
5. For optional assistance, select an existing Spin-up or Spin-down row and press **Trace ramp**. This replaces only suggested points in that range. The tracker follows an FFT ridge near a path constrained by your anchors, using dynamic programming to penalize jumps. Review the suggestions. Dragging or updating one converts it to a manual point. Manual anchors survive retracing. Ctrl+Z undoes the entire trace. There is no event detection on open, playback, save or export.
6. Mark all other events yourself. Drag across the waveform to start another selection and press **Add** to commit. **Update** edits the selected label. **Ranges only** hides point rows while keeping the curve visible. Available event types cover both rotary and removable/optical mechanisms:
   - Spindle & acoustics: `Spin-up`, `Steady speed`, `Spin-down`, `Curve point`, `Mode change`, `Tone`, `Speed change`, `Noise`, `Ignore`
   - Positioning & I/O: `Seek` (cylinder/track/LBA), `Step burst` (step count & period ms), `Track zero`, `Head bang`, `Startup test`, `Read / transfer`, `Write / format`, `Click / retry`
   - Media handling & optics: `Media insert`, `Media eject`, `Tray open`, `Tray close` (loaded 1 / empty 0), `Clamp / latch`, `Head load / park`, `Focus / track lock`
7. Enter optional pack/media geometry on the **Drive** tab and mechanical details (actuator, spindle drive, housing/loading style, pole pairs, and audition enclosure) on the **Design** tab. Zero means unspecified for dimensions and counts. Use millimeters for media diameter and radii, inches for form factor, and grams for the whole rotating media pack.
8. Ctrl+S saves editable labels alongside the WAV. Ctrl+Shift+S chooses a different file. **Export profile** generates a separate text profile. WAV files are read only. Keep the labels for further editing.

## Per-point smoothing

Select a marker in the spectrogram or a row in the table. Use **Point smoothing** on the **Label** tab. The slider or numeric percentage takes effect immediately. The panel shows raw Hz, fitted Hz and estimated RPM. The markers remain at the recorded values. The yellow line follows the fit. Ctrl+Z undoes a slider drag.

Manual points and older projects start at 0%. Newly traced points start at 65%. Select a ramp to adjust its traced points together while preserving manual anchors. The solver interpolates the two neighboring fitted values at each point's time and blends that estimate with the raw point. It solves the resulting equations simultaneously. At 0% a point is fixed. At 100% a run of points follows a straight line between fixed anchors. Ramp endpoints stay fixed. For an intentional abrupt slope change, pin that point at 0%.

Projects with nonzero smoothing use `DRIVE_LABELS 2`. Non-HDD projects or projects with an explicit speed mode record an optional `device <kind> <speed_mode>` header line while staying compatible with older HDD projects. Exported profiles keep raw observations and carry the smoothed positions and tangents in the knots. The display and export use the same solver.

## Profile data

`DRIVE_PROFILE 1` is a versioned line format. Times are seconds. The recording row gives rate and number of frames. The geometry row holds nominal RPM, order, diameter, platters/disks/discs, heads/pickups, cylinders/tracks, inner radius, outer radius and mass. `design` encodes actuator (1 stepper, 2 VCM, 3 sled+lens, 4 linear/capstan), transmission (1 direct, 2 belt, 3 gear/leadscrew, 4 friction/capstan), pole pairs, housing/exposure (1 enclosed, 2 open, 3 cartridge/shutter, 4 tray/slot-load), and form factor in inches. `device` records the drive kind (`hdd`, `st506`, `floppy35`, `floppy525`, `cd`, `dvd`, `zip`, `jaz`, `mo`, `removable`, `tape`, `other`) and speed mode (`unspecified`, `cav`, `clv`, `zclv`, `pcav`, `linear`). Zero leaves a numeric field unknown.

* `event` records type, start, end, value, auxiliary value, unmasked duration, RMS dBFS, peak dBFS, strongest spectral frequency in Hz, and relative powers in 20–120, 120–500, 500–1500, 1500–4000 and 4000 Hz to Nyquist. The floor is −160 dBFS.
* `observation` keeps the original point in seconds, Hz, effective order and provenance. Manual and traced points remain distinguishable. Ignore masks exclude observations and audio from fitting.
* `curve` gives the index, ramp direction, absolute start, duration and number of knots. A knot contains relative time, fraction of rated speed, slope in fractions per second, and provenance. Neighboring knots define a shape-preserving cubic Hermite segment. A `bend` row gives maximum absolute deviation from a straight ramp at the knots and signed trapezoidal area between the labeled points and that ramp. Missing points do not trigger tracing on export.
* `seek_fit_us` is an optional regression of event duration in microseconds on the square root of travel in cylinders/tracks. It requires known distances at two or more distinct lengths and nonnegative physically meaningful coefficients.
* `annular_inertia_proxy` estimates half the media mass times the sum of squared inner and outer radii, in kg m².

## Listen through the storage DLL

Open a labeled WAV, select **A/B compare** and press **Play**. The first pass is your recording. The second is synthesized from your current project. To try a change, select a curve point, adjust smoothing, change the base mechanism or enclosure, and play the interval again. No export is needed.

The **Play** selector above the waveform offers **Recording**, **Synthesized** and **A/B compare**. Choose any DriveDynamics base mechanism to its right — including named HDDs, ST-506 drives, 3.5"/5.25" floppies (`epson-sd800`, `alps-df354`, `epson-sd700`, `panasonic-ju475`), optical profiles (`cd-quicktray`, `dvd-quicktray`, `cd-slim`, `dvd-slim`), generic families (`generic-hdd`, `generic-st506`, `generic-floppy-35`, `generic-floppy-525`, `generic-zip`, `generic-mo`, `generic-cd`, `generic-dvd`), and any saved custom `.voice` profiles from the `voices/` folder. Select an acoustic enclosure (`bench`, `tower`, `desktop`, `-room` variants) on the **Design** tab.

The player loads `drivedynamics.dll` beside `drive-labeler.exe` and runs at 48 kHz in detailed mode. The recording supplies the comparison level only. Synthesis responds directly to all mechanical and acoustic labels: spin-up and spin-down ramps (tracking your curve points when two or more are present, or using natural motor physics otherwise), steady speed, seeks (with explicit tracks/cylinders or automatic stroke patterns when left at `-1`), step bursts, track-zero recalibration, head bangs, startup self-tests, click/retry bursts, optical focus sweeps, clamp/latch and head-load/park transients, speed changes on both optical and fixed-RPM drives, read/write gates and sequential track sweeps, media insert/eject/tray actions, plus live modal resonance (`Mode change`) and narrowband tones (`Tone`).

## Custom Voice Designer

Open the **Voice** tab (or click **Customize…** beside the Play voice selector) to build custom mechanical and acoustic profiles with the same intricacy as the built-in DriveDynamics voices:

* **Clone any starting point**: pick any built-in profile or generic family under **Start from** and click **Clone** to load all of its real engine parameters (spindle electrical model, geometry, rolling bearing geometry, MFM controller, 6 mechanism flags, 6 radiation/finish gains, 12 structural resonance modes, and 6 shaft harmonic orders).
* **Full parameter editing**:
  * **Motor & Mech**: nominal RPM, rotor inertia, bus voltage, max current, winding R/L, torque constant, supply R, pole pairs, max actuator velocity, inner/outer radius, track pitch, mounting, wear, imbalance, motor exposure, airflow gain, rolling bearing ball count/ratio/contact angle, and flags (`Soft carriage`, `Index recalibration`, `Single Hall sensor`, `Quick tray`, `Slim start`, `Self-bias braking`).
  * **Modes (12)**: 12 modal resonators (`Freq Hz`, `Weight`, `Decay ms`) plus motor/surface/step/slide/finish gains, with quick `Sort by Hz` and `Hz ×0.95` / `Hz ×1.05` tuning tools.
  * **Orders (6)**: 6 shaft harmonic orders (`Order ×shaft`, `Level`) with live computed `Hz @ RPM`.
* **Live audition, library & C export**: click **Use & test** to audition your custom voice immediately through `drivedynamics.dll` (`ps_set_voice()`), **Save** to store it in `voices/<id>.voice` so it appears directly in the Play voice dropdown, **Import/Export .voice…** (or drop a `.voice` file on the window) to share profiles, or **Copy C snippet** to copy a ready-to-paste `ps_profiles.c` voice entry and config block.

Use Drive Labeler with the matching ABI 6 library. Version 2 `.voice` files store the brake and controller independently of the voice ID. An edited cylinder count that no longer matches the controller uses generic stepping. Version 1 files retain their original generic controller and disabled self-bias. To recover the stock ST-225 behavior for a legacy clone, select **Seagate ST-225** under **MFM controller**, enable **Self-bias braking** and save.

## Export a ramp to WAV and CSV

Drop an exported `.profile` on `preview.exe`, or run:

    preview.exe my-drive.profile 1 generic-zip

The optional arguments are the curve index and the base DriveDynamics profile (defaults automatically from the profile's `device` type, e.g. `seagate-st3120a`, `epson-sd800`, `generic-zip`, `generic-mo`, `generic-cd`, `generic-dvd`). The program writes a 48 kHz mono preview WAV and CSV beside the profile.

## Reference audio

Supply your own WAV files. The [86Box reference assets](https://github.com/86Box/assets/tree/82de0b6c1e070e606c5ca2c486ece26/sounds/hdd/1992%20Seagate%20ST3120A) include independent ST3120A recordings. Calibrate each recording separately.

## Build and test

Use Windows with MSYS2 UCRT64, GCC, Qt 6 Widgets, CMake and Ninja. Run `build-gui.ps1` from PowerShell. Use `-QtRoot` to specify an alternate UCRT64 prefix. To enable playback through the engine and build the optional preview utility, run these commands from `tools/drive-labeler` with UCRT64 on `PATH`:

    cmake -S ../../src/storage/physical -B engine -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build engine
    Copy-Item engine/drivedynamics.dll build/
    gcc -std=c11 -O2 -municode -static-libgcc -I../../src/storage/physical preview.c -Lengine -ldrivedynamics -o build/preview.exe
    gcc -std=c11 -O2 -Wall -Wextra model.c model_test.c -o engine/model-test.exe

Run `model-test.exe` from a scratch directory. It verifies synthetic ramps, interval scoping, point protection, masking, interpolation, invalid input, byte-identical regeneration, and multi-device presets (HDD, ST-506, Floppy, CD/DVD, Zip/Jaz, MO, Removable, and Tape).
