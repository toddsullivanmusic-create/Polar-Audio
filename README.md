# Polar Audio — four Logic Pro plugins

| | Plugin | Type | What it is |
|---|---|---|---|
| 🔵 | **AURA** | Audio Unit effect | Algorithmic reverb: 8-line modulated FDN, 4 colour circuits (Modern / Vintage / Dark / Plate), shimmer, freeze, ducking, width |
| 🟠 | **GLOW** | Audio Unit effect | 4× oversampled saturation: Tube / Tape / Transformer / Crunch circuits, 3-band Focus, Dynamics, tilt Tone, auto-gain |
| 🟢 | **McGEE** | Audio Unit instrument | Lo-fi analog polysynth built for the "underwater" Mk.gee-style texture: 3 alias-free oscillators (+ FM Keys), transistor-ladder filter with drive, 16 voices, unison Fat, then a Texture stage — cassette **Wobble** (wow & flutter), **Lo-fi** (12-bit / sample-rate crunch, muffle, tape saturation, hiss), **Haze** chorus, dirty gated **Room**, modulated tape delay. Sustain pedal + pitch bend. |
| 🌈 | **PRISM** | Audio Unit effect | Four-module multi-effect pedal: **Color** (Warm, Fuzz, Crush, Fold, Sweep, Squash) → **Motion** (Chorus, Vibrato, Phaser, Tremolo, Flanger, Detune) → **Space** (Echo, Ping, Reverse, Shimmer, Multi, Grain) → **Air** (Hall, Plate, Bloom, Spring, Cassette, Glitch). Reorderable chain, XY pad with tempo-synced gesture recorder, scene A/B morph, Dice with module locks, Freeze, ducking, trails, tempo sync. 2× linear-phase oversampled drive, Hermite-interpolated delays, click-free type crossfades. White pedal-style UI. |
| 🧭 | **NAVIG8** | Audio Unit instrument | Bowed guitar-synth engine. A continuously-bowed waveguide string (saw + rosin noise into a tuned, damped delay loop) blended with a detuned analog layer and band-limited digital waves (Glass, Choir, Organ, Air, Brass, Vox). Guitar-synth behaviour: every note scoops up into pitch and every voice drifts. Phaser → chorus → cassette tape → delay → space. 48 original presets. Radar display: bearing = pitch class, range = octave. 100 % synthesised, no samples. |
| 🔒 | **TRIMADAPT** | Audio Unit effect | Input gain compensation for live-stream / broadcast mixes. Insert first on every input: each instance measures the raw input (gated LUFS for sustained sources, typical hit peak for drums and click), compares it with the shared template, and trims it into the window. Learn & Hold, Auto Ride or Manual. Every instance in the project is linked: the SESSION dashboard shows every input, with Learn All, Set All Modes and a Gain Sheet CSV of preamp changes for the board. Auto-Learn, Lock Trims for the service, Raw/Locked compare and a clip alert. Roles are auto-detected from Logic track names. |
| 🟣 | **SANCTUARY** | Audio Unit instrument | Live worship pad engine: generated pads in any key, major/minor, 5 styles, seamless key crossfade, MIDI key switching, mod-wheel swell, one-tap fade, bar-synced motion, AURA reverb built in |

All four share one design system (`Shared/UI`): dark-glass panels, glowing rotary arcs, iOS-style switches, a reactive particle/aurora backdrop, factory + user presets, A/B, resizable windows with locked aspect ratio.

Market reasoning: [`Marketing/MARKET_ANALYSIS.md`](Marketing/MARKET_ANALYSIS.md). Launch plan: [`Marketing/MARKETING.md`](Marketing/MARKETING.md).

## Install in Logic Pro (no build needed)

Every push to `main` builds the Audio Units on a macOS runner, runs Apple's `auval` on them, and publishes the result as the
**"latest"** release: <https://github.com/toddsullivanmusic-create/polar-audio/releases/tag/latest>

1. Download `PolarAudio-macOS.zip` from that page and unzip it.
2. Run the installer. On macOS Sequoia (15+) Gatekeeper blocks downloaded scripts, so open Terminal and paste:
   ```bash
   cd "$(ls -d ~/Downloads/PolarAudio-macOS*/ | head -1)" && xattr -cr . && bash "Install Polar Plugins.command"
   ```
   (Alternative: *System Settings → Privacy & Security → Security → Open Anyway*.) On older macOS, just double-click **Install Polar Plugins.command**.
3. Open Logic Pro. Effects: *Audio Units → Polar Audio → AURA / GLOW / PRISM / TRIMADAPT*. Instruments: *AU Instruments → Polar Audio → McGEE / SANCTUARY / NAVIG8*.

Details and troubleshooting in `Installer/INSTALL.txt`. Versioned releases are published for `v*` tags.

## Build for Logic Pro yourself (macOS)

Logic loads **Audio Units**. AU can only be compiled on macOS with Xcode; this repo is set up so that is a three-command job.

```bash
# prerequisites: Xcode 15+, CMake 3.22+ (brew install cmake)
# JUCE is fetched automatically by CMake (or put a checkout at ../JUCE to reuse one)
cmake -B build -G Xcode -DPOLAR_BUILD_TESTS=OFF
cmake --build build --config Release
```

`COPY_PLUGIN_AFTER_BUILD` is on, so each AU is installed to `~/Library/Audio/Plug-Ins/Components/` automatically. Then:

```bash
auval -a | grep Polr          # all four should validate
killall -9 AudioComponentRegistrar  # if Logic doesn't see them, reset the AU cache and relaunch Logic
```

In Logic: effects live under **Audio Units → Polar Audio**, instruments under **AU Instruments → Polar Audio**. Universal binaries (arm64 + x86_64), macOS 11+.

For distribution to customers: codesign with a Developer ID, notarize, and ship a `.pkg`. (`HARDENED_RUNTIME_ENABLED` is already set in CMake.)

## Build on Linux / Windows (VST3 + Standalone)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Verify the engines (headless)

```bash
cmake --build build --target TestAura TestGlow TestMcGee TestSanctuary
for t in TestAura TestGlow TestMcGee TestSanctuary; do ./build/Tests/${t}_artefacts/Release/$t build/renders; done
```

Each test instantiates the processor, walks every factory preset, renders 6 s through the real `processBlock`, checks for NaN/inf/silence/overs, and writes a `.wav` of preset 0 to `build/renders/`.

## Layout

```
Shared/UI        Theme, LookAndFeel, Knob/Choice/Toggle/Panel/Header/Meter/Backdrop, PresetManager, A/B
Shared/DSP       delay lines, allpass, one-pole, smoothers, fast tanh, DC blocker
Plugins/Aura     ReverbEngine.h (FDN core), processor, editor
Plugins/Glow     SaturationEngine.h, processor, editor
Plugins/McGee    SynthEngine.h (oscillators, ladder, voices, FX), processor, editor
Plugins/Sanctuary PadEngine.h (pad voices, crossfade, motion, AURA reverb), processor, editor
Tests            headless engine verification
Marketing        market analysis + go-to-market
Docs/screenshots GUI captures
```

## SANCTUARY — how it's played live

- Tap a key on the wheel, or play **C1–B1** (major) / **C2–B2** (minor) on any MIDI keyboard; the pad crossfades into the new key over *Transition* seconds without a gap.
- **C3** toggles play/stop, **D3** fades out over *Fade* seconds. **Mod wheel** = Swell. **Program change 0–23** = key/mode (for Planning Center / set-list controllers).
- *Motion* moves the filter in time with Logic's tempo over 1–16 bars. *Air* adds the shimmer layer, *Depth* the sub, *Colour* the 3rd.
- Put it on a software-instrument track, arm it, press Play once — it runs for the whole service.

## PRISM — how it plays

- **Four modules, 24 effects.** Each module has a type selector, a big **Amount** knob, **Tweak**, **Tone** and **Mix** (labels change with the effect), and a footswitch. Bypassed delays and reverbs keep ringing out (trails).
- **Reorder the chain** with the ‹ › arrows on each module (all 24 orders; automatable as *Chain Order*).
- **XY pad**: X pushes every module's Tweak, Y pushes every Amount (scaled by *Pad Depth*). Hit **REC** and move the puck: one loop (1–8 bars, locked to Logic's transport) is captured and plays back. Double-click the pad to recentre.
- **Scenes**: dial a sound → **Set A**, dial another → **Set B**, then sweep the morph slider (automatable) between them.
- **Dice** randomises every module that isn't **LOCK**ed; **Undo** takes it back.
- **Freeze** holds the Space and Air tails indefinitely. **Duck** pushes delays and reverbs down while you play. **Tempo sync** snaps delay times to note values.
- **Glitch** (Air) is a beat-repeater locked to the host grid: Chance, Slice length, and a pitch-falling Tape-stop amount.

## NAVIG8 — how it plays

- **SOURCE**: blend **Bow** (the bowed string), **Analog** (detuned saws + sub) and **Digital** (pick a wave). **Spread** detunes the analog layer; **Mono** + **Glide** turn it into a lead.
- **BOW**: **Bow Attack** is the bow stroke (swell time). **Pressure** pushes more rosin and brightness into the string. **Drift** lets each voice wander off pitch on its own. **Scoop** is the guitar-synth pitch catch at the start of each note.
- **TONE / FX**: filter with envelope, then phaser → chorus → tape → delay (dotted 1/8, host-synced) → space.
- Sustain pedal and pitch bend (±2 st) are supported. A demo render is in `Docs/audio/NAVIG8_demo_NightFerry.wav`.
- Fonts used in PRISM and NAVIG8 are SIL Open Font License (see `Plugins/Prism/Fonts`).

## TRIMADAPT — weekly setup

![TrimAdapt channel view](Docs/screenshots/TrimAdapt-Channel-Light.png)
![TrimAdapt session dashboard](Docs/screenshots/TrimAdapt-Session-Dark.png)

1. In your broadcast template project, insert **TrimAdapt as the first plugin on every input** (inserts are pre-fader, so it hears the input exactly as gained on the board). Leave Role on **Auto**: it reads the Logic track name ("Kick In", "Snr Top", "LV1", "EG L", "ProPres", "MD TB"...) and picks the block.
2. Open any instance → **Template** to set targets once for your team: per block, the target (LUFS or hit-peak dBFS), the window (± dB where nothing is changed), max trim, and learn time. Save it as a `.trimadapt` file; it's also stored in the project.
3. Each week at soundcheck, either press **Session → Learn All** while the band plays, or turn on **Auto-Learn** in the sidebar before the band starts: each input then learns on its own the moment its source plays. Every input listens for its learn time, then locks a trim: 0 dB if the board is already inside the window, otherwise exactly what's needed (capped at max trim, flagged OUT OF RANGE beyond that).
4. **Export...** writes `~/Documents/Polar Audio/TRIMADAPT/Gain Sheets/GainSheet_<date>.csv`, which lists the preamps to raise or lower and by how much.
5. Before the service, turn on **Lock Trims**. Every gain is frozen, and no learn, ride, mode or template change can move it until you unlock.

Other tools:

- **Compare (Locked / Raw)**: an A/B switch that plays the input as gained on the board or after TrimAdapt.
- **Clip alert**: a red CLIP badge appears on any input whose preamp hit 0 dBFS in the last 5 seconds. Lower that preamp at the board, because TrimAdapt sits after the converter and can't undo clipping.
- **Auto Ride** mode keeps listening and gently re-trims (≤ 1.5 dB/s), and only when an input leaves its window. It freezes during silence.
- The **Session** dashboard filters by Vocals / Instruments / Drums / Playback / Comms. Right-click a row to learn, arm, reset, or change role or mode for that input.
- Light and dark appearance follow macOS, or you can pick one in the sidebar.

Measurement: gated loudness per ITU-R BS.1770 (K-weighting, 400 ms blocks, −60 LUFS absolute and −10 LU relative gates) for sustained sources; for drums and click, the median of real hits within 12 dB of the loudest, which rejects bleed and ghost notes. Verified by `Tests/TrimAdaptTest.cpp`.

If you installed the earlier **GainLock** build, the installer removes it. TrimAdapt keeps the same plugin ID, so existing projects open with TrimAdapt in place.
