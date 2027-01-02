# Wauvio

A header-only C++17 audio engine: synthesis, a large instrument library, effects and mastering, MIDI and SoundFont playback, a procedural composer, a sound-effect designer and a Japanese singing-voice synthesiser. No dependencies to build or link.

**Documentation: [GitHub Pages](https://artdoesstuff.github.io/Wauvio-CPP/)**

## What's inside

| Module | Include | Purpose |
|---|---|---|
| Core | `wauvio.hpp` | Oscillators, envelopes, filters, FM and voices, sequencing, WAV export, playback |
| Music layer | `wauvio/ext.hpp` | Notes, arrangements, 940+ modeled instruments, sampling, 96 genre presets, `.winst` & `.wgp` preset formats |
| FX suite | `wauvio/fx.hpp` | EQ, dynamics, de-esser, transient shaper, saturation, tape and vinyl, reverb and shimmer, vocoder, mixer, loudness mastering (unified `fx::Effect` / `fx::Chain` with core FX) |
| MIDI | `wauvio/midi.hpp` | Load, restyle, render and write MIDI files, `.wmgp` MIDI genre presets |
| SoundFont | `wauvio/sf2.hpp` | Use `.sf2` files as instrument banks |
| Compose | `wauvio/compose.hpp` | Generate chords, melodies and full songs from a key, tempo and mood (`.wcp`), or around a tune you hum; edit the result as a `.wscore` |
| SFX | `wauvio/sfx.hpp` | Sound-effect engine with a 369-preset catalog, `.wsfx` recipes/presets and CLI |
| Score | `wauvio/score.hpp` | Compact `.wscore` text-score & pattern DSL (chords, strums, arpeggios, grooves, glides, Euclidean drums, inline Yune lyrics, FX & SFX, emoji sound effects) |
| Analysis | `wauvio/analyze.hpp` | Loudness, pitch, humming to notes, tempo and beats, chords and key |
| Streaming | `wauvio/stream.hpp` | Real-time playback engine and stem export |
| Vocal | `wauvio/vocal/v3.hpp` (recommended), `wauvio/vocal/v4.hpp` (optional) | Japanese singing and speech synthesis (Yune v3.11 formant + vocal elision, phrase shaping, fast-passage clarity, warmth & phrasing shortcuts; v1–v2 legacy; v4 optional hybrid spectral `.wvb`), kanji lyrics |
| Retune | `wauvio/retune.hpp`, `wauvio/retune/melovio.hpp` | Automated voice parameter tuning, trait-driven `.wvc`/`.mvc` voicebank seeding, log-frequency morphing, audio-guided fitting, closed-loop acoustic calibration & `wauvio_retune` CLI |
| Melovio | `wauvio/melovio.hpp` | Load, render, and export Melovio Studio `.mvp` projects and `.mvc` derived voicebanks |

## Checking a file

Exported audio carries a hidden watermark. [Verify audio](https://artdoesstuff.github.io/Wauvio-CPP/verify) checks a song or clip for it in your browser, without uploading anything.

## Quick start

```cpp
#include "wauvio/ext.hpp"
using namespace wauvio;

int main() {
    music::Arrangement arr;
    instruments::Trumpet trumpet;
    music::Melody tune = { {60, 0.5}, {64, 0.5}, music::rest(0.5), {72, 1.0} };
    arr.add(trumpet, tune);
    arr.limiter();
    render(arr, "out.wav");
}
```

```sh
g++ -std=c++17 -O2 -I/path/to/wauvio my_program.cpp -o my_program
```

## Requirements

- A C++17 compiler.
- Windows: link `winmm.lib` for playback.
- Linux: install FFmpeg for live playback (WAV rendering needs nothing).

## License

- **Wauvio engine source code:** GPL-3.0. See [LICENSE](LICENSE).
- **Voicebanks (all generations — `.wvc`, `.wvb`, `.mvc`, and all external voicebank files):** Licensed separately under a **proprietary End-User License Agreement**. See the [VOICEBANK EULA](VOICEBANK_EULA.md). **The repository's GPL-3.0 license does not apply to the voicebanks.**
