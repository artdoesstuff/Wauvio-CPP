#pragma once
// Yune 3.11: more realistic phrasing and voice. Off by default, and off means exactly the 3.10 sound.
// Singer::realism() turns it on as it was tuned by ear; pass your own Realism to change or leave out single parts.
// They belong to a whole Singer (Singer::realism), not to notes, so they add nothing to Style, .wvc files or saved projects.

namespace wauvio {
    namespace vocal {
        namespace v3 {

            struct Realism {
                // voice source and tract (0..1 each)
                float noise_bands    = 0.f;   // breath noise in the voice above 2.5 / 5 / 9 kHz, more of it higher up and in softer voices, strongest while the folds are open
                float phase_scatter  = 0.f;   // the part above ~2.5 kHz lands a little early or late in every cycle
                float breath_tract   = 0.f;   // breath noise goes through F2..F6 like the voice does, instead of partly around them
                float piriform       = 0.f;   // the dip near 4.7 kHz that the hollows beside the larynx cause
                float open_damping   = 0.f;   // F1 is damped while the folds are open
                // phrasing and articulation (0..1 each)
                float exhale         = 0.f;   // the last note before a rest runs out into breath
                float inhale         = 0.f;   // a breath, coloured by the coming vowel, before a phrase
                float vib_formant    = 0.f;   // vibrato also moves the formants and the voice quality a little
                float tap            = 0.f;   // r: firmer at the start of a phrase, lighter between vowels
                float sibilant_glide = 0.f;   // s / sh sink towards a following u or o
                float burst_click    = 0.f;   // a 1.5 ms broadband click at the release of k t p ch ts

                /// The tuned set.
                static Realism tuned() {
                    Realism r;
                    r.noise_bands = 1.f; r.phase_scatter = 0.8f; r.breath_tract = 0.5f; r.piriform = 0.6f; r.open_damping = 0.6f;
                    r.exhale = r.inhale = r.vib_formant = r.tap = r.sibilant_glide = r.burst_click = 1.f;
                    return r;
                }
            };

        }
    }
}
