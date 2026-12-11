# UPIC

Draw sound. Each stroke you put on the page is a voice: height is pitch, left to right is time, pressure is loudness. Press play and the playhead sweeps across what you drew.

The idea comes from Iannis Xenakis's UPIC system (1977) and from the SonicSketch web app. UPIC is a native desktop instrument written in C++20 with JUCE 8. It runs as a standalone app and as VST3 and AU plugins.

<p align="center">
  <img src="docs/screenshots/hero.png" alt="UPIC with a page of strokes, the spectral filter and the envelope faders" width="100%">
</p>

## What it does

- **A blank page.** Pencil, straight line and select tools. Strokes can double back on themselves. A C or a spiral is stored as several strokes that sound together and move as one.
- **Pages play as a song.** Draw on page 1, page 2, page 3 and they play one after another. A page with nothing on it is skipped. You start with five pages, and `+` adds more, up to twelve. `song` plays the whole sequence. `page` plays only the page you are on.
- **Tempo and length.** BPM and bars per page. The grid follows the tempo. Both boxes take typed values: click, type `75`, press Enter.
- **Lots of ways to make a stroke sound.** Basic waveforms, a drawable wavetable, spectral and concrete engines, and sixteen timbres from an inverse-FFT synthesis engine modelled on the SonicSketch web app. See [Sound](#sound).
- **A spectral filter.** Lowpass, highpass, bandpass and notch with a draggable response graph, plus gate, tilt, smear, freeze, shift and comb. FFT size, window and overlap are all selectable.
- **Master effects.** Chorus, an eight-line feedback delay network reverb, a random stutter called chop, and slow pitch drift.
- **Recording.** One button records the master output to a 24-bit WAV or a 192 kbps MP3.
- **Plugin.** VST3 and AU. The strokes are written into the plugin state so a DAW project can store them (implemented, not yet tested in a host).

<p align="center">
  <img src="docs/screenshots/page2.png" alt="Page 2: falling cascades, with the other pages faintly visible" width="49%">
  <img src="docs/screenshots/page3.png" alt="Page 3: bursts and loops" width="49%">
</p>

## Using it

| Do this | To get this |
| --- | --- |
| Drag on the page | Draw a stroke |
| Hold Shift while dragging, or pick `line` | A straight glissando |
| `select`, then drag a stroke | Move it in time and pitch |
| `select`, then Delete | Remove the stroke (and the rest of a C or spiral) |
| Space | Play and stop |
| `1` to `9` | Switch page (pages 10 to 12 use the tabs) |
| `ghost` | Show the other pages faintly behind the one you are on |
| `snap` | Off, 12-TET or harmonic pitch snapping |
| `rec` | Start and stop a recording, saved to `~/Music/UPIC Recordings` |

The orange dot on a page tab shows which page is currently playing.

## Sound

Pick an engine from the `wave` menu in the oscillator well.

| Group | Engines |
| --- | --- |
| Sketch (inverse FFT) | SK SINE, SQUARE, PULSE, SAW, NOISE, TRI, MOOG, JUNO, DX7, VOX, EPIANO, PAD, SSAW, 303, CHOIR, CLAV |
| Basic | sine, triangle, saw, square, pulse 25, pulse 12 (band-limited) |
| Complex | organ, fold |
| Spectral | spectral (stretched partials that breathe), bell, fm, ring |
| Concrete | table (draw your own cycle), cloud (random grains), noise |

The Sketch engine writes each stroke's harmonics straight into FFT bins, adds a random phase to every frame and overlap-adds the result. Pitch snaps to the bin width and the phase scatter gives it a grainy, shimmering texture. `harm`, `roll` and `phase` set the number of extra harmonics, how quickly they fade, and how far the phase is scattered.

Envelope: attack, decay, sustain and release faders.

## Spectral filter

An STFT filter on the master output. It adds one transform length of delay while it is on.

| Mode | What it does |
| --- | --- |
| lowpass, highpass, bandpass, notch | Resonant 12 dB per octave filters. Drag the handle on the graph (left and right for cutoff, up and down for Q), or use the `cutoff` and `q` knobs. The scroll wheel changes Q. |
| gate | Removes bins that are quiet next to the loudest one in each frame. |
| tilt | Slopes the spectrum up or down around 1 kHz. |
| smear | Lets each bin ring on after the sound moves away. |
| freeze | At `amount` 50% and above, holds the current spectrum as a drone. |
| shift | Moves every bin up or down by a fixed amount. |
| comb | Cuts a regular pattern of bins, which sounds metallic. |

`fft` (512 to 4096), `win` (hann, hamming, blackman, sine, triangle, gauss, rect) and `over` (50, 75 or 87.5 percent) apply to both the filter and the Sketch engine. The small plot shows the window and, in orange, the sum of its overlapped copies. A flat orange line means the overlap adds up cleanly.

<p align="center">
  <img src="docs/screenshots/console.png" alt="The console: oscillator, spectral filter, envelopes and modulation" width="100%">
</p>

## Download

Builds are not checked into the repository. Build it yourself (below), or get a zip from the Actions tab or the Releases page once one is published.

On macOS the app is not notarized. The first time you open it, right-click `UPIC.app`, choose Open, then Open again.

## Build

You need CMake 3.22 or newer and a C++20 compiler. JUCE 8 is fetched automatically.

```sh
git clone https://github.com/aberketunca/upic-native.git
cd upic-native
cmake -S . -B build
cmake --build build --target UPICNative_Standalone -j8
open dist/UPIC/UPIC.app
```

On macOS the default build is a universal binary (Intel and Apple silicon) for macOS 10.15 and later. Every standalone build is also packaged as `dist/UPIC/UPIC.app` and `dist/UPIC.zip`.

Plugins:

```sh
cmake --build build --target UPICNative_VST3 UPICNative_AU -j8
```

The outputs are in `build/UPICNative_artefacts/Release/`. Copy them to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

The screenshots in this README are rendered by a small tool: `cmake --build build --target UPICScreens` and then run it with an output folder.

## Layout

```
Source/
  PluginProcessor.*      parameters, state, audio callback, command queue
  PluginEditor.*         main window layout and keys
  Recorder.*             WAV and MP3 recording on a background thread
  Model/ScoreDocument.*  pages, strokes, simplification, song layout
  DSP/                   voices, Sketch engine, STFT, spectral filter, chorus, reverb, chop
  UI/                    canvas, page bar, filter graph, faders, wavetable editor
third_party/shine/       MP3 encoder
tools/screenshot/        renders the README screenshots
```

The score is handed to the audio thread as an immutable snapshot, and commands go through a fixed-size lock-free queue, so the audio callback does not allocate or take locks.

## Status

Early. What has been checked and what has not:

- macOS standalone: built and used. The AU plugin passes Apple's `auval`.
- VST3: builds and is installed, but I have not loaded it in a DAW.
- Windows: the CMake project and a GitHub Actions workflow are set up, but I have not built or run it there. MP3 recording is macOS only for now.
- Not built yet: saving and loading project files outside a DAW, a different sound per page, offline faster-than-realtime rendering, a mobile layout.
- Playback is real time. A 2015 laptop may crackle with many strokes at once. A smaller FFT size helps.

## Credits and licenses

- [JUCE](https://juce.com) 8, used under its AGPLv3 option or a commercial license. If you distribute builds of this project, the AGPLv3 terms apply.
- [shine](https://github.com/toots/shine) MP3 encoder, LGPL 2. The license text is in `third_party/shine/COPYING`.
- Inspired by [SonicSketch](https://jeonghopark.de/sonicsketchjs/) and [SketchSynth-Simple](https://github.com/jeonghopark/SketchSynth-Simple) (MIT) by Jeongho Park. No code is copied from either project.
- The project has no license of its own yet.
