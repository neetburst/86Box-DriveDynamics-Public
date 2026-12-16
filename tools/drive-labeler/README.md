# Drive Labeler

Drive Labeler is a standalone native Qt 6 Widgets application using icons from 86Box. The interface uses C++. The WAV decoder, FFT, playback, curve solver and deterministic modeler use C. You can use the editor without the storage DLL. The optional profile preview uses the DLL.

## A first pass

1. Open a WAV or drop one on the window. The matching .labels file opens if present.
2. Enter rated speed and the frequency order on the Drive tab. An order is the ratio of the tracked frequency to the shaft frequency. For a known steady line, use steady Hz × 60 / rated RPM. Set order to 1 only when following the fundamental. A fractional value can represent a measured frequency ratio. Do not equate it with a pole count.
3. Drag over the waveform to select the start and end of spin-up. Pick Spin-up and press Add. Use the wheel to zoom, right drag to pan, and Loop to audition a region. The frequency and FFT menus control the view.
4. Choose Draw curve and place points directly on the spectrogram. Drag to edit. Hold Ctrl for local peak snapping. Escape leaves drawing mode. Outside drawing mode, double-click snaps to a nearby peak and Shift + double-click places the exact point. A point with order 0 uses the project order. A positive override converts it to the equivalent frequency at the project order. Use additional points to shape curvature, change slope, define plateaus or draw overshoot. For a complete preview, place points at both boundaries.
5. For optional assistance, select an existing Spin-up or Spin-down row and press Trace ramp. This replaces only suggested points in that range. The tracker follows an FFT ridge near a path constrained by your anchors, using dynamic programming to penalize jumps. Review the suggestions. Dragging or updating one converts it to a manual point. Manual anchors survive retracing. Ctrl+Z undoes the entire trace. There is no event detection on open, playback, save or export.
6. Mark all other events yourself. Drag across the waveform to start another selection and press Add to commit. Update edits the selected label. Ranges only hides point rows while keeping the curve visible. Mark a mode change or tone with Hz and optionally order. Mark seeks with start and end cylinder numbers, or -1 for an unknown endpoint. Head bang, track zero, steady speed, startup test, noise and ignore are optional. A startup test range can contain smaller events. Use Ignore to mask contamination. Each ramp needs a distinct time span.
7. Enter optional pack geometry on the Drive tab and mechanical details on the Design tab. Zero means unspecified for drive dimensions and counts. Use millimeters for media diameter and radii, inches for form factor, and grams for the whole rotating media pack. If you enter annulus dimensions for inertia estimation, use the physical material boundaries. The hub, clamp and other moving parts are excluded from that estimate.
8. Ctrl+S saves editable labels alongside the WAV. Ctrl+Shift+S chooses a different file. Export profile generates a separate text profile. WAV files are read only. Keep the labels for further editing.

## Per-point smoothing

Select a marker in the spectrogram or a row in the table. Use Point smoothing on the Label tab. The slider or numeric percentage takes effect immediately. The panel shows raw Hz, fitted Hz and estimated RPM. The markers remain at the recorded values. The yellow line follows the fit. Ctrl+Z undoes a slider drag.

Manual points and older projects start at 0%. Newly traced points start at 65%. Select a ramp to adjust its traced points together while preserving manual anchors. The solver interpolates the two neighboring fitted values at each point's time and blends that estimate with the raw point. It solves the resulting equations simultaneously. At 0% a point is fixed. At 100% a run of points follows a straight line between fixed anchors. Ramp endpoints stay fixed. For an intentional abrupt slope change, pin that point at 0%.

Projects with nonzero smoothing use DRIVE_LABELS 2. They retain the raw point data and its smoothing percentage. The older editor cannot open those files. Exported profiles keep raw observations and carry the smoothed positions and tangents in the knots. The display and export use the same solver.

## Profile data

DRIVE_PROFILE 1 is a versioned line format. Times are seconds. The recording row gives rate and number of frames. The geometry row holds nominal RPM, order, diameter, platters, heads, cylinders, inner radius, outer radius and mass. Design encodes actuator (1 stepper, 2 VCM), transmission (1 direct, 2 belt), pole pairs, exposure (1 enclosed, 2 open), form factor in inches. Zero leaves a field unknown.

* event records type, start, end, value, auxiliary value, unmasked duration, RMS dBFS, peak dBFS, strongest spectral frequency in Hz, and relative powers in 20–120, 120–500, 500–1500, 1500–4000 and 4000 Hz to Nyquist. The floor is −160 dBFS. Short events have limited frequency resolution. Power is estimated over up to 80 Hann windows per region. The strongest spectral line may be unrelated to shaft speed.
* observation keeps the original point in seconds, Hz, effective order and provenance. Manual and traced points remain distinguishable. Ignore masks exclude observations and audio from fitting.
* curve gives the index, ramp direction, absolute start, duration and number of knots. A knot contains relative time, fraction of rated speed, slope in fractions per second, and provenance. Neighboring knots define a shape-preserving cubic Hermite segment. A bend row gives maximum absolute deviation from a straight ramp at the knots and signed trapezoidal area between the labeled points and that ramp. Missing points do not trigger tracing on export.
* seek_fit_us is an optional regression of event duration in microseconds on the square root of travel in cylinders. It requires known distances at two or more distinct lengths and nonnegative physically meaningful coefficients. It includes the timing of whatever you marked, including any settling or overhead in your range.
* annular_inertia_proxy estimates half the media mass times the sum of squared inner and outer radii, in kg m². No current, firmware behavior or drive internals are inferred from a pitch transition.

## Listen through the storage DLL

Open a labeled WAV, select **A/B compare** and press **Play**. The first pass is your recording. The second is synthesized from your current project. To try a change, select a curve point, adjust smoothing and play the interval again. No export is needed.

The **Play** selector above the waveform offers **Recording**, **Synthesized** and **A/B compare**. Choose a base HDD to its right. Drag a range, select a label or play from the cursor. Loop repeats the selected source or the entire pair. Rendering runs in a worker and can be canceled. Each selection is limited to 10 minutes. The player matches the RMS level of the selection once, with peak protection. The gain stays fixed during each pass.

The player loads drivedynamics.dll beside drive-labeler.exe. The C engine runs at 48 kHz in detailed mode. The recording supplies the comparison level only. Timing comes from your spin-up and spin-down intervals with at least two curve points each. With no ramps, the player starts at running speed. The engine can use your RPM, pole pairs, exposure, media radii and mass. Other mechanical properties come from the selected base profile. Seeks need a cylinder count and valid start and end cylinders. Their labels set the start time and target, and the simulated actuator determines duration. Unspecified seeks are skipped, including those in the startup example. Tone, self-test and other descriptive markers remain annotations.

## Export a ramp to WAV and CSV

Drop an exported .profile on preview.exe, or run the following command from the folder containing the preview executable.

    preview.exe my-drive.profile 1 seagate-st3120a

The optional arguments are the curve index and the base rotary HDD voice. The program writes a 48 kHz mono preview WAV and CSV beside the profile. Repeating this command replaces those previews. The CSV separates the labeled speed reference, controller demand, simulated speed and simulated winding current. A ramp needs at least two points. Preview assumes zero and rated speed at opposite ends, interpolates to the first and last points if needed and caps ramps at 600 seconds. The spin-down preview is a controlled speed trajectory with a hidden pre-roll. It does not identify a passive brake.

Preview sends speed requests to the existing C DLL with a governor lead and feedback correction. It keeps motor integration, torque limits, faults and sound synthesis in the library. It can reduce the base effective inertia to accommodate the strongest 150 ms acceleration at 75% of peak torque, with a lower limit of half the original value or the supplied media inertia. This is a modeling assumption. It is not a measurement of current or inertia. Preview uses the selected ramp and compatible geometry fields only. Other labels and their acoustic metrics remain in the profile for a downstream drive model. No automatic registration in the 86Box preset list is performed.

## Reference audio

Supply your own WAV files. The [86Box reference assets](https://github.com/86Box/assets/tree/82de0b6c1e070e606c5ca2c486ece26/sounds/hdd/1992%20Seagate%20ST3120A) include independent ST3120A recordings. Calibrate each recording separately.

## Build and test

Use Windows with MSYS2 UCRT64, GCC, Qt 6 Widgets, CMake and Ninja. Run build-gui.ps1 from PowerShell. Use -QtRoot to specify an alternate UCRT64 prefix. To enable playback through the engine and build the optional preview utility, run these commands from tools/drive-labeler with UCRT64 on PATH.

    cmake -S ../../src/storage/physical -B engine -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build engine
    Copy-Item engine/drivedynamics.dll build/
    gcc -std=c11 -O2 -municode -static-libgcc -I../../src/storage/physical preview.c -Lengine -ldrivedynamics -o build/preview.exe
    gcc -std=c11 -O2 -Wall -Wextra model.c model_test.c -o engine/model-test.exe

Run model-test.exe from a scratch directory. It writes test-drive.labels and two test profiles, and checks synthetic ramps, interval scoping, point protection, masking, interpolation, invalid input and byte-identical regeneration.
