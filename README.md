<p align="center"><img src="docs/icon.png" width="160" alt="Kordex icon"></p>
<p align="center"><img src="docs/livearea.png" width="640" alt="Kordex"></p>

<h1 align="center">Kordex</h1>
<p align="center">
  <a href="https://github.com/Scouted444/kordex/actions/workflows/build.yml"><img src="https://github.com/Scouted444/kordex/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="https://github.com/Scouted444/kordex/releases/latest"><img src="https://img.shields.io/github/v/release/Scouted444/kordex?label=download&color=ff8a2a&logo=github" alt="Download"></a>
  <img src="https://img.shields.io/badge/platform-PS%20Vita-2f3540" alt="PS Vita">
  <img src="https://img.shields.io/badge/themes-12-8a5cf6" alt="12 themes">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-9a6cbc" alt="MIT"></a>
</p>
<p align="center"><b>A full pattern-based music studio for the PlayStation Vita</b> — the big sibling of <a href="https://github.com/Scouted444/FLDS">FL DS</a>.<br>
Channel rack, piano roll, playlist, a 16-track mixer, 7 instruments, 9 effects and 12 themes.</p>

<p align="center"><img src="docs/playlist.png" width="720"></p>

## Try it in your browser (or on iPhone)

**[▶ scouted444.github.io/kordex](https://scouted444.github.io/kordex/)** runs the same app, compiled to WebAssembly.
On iPhone, open it in Safari, turn your phone sideways and tap **Start**. For full screen, tap Share → **Add to Home Screen**.
Turn off silent mode to hear it. Songs save in the browser, and **Export WAV** downloads the file.

## Install on Vita

1. Download **`kordex.vpk`** from the [latest release](https://github.com/Scouted444/kordex/releases/latest).
2. Copy it to your Vita and install it with **VitaShell** (needs HENkaku / Ensō).
3. Open **Kordex** from the LiveArea. The *Neon Drive* demo loads on first launch. Press **START** to play it.

Your stuff is saved in `ux0:data/kordex/`:

| Folder | What goes there |
|:--|:--|
| `projects/` | Your songs (`.kdx`), plus `autosave.kdx` (saved every 2 minutes) |
| `exports/` | Songs rendered to `.wav` (File → Export WAV) |
| `samples/` | Drop your own `.wav` files here and they show up under **Your samples** |
| `plugins/` | FL DS `.fdp` plugins, including ones from the [Plugin Maker](https://scouted444.github.io/FLDS/#maker) |

## Features

**Workflow**
- **Channel rack**: step sequencer with 1/2/4/8 bars, 4 pages, swing, mini piano-roll previews, per-channel mute, pan, volume and mixer routing. Long-press for clone, rename, colour, delete and more.
- **Piano roll**: draw, paint, erase and select tools, snap, chord stamping, scale highlighting, a velocity lane, ghost notes, quantize, transpose and live recording.
- **Playlist**: 16 tracks of pattern clips you can draw, move, resize and erase, with a loop region. Switch between pattern and song mode.
- **Mixer**: 16 inserts plus master, each with 4 effect slots, meters, faders, pan, mute and solo.
- Undo and redo (40 steps), autosave, save as, open, new, and **WAV export**.
- Tap tempo, a metronome, a scope, a CPU meter and an on-screen keyboard for naming things.

**Instruments (all original)**

| | |
|:--|:--|
| **Sampler** | 24 built-in drum and FX sounds plus your own WAVs |
| **Elixir** | Wavetable synth with 6 tables, 16 frames each, a 3D table view, a hand-drawn custom wave, unison and an LFO |
| **Trio** | 3-oscillator analog-style synth |
| **Ferrum** | 2-operator FM, for bells, keys and basses |
| **Twang** | Plucked-string physical model |
| **Thump** | Drum synth |
| **Chip** | 8-bit chiptune voice with arpeggio chords, vibrato and pitch sweep |

Over 60 presets in total. **FL DS `.fdp` plugins import and export both ways.**

**Effects:** Reverb, Delay (tempo-synced, ping-pong), Chorus, Phaser, Drive, Bitcrush, 3-band EQ, Compressor and Filter (with LFO), each with a visual editor.

**Demos:** *Neon Drive* (synthwave, [listen](docs/neon_drive.mp3)), *Lo-Fi Sunday* (lo-fi hip-hop) and *Arcade Rush* (chiptune).

## Themes

Graphite · Midnight · Neon Arcade · Pocket DS · Paper · Vaporwave · Forest · Ocean · Amber CRT · Green Screen · Bubblegum · High Contrast. Change the theme in **Options → Settings**.

<p align="center"><img src="docs/themes.png" width="900"></p>

## Controls

Everything works by touch. The buttons are shortcuts.

| Button | Action |
|:--|:--|
| START | Play / stop |
| SELECT | Pattern / song mode |
| L / R | Previous / next view |
| △ | Show / hide the browser |
| □ | Undo (L + □ = redo) |
| ○ | Close menu or dialog |
| Left stick | Scroll |
| Right stick | Zoom |
| Long-press | Context menu |
| Double-tap | Reset a knob, delete a note or clip, open an item |

## Screens

| Channel rack | Piano roll |
|:--:|:--:|
| <img src="docs/channel_rack.png"> | <img src="docs/piano_roll.png"> |
| **Mixer** | **Elixir wavetable synth** |
| <img src="docs/mixer.png"> | <img src="docs/elixir.png"> |
| **Delay editor** | **Settings** |
| <img src="docs/fx_delay.png"> | <img src="docs/settings.png"> |

## Building

```sh
# Vita (VitaSDK)
cmake -B build && cmake --build build      # with $VITASDK set
# -> build/kordex.vpk (or: docker run --rm -v "$PWD":/src -w /src vitasdk/vitasdk bash -c "cmake -B build && cmake --build build")

# PC (Linux/macOS, SDL2) for quick testing. Keyboard: arrows, Z = ✕, X = ○, A = □, S = △, Q/W = L/R, Space = START, Tab = SELECT
cmake -B build-pc -DPC_BUILD=ON && cmake --build build-pc && ./build-pc/kordex
```

The UI font is [Inter](https://rsms.me/inter/) (SIL Open Font License, see `fonts/OFL.txt`). Kordex is an independent project and isn't affiliated with Image-Line or FL Studio.
