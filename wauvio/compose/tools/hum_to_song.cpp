// hum_to_song: hum a tune and get a whole song around it: chords, bass, drums and accompaniment.
// usage: hum_to_song hum.wav song.wav [--mood NAME] [--chords "C | Am | F:2 G:2 | C"] [--bpm N] [--beats 3|4] [--pickup N]
//                    [--key "A minor"] [--genre NAME] [--seed N] [--lyrics "text"|lyrics.txt] [--voice id|file.wvc]
//                    [--midi song.mid] [--wscore song.wscore] [--check]
//
//   Hum on "la la la" (or "da"), one syllable per note, alone and close to the microphone. Phone recordings
//   (.m4a, .mp3, ...) need ffmpeg; .wav does not.
//   --mood      bright (default), melancholic, epic, chill, energetic, jazzy, ambient or retro
//   --chords    use these chords. The tool prints the ones it chose in the same form: copy, change, run again.
//   --bpm       the speed you hummed at, if it was heard at half or double speed
//   --beats     beats per bar, --pickup beats before the first strong beat, if the bars came out wrong
//   --lyrics    Japanese lyrics: Yune sings the tune with your slides and dynamics. One line per breath; an empty
//               line starts the words for the next time the tune comes round.
//   --wscore    also write the song as text to edit; play it with wauvio_score. With --lyrics, Yune sings the same notes
//               and words there, but without the slides of your voice.
//   --check     only print the tune and the chords
#include "../../compose.hpp"
#include "../midi.hpp"
#include "../score.hpp"
#include "../../analyze.hpp"
#include "../../vocal/v3_fx.hpp"
#include "../../ext/files/converter.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

using namespace wauvio;
using namespace wauvio::compose;

static std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static fx::AudioData read_recording(const std::string& path) {
    if (lower(std::filesystem::path(path).extension().string()) == ".wav") return fx::read_wav(path);
    const std::string tmp = (std::filesystem::temp_directory_path() / ("hum_to_song_" + std::to_string(std::random_device{}()) + ".wav")).string();
    std::error_code ec;
    try {
        files::convert(path, tmp);
        fx::AudioData a = fx::read_wav(tmp);
        std::filesystem::remove(tmp, ec);
        return a;
    } catch (...) { std::filesystem::remove(tmp, ec); throw; }
}

static bool read_mood(const std::string& name, Mood& out) {
    static const std::pair<const char*, Mood> moods[] = {
        { "bright", Mood::Bright }, { "melancholic", Mood::Melancholic }, { "epic", Mood::Epic }, { "chill", Mood::Chill },
        { "energetic", Mood::Energetic }, { "jazzy", Mood::Jazzy }, { "ambient", Mood::Ambient }, { "retro", Mood::Retro } };
    for (const auto& m : moods) if (lower(name) == m.first) { out = m.second; return true; }
    return false;
}

/// Lyrics for each time the tune is sung, separated by empty lines.
static std::vector<std::string> verses(const std::string& text) {
    std::vector<std::string> out(1);
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (line.find_first_not_of(" \t\r") == std::string::npos) { if (!out.back().empty()) out.emplace_back(); }
        else out.back() += line + "\n";
    }
    if (out.size() > 1 && out.back().empty()) out.pop_back();
    return out;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s hum.wav song.wav [--mood NAME] [--chords \"C | Am | F:2 G:2 | C\"] [--bpm N] [--beats 3|4] [--pickup N] [--key \"A minor\"] [--genre NAME] [--seed N] [--lyrics \"text\"|lyrics.txt] [--voice id|file.wvc] [--midi song.mid] [--wscore song.wscore] [--check]\n", argv[0]);
        return 1;
    }
    try {
        const std::string in = argv[1], out = argv[2];
        std::string chords, genre, lyrics, voice = "yune", midi, wscore;
        bool check = false, sing = false;
        Mood mood = Mood::Bright;
        uint64_t seed = 42;
        TuneOptions opt;
        for (int i = 3; i < argc; ++i) {
            const std::string a = argv[i];
            if (a == "--check") { check = true; continue; }
            if (i + 1 >= argc) throw ComposeError("unknown or incomplete option '" + a + "'");
            const std::string v = argv[++i];
            if (a == "--mood") { if (!read_mood(v, mood)) throw ComposeError("unknown mood '" + v + "'"); }
            else if (a == "--chords") chords = v;
            else if (a == "--bpm") opt.bpm = std::atof(v.c_str());
            else if (a == "--beats") opt.beats_per_bar = std::atoi(v.c_str());
            else if (a == "--pickup") opt.pickup = std::atof(v.c_str());
            else if (a == "--key") {
                std::istringstream words(v);
                std::string root, scale = "major";
                words >> root >> scale;
                PitchClass pc; ScaleType st;
                if (!parse_pitch_class(root, pc) || !parse_scale_type(scale, st)) throw ComposeError("unknown key '" + v + "'");
                opt.key = Key(pc, st);
            }
            else if (a == "--genre") { if (!music::genre::find(v)) throw ComposeError("unknown genre '" + v + "'"); genre = v; }
            else if (a == "--seed") seed = std::strtoull(v.c_str(), nullptr, 10);
            else if (a == "--lyrics") { lyrics = v; sing = true; }
            else if (a == "--voice") voice = v;
            else if (a == "--midi") midi = v;
            else if (a == "--wscore") wscore = v;
            else throw ComposeError("unknown option '" + a + "'");
        }
        if (lyrics.size() > 4 && lyrics.compare(lyrics.size() - 4, 4, ".txt") == 0) {
            std::ifstream f(lyrics);
            if (!f) throw ComposeError("cannot open " + lyrics);
            std::ostringstream text; text << f.rdbuf(); lyrics = text.str();
        }

        const fx::AudioData recording = read_recording(in);
        const analyze::HumTake hum = analyze::transcribe_hum(recording.to_stereo(), recording.sample_rate);
        if (hum.notes.empty()) { std::fprintf(stderr, "no tune found in the recording\n"); return 2; }
        const HumTune tune = read_tune(hum, opt);

        Composer composer;
        composer.tune(tune).mood(mood).seed(seed).lead_plays_tune(!sing);
        if (!genre.empty()) composer.genre(genre);
        if (!chords.empty()) composer.chords(chords);
        ComposedSong song = composer.compose();

        std::printf("%s, %g bpm, %d/4, %d bars, %.3g beats of pickup\n", tune.key.name().c_str(), tune.bpm, tune.meter.beats_per_bar, tune.bars, tune.pickup_beats());
        for (size_t i = 0; i < tune.notes.size(); ++i) {
            const TuneNote& n = tune.notes[i];
            const double bar = std::floor(n.beat / tune.meter.beats_per_bar);
            if (i == 0 || n.phrase_start) std::printf("%s  bar %d beat %g: ", i ? "\n" : "", static_cast<int>(bar) + 1, n.beat - bar * tune.meter.beats_per_bar + 1.0);
            std::printf(" %s%d", pitch_class_name(n.midi), n.midi / 12 - 1);
        }
        std::printf("\nchords: %s\n", chords_to_text(song.config.progression, song.config.key, song.config.meter).c_str());
        if (check) return 0;

        const auto gain_for = [](const StereoBuffer& voice_audio) {     // where the lead would be
            return static_cast<float>(std::pow(10.0, (-17.0 - analyze::measure_audio(voice_audio).integrated_lufs) / 20.0));
        };
        ScoreVoice sung;
        if (sing) {
            using namespace wauvio::vocal::v3;
            VoiceProfile p; std::string err;
            if (!make_voice(voice, p, &err)) throw ComposeError("voice '" + voice + "': " + err);
            const std::vector<std::string> words = verses(lyrics);
            size_t round = 0;
            for (const ComposedSection& s : song.sections) {
                if (!s.spec.enable_melody || !s.spec.use_tune) continue;
                const double once = beats_to_seconds(tune.total_beats(), tune.bpm), lead_in = std::min(s.start_sec, beats_to_seconds(4.0, tune.bpm));
                for (double at = 0.0; at < s.duration_sec - 1e-6; at += once, ++round) {
                    const double begin = s.start_sec + at - lead_in;
                    Singer singer(p);
                    const analyze::HumTake take = on_beat(hum, tune, lead_in);
                    const HumFit fit = sing_hum(singer, take, words[std::min(round, words.size() - 1)]);
                    for (size_t i = 0; i < fit.lyrics.size(); ++i) {
                        score::NoteEvent n;
                        n.start_beat = (begin + take.notes[i].start_sec) * tune.bpm / 60.0;
                        n.duration_beats = tune.notes[i].beats;
                        n.midi_notes = { take.notes[i].midi + fit.transpose };
                        n.expression = tune.notes[i].level;
                        n.lyric = fit.lyrics[i];
                        sung.notes.push_back(n);
                    }
                    if (round < words.size()) for (const std::string& w : fit.warnings) std::fprintf(stderr, "warning: %s\n", w.c_str());
                    auto clip = std::make_shared<music::StaticAudioInstrument>(process_vocal(singer.render_stereo(), "pop"), "Voice");
                    const double length = static_cast<double>(clip->clip.size()) / global_config().sample_rate;
                    song.arrangement.add(clip, music::Melody{ music::Note(60, length) }, begin, gain_for(clip->clip));
                }
            }
        }
        song.save(out);
        std::printf("wrote %s\n", out.c_str());
        if (!wscore.empty()) {
            ScoreExportOptions so;
            so.title = std::filesystem::path(out).stem().string();
            if (sing) {
                sung.voice = voice;
                score::Score alone;
                alone.tempo = tune.bpm;
                score::TrackDef line;
                line.kind = score::TrackKind::Vocal;
                line.source = sung.voice;
                line.vocal_chain = sung.chain;
                line.events = sung.notes;
                sung.gain = gain_for(score::render_detail::render_vocal_track(line, alone, global_config().sample_rate));
                so.voices = { sung };
                so.left_out = { "the slides of your voice and its loud and soft inside a note; Yune sings the same notes and words" };
            }
            // the song without the recorded voice, which the score sings itself
            save_wscore(composer.compose(), wscore, so);
            std::printf("wrote %s\n", wscore.c_str());
        }
        if (!midi.empty()) { save_midi(composer.lead_plays_tune(true).compose(), midi); std::printf("wrote %s\n", midi.c_str()); }
    } catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
    return 0;
}
