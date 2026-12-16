# sq10

**by byte**: a three-channel, 12-step analog-style step sequencer plugin (VST3, Windows) inspired by the Korg SQ-10, with a vintage Moog-style panel.

![sq10 panel](docs/panel.png)

- **Channel A** plays **pitch** (MIDI notes) with a scale quantiser.
- **Channels B and C** send **MIDI CC**, and you can pick any CC number for each.
- Works as a MIDI generator: put it on an instrument track and route its MIDI out to your synth. A small built-in "preview voice" lets you hear it with no routing.

> *sq10* is an independent emulation and is not affiliated with Korg or Moog.

## Download

Every push to `main` builds the plugin on GitHub Actions:

1. Open the **Actions** tab, pick the latest **Build** run, and download **sq10-windows-x64**.
2. Copy `sq10.vst3` to `C:\Program Files\Common Files\VST3\`.
3. Rescan plugins in your DAW. `sq10.exe` is a standalone version.

Pushing a tag such as `v1.0.0` also attaches `sq10-windows-x64.zip` to a GitHub Release.

## Panel

| Section | Controls |
|---|---|
| **CLOCK** | Tempo (30–300 BPM), Rate (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32), Sync rocker (HOST / INT), Mode, Direction, RUN / STEP / RESET |
| **SEQUENCER** | 12 columns × 3 knobs (A, B, C), a step LED, and a 3-way bat switch per step: **ON** plays the step, **REST** sends its CCs but no note, **SKIP** removes the step from the sequence |
| **CHANNELS** | A: Root, Range (1–5 oct), Portamento, Quantize scale. B / C: CC number, ON/OFF, Glide, live output value |
| **OUTPUT** | Faders: Duty (gate length), Swing, Velocity, B min/max, C min/max (scales the knob range to a CC range) |
| **MIDI** | Output channel, Last Step (1–12), Key Transpose, current transpose |
| **VOICE** | Preview mono synth: on/off, saw/square, Cutoff, Emphasis, Contour, Decay, Volume. It follows CC74 (cutoff), CC71 (emphasis), CC7 and portamento, so lanes B and C can drive it |
| **PATCH** | Jacks with activity LEDs: clock, reset, gate and A/B/C outputs |

Double-click any knob or fader to reset it. Hover a knob while dragging to see the note or CC value it outputs.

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
| `Source/MoogLookAndFeel.h`, `Source/Components.h` | Knobs, faders, rockers, bat switches, jacks, LEDs |
| `Source/PluginEditor.*` | Panel layout (scalable; drag the corner) |
| `tests/EngineTests.cpp` | Engine unit tests |

## License

sq10 is built on [JUCE](https://juce.com), which is dual-licensed under AGPLv3 and a commercial license. If you distribute sq10 binaries, either release the source under AGPLv3 or get a JUCE license. VST is a trademark of Steinberg Media Technologies GmbH.
