// Humming: a recording becomes notes (analyze/humming.hpp), and Yune sings lyrics on them (yune-v3/hum.hpp).
#include "check.hpp"
#include "wauvio/analyze.hpp"
#include "wauvio/vocal/v4.hpp"

#include <random>

using namespace wauvio;
using namespace wauvio::vocal;
using analyze::HumTake;

namespace {
    struct Hummed { double start, length, midi; double vibrato = 0.0; double level = 1.0; };

    /// A buzzy "la la la": a dip before every note, glides of 40 ms, a little room noise.
    Buffer hum(const std::vector<Hummed>& notes, double seconds, int sr, double detune = 0.0, float gain = 0.2f) {
        Buffer out(static_cast<size_t>(seconds * sr));
        std::mt19937 rng(7);
        std::normal_distribution<float> noise(0.0f, 0.002f);
        double phase = 0.0;
        size_t k = 0;
        for (size_t i = 0; i < out.size(); ++i) {
            const double t = static_cast<double>(i) / sr;
            while (k + 1 < notes.size() && t >= notes[k + 1].start - 0.03) ++k;
            const Hummed& n = notes[k];
            double m = n.midi + detune;
            if (k > 0 && n.start - notes[k - 1].start - notes[k - 1].length < 0.05)
                m += (notes[k - 1].midi - n.midi) * std::clamp(1.0 - (t - n.start + 0.03) / 0.04, 0.0, 1.0);
            if (t > n.start + 0.2) m += n.vibrato * std::sin(TWO_PI * 5.5 * (t - n.start));
            const double hz = 440.0 * std::pow(2.0, (m - 69.0) / 12.0);
            phase += hz / sr;
            double s = 0.0;
            for (int h = 1; h <= 12 && h * hz < 0.45 * sr; ++h) s += std::sin(TWO_PI * h * phase) / (h * h);
            const double since = t - n.start, left = n.start + n.length - t;
            double a = n.level;
            if (left < 0.0) a = 0.0;
            else {
                if (since < 0.0) a *= k > 0 && notes[k - 1].start + notes[k - 1].length > n.start - 0.05 ? 0.3 : 0.0;
                else if (since < 0.02) a *= 0.3 + 0.7 * since / 0.02;
                if (left < 0.03) a *= left / 0.03;
            }
            out[i] = gain * (static_cast<float>(a * s) + noise(rng));
        }
        return out;
    }

    std::vector<Hummed> tune() {
        return { { 0.30, 0.40, 64 }, { 0.70, 0.40, 64 }, { 1.10, 0.40, 65 }, { 1.50, 0.80, 67, 0.4 },
                 { 2.80, 0.30, 67 }, { 3.10, 0.30, 65 }, { 3.40, 0.30, 64 }, { 3.70, 1.00, 60, 0.4 } };
    }

    void hum_becomes_notes() {
        for (int sr : { 16000, 44100, 48000 })
            for (double detune : { 0.0, 0.3 })
                for (float gain : { 0.2f, 0.004f }) {
                    const std::vector<Hummed> want = tune();
                    const HumTake take = analyze::transcribe_hum(hum(want, 5.2, sr, detune, gain), sr);
                    CHECK(take.notes.size() == want.size());
                    CHECK(near(take.tuning, detune, 0.05));
                    if (take.notes.size() != want.size()) continue;
                    for (size_t i = 0; i < want.size(); ++i) {
                        const analyze::HumNote& n = take.notes[i];
                        CHECK(n.midi == static_cast<int>(want[i].midi));
                        CHECK(near(n.center, want[i].midi + detune, 0.1));
                        CHECK(near(n.start_sec, want[i].start, 0.04));
                        CHECK(n.phrase_start == (i == 0 || i == 4));
                    }
                    CHECK(near(take.notes[3].end_sec(), 2.3, 0.05));
                }
    }

    /// A deep voice on a cheap microphone: the rumble of a computer is as loud as the hum.
    void low_hum_over_a_rumble() {
        const int sr = 48000;
        std::vector<Hummed> want = tune();
        for (Hummed& h : want) h.midi -= 24;                  // down to C2 .. G2
        want[7].midi = 40;
        Buffer b = hum(want, 5.6, sr, 0.0, 0.1f);
        std::mt19937 rng(3);
        std::normal_distribution<float> noise(0.0f, 0.004f);
        for (size_t i = 0; i < b.size(); ++i) b[i] += 0.08f * static_cast<float>(std::sin(TWO_PI * 48.0 * static_cast<double>(i) / sr)) + noise(rng);
        const HumTake take = analyze::transcribe_hum(b, sr);
        CHECK(take.notes.size() == want.size());
        if (take.notes.size() != want.size()) return;
        for (size_t i = 0; i < want.size(); ++i) {
            CHECK(take.notes[i].midi == static_cast<int>(want[i].midi));
            CHECK(near(take.notes[i].start_sec, want[i].start, 0.05));
        }
    }

    void nothing_hummed_gives_no_notes() {
        CHECK(analyze::transcribe_hum(Buffer(), 44100).notes.empty());
        CHECK(analyze::transcribe_hum(Buffer(100, 0.1f), 44100).notes.empty());
        CHECK(analyze::transcribe_hum(Buffer(44100, 0.0f), 44100).notes.empty());
        v3::Singer s;
        const v3::HumFit fit = v3::sing_hum(s, HumTake(), "ら");
        CHECK(fit.warnings.size() == 1 && s.size() == 0);
    }

    HumTake notes_only(const std::vector<Hummed>& notes) {
        HumTake take;
        take.seconds = 10.0;
        take.pitch.assign(2000, 64.0);
        take.level_db.assign(2000, 0.0);
        double end = -1.0;
        for (const Hummed& h : notes) {
            analyze::HumNote n;
            n.start_sec = h.start; n.duration_sec = h.length;
            n.midi = static_cast<int>(h.midi); n.center = h.midi;
            n.phrase_start = h.start - end >= 0.25;
            end = h.start + h.length;
            take.notes.push_back(n);
        }
        return take;
    }

    std::string placed(const HumTake& take, const std::string& lyrics) {
        v3::Singer s;
        std::string out;
        for (const std::string& l : v3::sing_hum(s, take, lyrics).lyrics) out += (out.empty() ? "" : " ") + l;
        return out;
    }

    void lyrics_find_their_notes() {
        const HumTake four = notes_only({ { 0.0, 0.3, 60 }, { 0.3, 0.3, 62 }, { 0.6, 0.3, 64 }, { 0.9, 0.9, 65 } });
        CHECK(placed(four, "さくらよ") == "さ く ら よ");
        CHECK(placed(four, "") == "ら ら ら ら");
        CHECK(placed(four, "さくらさん") == "さ く ら さん");          // the long note takes the extra ん
        CHECK(placed(four, "sakurayo") == "sa ku ra yo");

        HumTake slurred = four;
        slurred.notes[2].attack = 0.0;
        CHECK(placed(slurred, "さくら") == "さ く - ら");              // the slurred note is the one that holds

        const HumTake phrases = notes_only({ { 0.0, 0.3, 60 }, { 0.3, 0.3, 62 }, { 0.6, 0.3, 64 }, { 1.5, 0.3, 65 }, { 1.8, 0.3, 65 } });
        CHECK(placed(phrases, "そら\nうみ") == "そ ら - う み");         // the second line waits for the second breath
        CHECK(placed(phrases, "そら、うみ") == "そ ら - う み");

        v3::Singer s;
        const HumTake one = notes_only({ { 0.0, 0.2, 60 } });
        CHECK(!v3::sing_hum(s, one, "さくらのはながちるよるに").warnings.empty());
        CHECK(s.size() == 1 && s.notes()[0].morae.size() == 12);
        CHECK(!v3::sing_hum(s, four, "そらblueだ").warnings.empty());
    }

    void particles_after_kanji_are_read_as_particles() {
        v3::Singer s;
        const HumTake two = notes_only({ { 0.0, 0.3, 60 }, { 0.3, 0.3, 62 }, { 0.6, 0.3, 62 } });
        v3::sing_hum(s, two, "空《そら》は");
        CHECK(s.size() == 3 && s.notes()[2].morae.size() == 1 && s.notes()[2].morae[0].c == v3::Cons::W);
        s.clear();
        v3::sing_hum(s, two, "はなは");
        CHECK(s.notes()[0].morae[0].c == v3::Cons::H);
    }

    template <class S> void sung_like_the_hum() {
        const int sr = 44100;
        std::vector<Hummed> want = tune();
        want[0].level = want[1].level = 0.4;
        const HumTake take = analyze::transcribe_hum(hum(want, 5.2, sr, 0.3), sr);
        S s;
        const v3::HumFit fit = v3::sing_hum(s, take, "らららら\nららりら");
        CHECK(fit.warnings.empty() && fit.transpose % 12 == 0);
        const HumTake sung = analyze::transcribe_hum(s.render(sr), sr);

        std::vector<double> off;
        for (const analyze::HumNote& n : take.notes)
            for (double t = n.start_sec + 0.05; t < n.end_sec() - 0.05; t += 0.01)
                off.push_back(std::fabs(sung.pitch_at(t) - (take.pitch_at(t) - 0.3 + fit.transpose)));
        std::sort(off.begin(), off.end());
        CHECK(!off.empty() && off[off.size() / 2] < 0.12 && off[off.size() * 9 / 10] < 0.35);
        CHECK(sung.level_at(1.7) - sung.level_at(0.5) > 1.5);           // the quiet notes stay quieter
        CHECK(sung.level_at(2.6) < -30.0);                              // and the breath stays silent
    }
}

int main() {
    hum_becomes_notes();
    low_hum_over_a_rumble();
    nothing_hummed_gives_no_notes();
    lyrics_find_their_notes();
    particles_after_kanji_are_read_as_particles();
    sung_like_the_hum<v3::Singer>();
    sung_like_the_hum<v4::Singer>();
    return finish();
}
