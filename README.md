# sq10

**by byte**: a three-channel, 12-step analog-style step sequencer plugin (VST3, Windows) inspired by the Korg SQ-10, with a hands-on hardware-style panel and patchable step-to-reset cables.

![sq10 panel](docs/panel.png)

- **Channel A** plays **pitch** (MIDI notes) with a scale quantiser.
- **Channels B and C** send **MIDI CC**, and you can pick any CC number for each.
- Works as a MIDI generator: put it on an instrument track and route its MIDI out to your synth. A small built-in "preview voice" lets you hear it with no routing.

> *sq10* is an independent emulation and is not affiliated with Korg.

## Download

Every push to `main` builds the plugin on GitHub Actions:

1. Open the **Actions** tab, pick the latest **Build** run, and download **sq10-windows-x64**.
2. Copy `sq10.vst3` to `C:\Program Files\Common Files\VST3\`.
3. Rescan plugins in your DAW. `sq10.exe` is a standalone version.

Pushing a tag such as `v1.2.0` also attaches `sq10-windows-x64.zip` to a GitHub Release.

## Panel

| Section | Controls |
|---|---|
| **CLOCK** | Big TEMPO dial, HOST SYNC, **A / B / C RATE** (one clock per lane), Mode, Direction, RUN / STEP / RESET |
| **SEQUENCER** | 12 columns x 3 knobs (A, B, C) with LCD readouts, step pads (**ON** plays, **REST** sends CCs with no note, **SKIP** removes the step), and a **TRIG** jack per step plus **RESET IN** |
| **CHANNELS** | A: Root, Range (1-5 oct), Portamento. B / C: CC number (LCD + `<` `>`, or click the LCD for a full CC menu), Glide, Min, Max, lane ON |
| **OUTPUT** | Duty (gate length), Swing, Velocity, Last Step, MIDI channel, Key Transpose |
| **SCALE** | Pads: Root -/+, Octave -/+, Range -/+, 11 quantiser scales, Random A |
| **VOICE** | Preview mono synth: Cutoff, Emphasis, Contour, Decay, Volume, Saw/Square. It follows CC74 (cutoff), CC71 (emphasis), CC7 and portamento, so lanes B and C can drive it |
| **MONITOR** | Step position, note and gate, patch status, clock/gate lights, Unplug |
| **Bottom bar** | Pattern browser (`<` name `>`, click the name for a list), RANDOM, SAVE / LOAD (`.sq10` files), INIT |

Double-click any knob to reset it. While you drag a knob, a bubble shows the note or CC value it outputs. The window can be resized from the corner.

### Independent lane rates

Each lane has its own RATE knob: 1/1, 1/2, 1/4D, 1/2T, 1/4, 1/8D, 1/4T, 1/8, 1/16D, 1/8T, 1/16, 1/16T and 1/32 (D = dotted, T = triplet). The current rate also shows under each lane letter in the sequencer.

- When a lane's rate matches lane A's, it locks to lane A's steps, so the three knobs in a column play together, as on the original (Random direction included).
- With different rates, each lane runs its own playhead over its 12 knobs, and its LCD strip highlights its own position. For example, pitch on 1/16, a cutoff sweep on 1/8T and resonance on 1/4 drift against each other and realign at the bar line.
- All lanes restart together on transport start, a host loop, or RESET. STEP (and MIDI notes in MAN modes) advance every lane by one step.
- Swing applies to each lane on its own grid. Duty sets the gate length as a fraction of lane A's step.
- In 24-step modes, lane B is part of the pitch sequence, so it runs at lane A's rate and B RATE is disabled.
- The factory patterns *poly drift* and *triplet pulse* show this off.

### Patch cables: shorter sequences

Like on the SQ-10, every step has a **TRIG** output. Drag a cable from a step's TRIG jack into **RESET IN**, and the sequence restarts after that step. For example, TRIG 5 → RESET IN plays 1-2-3-4-5, 1-2-3-4-5...

- Drag either end of a cable to re-patch it; drop it on empty panel, double-click a jack, or press **UNPLUG CABLE** to remove it.
- The step's trigger fires even when the step is set to REST, but not when it is SKIP (like the hardware).
- In reverse direction, the sequence jumps back to step 12. In ONCE modes, the patched step ends the run.
- In 24-step modes, the jack fires on that column in either half. Patching TRIG 4 therefore loops A1-A4.
- With independent lane rates, the cable shortens every lane to that step, and each lane loops at its own rate. The TRIG jack LEDs follow lane A.
- The patch is a normal parameter (*Reset Patch*), so it is saved with your project and can be automated.

### Modes (6-position, as on the original)

| Mode | Behaviour |
|---|---|
| `12 CONT` | Three parallel 12-step lanes, loops |
| `12 ONCE` | Plays the pattern once, then stops (press RESET or restart the transport) |
| `12 MAN`  | Advances only on STEP or on an incoming MIDI note (great for triggering from a keyboard or drum track) |
| `24 CONT` / `24 ONCE` / `24 MAN` | Lane A and lane B are chained into one 24-step **pitch** sequence; lane C stays as a CC lane |

**Direction:** Forward, Reverse, Pendulum, Random. **Last Step** shortens the sequence (in 24 modes it applies to each half).

### Portamento

On the hardware, portamento smooths the CV between steps. Here, when Portamento is above 0, sq10 sends CC5 (portamento time) and CC65 (portamento on), and plays notes legato so a mono synth glides between them. The preview voice glides too. CC lanes have their own **Glide** to sweep smoothly from one step's value to the next.

### Key Transpose

With KEY TRANS on, incoming MIDI notes transpose the sequence relative to C3 (MIDI 60). Without it, incoming MIDI passes through unchanged (except in MAN modes, where notes advance the sequencer).

## Host notes

sq10 is a VST3 **instrument with MIDI output**. In Sync = HOST it follows the DAW tempo and starts at step 1 whenever the transport starts or loops. Without a host transport (e.g. the standalone app) it runs on its own clock.

- **Reaper:** add sq10 to a track, then send that track's MIDI to the synth track (Routing → MIDI send).
- **Bitwig:** add sq10, then a Note Receiver on the synth track (or place the synth after sq10 in the chain).
- **Cubase:** set the synth track's MIDI input to *sq10 MIDI Out*.
- **FL Studio:** set sq10's MIDI output port, then set the same port on the target plugin.
- **Ableton Live:** Live doesn't route MIDI out of VST3 plugins. Use the built-in preview voice, or a host that routes plugin MIDI.

## Building from source

Requirements: CMake 3.22+, Visual Studio 2022 or newer (C++ workload), and Git. JUCE 8 is downloaded automatically.

```bat
cmake -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
```

The plugin ends up in `build\sq10_artefacts\Release\VST3\sq10.vst3`. To use a local JUCE checkout, pass `-DSQ10_JUCE_DIR=C:\path\to\JUCE`.

`-DSQ10_BUILD_SMOKETEST=ON` builds `sq10_smoketest`, a headless check that runs the processor against a fake host clock and writes an editor snapshot (`sq10_smoketest out.png`).

### Source layout

| File | Purpose |
|---|---|
| `Source/Sequencer.h` | Engine: modes, direction, skip/rest, quantiser, gate, CC glide |
| `Source/Parameters.h` | All automatable parameters |
| `Source/PluginProcessor.*` | Host/internal clock, swing, MIDI in/out, state |
| `Source/PreviewVoice.h` | Mono saw/square + resonant low-pass preview synth |
| `Source/ByteLookAndFeel.h`, `Source/Components.h` | Knobs, bar buttons, LCDs, pads, patch jacks and cables |
| `Source/Patterns.h` | Factory patterns, randomiser |
| `Source/PluginEditor.*` | Panel layout, cable dragging, pattern browser |
| `tests/EngineTests.cpp` | Engine unit tests |

## License

sq10 is built on [JUCE](https://juce.com), which is dual-licensed under AGPLv3 and a commercial license. If you distribute sq10 binaries, either release the source under AGPLv3 or get a JUCE license. VST is a trademark of Steinberg Media Technologies GmbH.
