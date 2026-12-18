// selfcheck: objective checks for the V3 engine changes. Exit code 0 = all passed.
// build:  g++ -std=c++17 -O1 -g -fsanitize=address,undefined -pthread selfcheck.cpp -o selfcheck
// (These cover plumbing and rules; sound quality still needs ears - see listen / sing_score.)
#include "../../v3_fx.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace wauvio; using namespace wauvio::vocal::v3;
static int failures = 0, checks = 0;
#define CHECK(cond, msg) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL  %s  (%s:%d)\n", msg, __FILE__, __LINE__); } else std::printf("ok    %s\n", msg); } while (0)

static Singer sample_phrase() {
    Singer s;
    const char* syl[] = { "さ", "く", "ら", "さ", "く", "ら" };
    const int pit[] = { 69, 69, 71, 69, 69, 76 };
    for (int i = 0; i < 6; ++i) s.note_sec(pit[i], i == 5 ? 1.0 : 0.35, syl[i]);
    s.natural(0.5f, 3);
    return s;
}
static bool same(const Buffer& a, const Buffer& b) { return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0; }
static bool finite(const Buffer& a) { for (float x : a) if (!std::isfinite(x)) return false; return true; }

int main() {
    // ---- streaming ----
    {
        Singer s = sample_phrase();
        Buffer whole = s.render();
        CHECK(!whole.empty() && finite(whole), "render produces finite audio");
        CHECK(same(whole, s.render()), "render is deterministic (same score, same samples)");
        for (size_t chunk : { size_t(1), size_t(7), size_t(100), size_t(4096) }) {
            VoiceStream st = s.stream();
            Buffer got; std::vector<float> tmp(chunk);
            for (;;) { const size_t n = st.read(tmp.data(), chunk); if (!n) break; got.insert(got.end(), tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(n)); }
            char m[96]; std::snprintf(m, sizeof m, "stream read in chunks of %zu equals render()", chunk);
            CHECK(same(whole, got) && st.finished(), m);
        }
        VoiceStream st = s.stream(); float tmp[64]; st.read(tmp, 64);
        CHECK(st.position() == 64, "stream position counts consumed samples");
    }
    // ---- NoteRef stability (std::deque) ----
    {
        Singer s; NoteRef first = s.note_sec(60, 0.3, "あ");
        for (int i = 0; i < 5000; ++i) s.note_sec(62, 0.1, "い");
        first.velocity(0.123f);
        CHECK(std::fabs(s.notes().front().vel - 0.123f) < 1e-6f, "NoteRef stays valid after thousands of notes are added");
    }
    // ---- parsing ----
    {
        ParseOptions o; o.particles = true;
        auto m = parse_kana("わたしは", o);
        CHECK(m.size() == 4 && m[3].c == Cons::W && m[3].v == Vowel::A, "particles: trailing は is read as わ");
        auto m2 = parse_kana("わたしは", ParseOptions());
        CHECK(m2.size() == 4 && m2[3].c == Cons::H, "particles off: は stays /ha/");
        auto m3 = parse_kana("は^もの");
        CHECK(m3.size() == 3 && m3[0].c == Cons::W && m3[1].c == Cons::M, "'は^' marks a particle in the middle of a string");
        auto m4 = parse_kana("へ^", ParseOptions());
        CHECK(m4.size() == 1 && m4[0].c == Cons::None && m4[0].v == Vowel::E, "'へ^' is read as え");
        auto m5 = parse_kana("はな", o);
        CHECK(m5.size() == 2 && m5[0].c == Cons::H, "particles on: は at the start of a word is untouched");
        auto v1 = parse_kana("ヴぁ"); auto v2 = parse_romaji("va"); auto v3 = parse_lyric("{v a}");
        CHECK(v1.size() == 1 && surface(v1[0]).surf == Surf::V, "ヴぁ -> [v]");
        CHECK(v2.size() == 1 && surface(v2[0]).surf == Surf::V, "romaji 'va' -> [v]");
        CHECK(v3.size() == 1 && surface(v3[0]).surf == Surf::V, "phoneme 'v a' -> [v]");
        auto bu = parse_kana("ぶ");
        CHECK(surface(bu[0]).surf == Surf::B, "ぶ is still [b]");
    }
    // ---- kanji lyrics ----
    {
        auto reads = [](const std::string& s, std::vector<std::string>* notes = nullptr) { return kanji_to_kana(s, KanjiDictionary::builtin(), notes); };
        CHECK(reads("さくら") == "さくら", "kana without kanji is returned untouched");
        CHECK(reads("夢") == "ゆめ" && reads("空") == "そら", "single kanji use the dictionary");
        CHECK(reads("今日") == "きょう" && reads("明日") == "あした", "compound entries beat the single kanji (今日, 明日)");
        CHECK(reads("思い出") == "おもいで" && reads("思う") == "おもう", "stem + okurigana: 思い出 (word) and 思う (stem)");
        CHECK(reads("食べる") != "たべる", "食 is not in the list, so 食べる is not guessed");
        CHECK(reads("漢字《かんじ》が好き") == "かんじがすき", "ruby reads 漢字, the dictionary reads 好き");
        CHECK(reads("今日《こんにち》") == "こんにち", "ruby overrides a dictionary word");
        CHECK(reads("｜ふりがな《フリガナ》") == "ふりがな", "｜base《ruby》 works on kana too (katakana reading becomes hiragana)");
        CHECK(reads("人々") == "ひとびと", "人々 is an entry");
        std::vector<std::string> nt; reads("空鷗", &nt);
        CHECK(nt.size() == 1 && nt[0].find("鷗") != std::string::npos, "a kanji without a reading is reported");
        nt.clear(); reads("三人", &nt);
        CHECK(nt.size() == 1 && nt[0].find("piece by piece") != std::string::npos, "三人 read piece by piece is reported");
        nt.clear(); reads("夢大会", &nt);
        CHECK(!nt.empty(), "an unlisted compound (大会) is reported");
        // through the lyric parser
        auto k1 = parse_lyric("夢"), k2 = parse_lyric("ゆめ");
        CHECK(k1.size() == 2 && k1.size() == k2.size() && k1[0].c == k2[0].c && k1[1].v == k2[1].v, "parse_lyric reads 夢 like ゆめ");
        ParseOptions off; off.kanji = false;
        CHECK(parse_lyric("夢", off).empty(), "kanji = false ignores kanji like any unknown symbol");
        auto w = parse_lyric("夢[0.7]さ[0.3]");
        CHECK(w.size() == 3, "relative-weight brackets still work next to kanji");
        // dictionary editing and Singer plumbing
        KanjiDictionary d; std::string e;
        CHECK(d.load_text("# comment\n  鷗 かもめ\n鯨\tクジラ\n", &e) && d.size() == 2 && *d.find("鯨") == "くじら", "dictionary text loads (tab or space, katakana -> hiragana)");
        CHECK(!d.load_text("鷗\n", &e) && !e.empty(), "a line without a reading is rejected");
        Singer s; s.note_sec(60, 0.4, "空鷗");
        auto dg = s.diagnostics(); bool saw = false; for (auto& m : dg) if (m.find("鷗") != std::string::npos) saw = true;
        CHECK(saw, "Singer::diagnostics lists the unreadable kanji");
        s.kanji_dictionary().add("鷗", "かもめ"); Singer s2 = s; s2.clear(); s2.note_sec(60, 0.4, "空鷗");
        bool clean = true; for (auto& m : s2.diagnostics()) if (m.find("reading") != std::string::npos) clean = false;
        CHECK(clean && s2.notes().back().morae.size() == 5, "after adding it to the dictionary 空鷗 -> そらかもめ (5 morae)");
    }
    // ---- profile text round trip ----
    {
        VoiceProfile p; std::string e;
        CHECK(make_voice("yune", p, &e), "built-in voice loads");
        p.model.loci[2].s2 = 0.3125f; p.model.nasal_zero_q = 3.5f; p.style.vib_am = 0.8f; p.parse.particles = true;
        VoiceProfile q = default_profile();
        CHECK(profile_from_text(profile_to_text(p), q, &e), ("profile text parses: " + e).c_str());
        CHECK(q.model.loci[2].s2 == 0.3125f && q.model.nasal_zero_q == 3.5f && q.style.vib_am == 0.8f && q.parse.particles,
              "new V3 fields survive a .wvc round trip");
        for (const std::string& id : voice_ids()) { VoiceProfile v; CHECK(make_voice(id, v, &e), ("voice '" + id + "' loads").c_str()); }
    }
    // ---- event diagnostics ----
    {
        Singer s;
        s.note_sec(69, 1.0, "<laugh:ha,intensity=0.7>");
        CHECK(s.diagnostics().empty(), "a valid event tag raises no diagnostics");
        Singer a; a.note_sec(69, 1.0, "<laugh:zzz>");    CHECK(!a.diagnostics().empty(), "unknown laugh variant is reported");
        Singer b; b.note_sec(69, 1.0, "<hum:wat>");      CHECK(!b.diagnostics().empty(), "unknown hum variant is reported");
        Singer c; c.note_sec(69, 1.0, "<blorp>");        CHECK(!c.diagnostics().empty(), "unknown event kind is reported");
        Singer d; d.note_sec(69, 1.0, "<laugh,intnsity=0.5>"); CHECK(!d.diagnostics().empty(), "misspelled parameter is reported");
        Singer f; f.note_sec(69, 1.0, "<laugh,intensity=loud>"); CHECK(!f.diagnostics().empty(), "non-numeric parameter is reported");
        Singer g; g.note_sec(69, 1.0, "<hum:hm?>");      CHECK(g.diagnostics().empty(), "hum variants hm?/mhm/hmm are accepted");
    }
    // ---- accent contour ----
    {
        auto ms = parse_kana("はしがみ");    // 4 morae
        Curve h = accent_contour(ms, 1.0, 0, 3.f, 0.f), a = accent_contour(ms, 1.0, 1, 3.f, 0.f), n3 = accent_contour(ms, 1.0, 3, 3.f, 0.f);
        CHECK(curve_eval(h, 0.05) < curve_eval(h, 0.4) && curve_eval(h, 0.4) == curve_eval(h, 0.9), "heiban: L then H, no fall");
        CHECK(curve_eval(a, 0.05) > curve_eval(a, 0.5), "atamadaka: H then L");
        CHECK(curve_eval(n3, 0.05) < curve_eval(n3, 0.4) && curve_eval(n3, 0.4) > curve_eval(n3, 0.9), "nucleus 3: L H H L");
        Singer s; s.say("こんにちは", 1.2, "statement", 64, 0.7f, 0);
        CHECK(finite(s.render()), "say(..., accent) renders");
    }
    // ---- ensemble / chain ----
    {
        Singer lead = sample_phrase();
        Ensemble e; e.add(lead, "lead"); e.add_double(lead, 2); e.add_harmony(lead, 4, "third", -0.4f, 0.6f);
        StereoBuffer m = e.render_stereo();
        bool ok = m.size() > 0; for (size_t i = 0; i < m.size(); ++i) if (!std::isfinite(m.L[i]) || !std::isfinite(m.R[i])) ok = false;
        CHECK(e.size() == 4 && ok, "ensemble of 4 parts renders finite stereo");
        CHECK(m.size() >= lead.render().size(), "ensemble is at least as long as the lead");
        for (const std::string& p : vocal_chain_presets()) {
            StereoBuffer r = process_vocal(lead.render(), p);
            bool fine = r.size() > 0; for (size_t i = 0; i < r.size(); ++i) if (!std::isfinite(r.L[i])) fine = false;
            CHECK(fine, ("vocal chain '" + p + "' produces finite output").c_str());
        }
        bool threw = false; try { make_vocal_chain("nope"); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw, "unknown chain preset throws");
    }
    // ---- human defaults ----
    {
        auto phrase = [](float nat, bool ae, uint32_t take) { Singer s; s.natural(nat, take); s.auto_expression(ae);
            for (int i = 0; i < 6; ++i) { s.note_sec(64, 0.4, "あ"); }
            return s; };
        Buffer even = phrase(0.f, false, 1).render();
        Singer def; for (int i = 0; i < 6; ++i) def.note_sec(64, 0.4, "あ");
        CHECK(!same(even, def.render()), "a default Singer is no longer perfectly even (natural + auto_expression are on)");
        CHECK(same(def.render(), def.render()), "default (humanised) render is deterministic");
        CHECK(!same(phrase(0.3f, true, 1).render(), phrase(0.3f, true, 2).render()), "different takes give different performances");
        CHECK(same(phrase(0.f, false, 1).render(), phrase(0.f, false, 9).render()), "natural 0 ignores the take number (fully even)");
        CHECK(finite(phrase(1.f, true, 5).render()), "natural 1.0 renders finite audio");
        // Singing tuning guard: default Singer must stay cleanly in tune (within +-15 cents of written pitch)
        { Singer tune; tune.set_tempo(120.0); tune.note(69, 960, "あ", 0.75f); tune.note(71, 960, "い", 0.75f);
          Buffer b = tune.render(44100);
          auto est = [&](size_t s0, size_t len) {
              double rv[202] = {}; int bl = 80; double best = -1;
              for (int l = 70; l <= 130; ++l) { double c = 0, e1 = 0, e2 = 0; for (size_t i = 0; i + size_t(l) < len; ++i) { double u = b[s0+i], v = b[s0+i+l]; c += u*v; e1 += u*u; e2 += v*v; } rv[l] = c / std::sqrt(e1*e2 + 1e-12); if (rv[l] > best) { best = rv[l]; bl = l; } }
              const double d = rv[bl - 1] - 2.0 * rv[bl] + rv[bl + 1];
              const double off = std::fabs(d) > 1e-12 ? 0.5 * (rv[bl - 1] - rv[bl + 1]) / d : 0.0;
              return 69.0 + 12.0 * std::log2((44100.0 / (double(bl) + off)) / 440.0);
          };
          const double e0 = std::fabs((est(8820, 6615) - 69.0) * 100.0), e1 = std::fabs((est(52920, 6615) - 71.0) * 100.0);
          CHECK(e0 < 15.0 && e1 < 15.0, "default Singer stays in tune (within 15 cents of written notes)"); }
    }
    // ---- consonant timing from the control track ----
    {
        auto track = [](const std::string& lyric, float prevoice) { Singer s; s.natural(0.f); s.auto_expression(false); s.style().vibrato_depth = 0.f; s.style().coarticulation = 0.f;
            s.style().prevoice_initial = prevoice; s.style().medial_vot = 1.f; s.rest_sec(0.5); s.note_sec(60, 1.0, lyric); return s.key_track(); };
        auto vot = [](const KeyTrack& kt, double t0, double t1) { double tr = t0, best = -1; for (double t = t0; t < t1; t += 0.0002) { float f = kt.at(t)[FRIC]; if (f > best) { best = f; tr = t; } }
            for (double t = tr; t < tr + 0.12; t += 0.0001) { if (kt.at(t)[VOICE] >= 0.5f) return (t - tr) * 1000.0; }
            return -1.0; };
        KeyTrack ki = track("{k a}", 0.f), km = track("{a k a}", 0.f), bi = track("{b a}", 0.f), bi1 = track("{b a}", 1.f), bm = track("{a b a}", 0.f);
        CHECK(vot(ki, 0.40, 0.52) > 38.0 && vot(ki, 0.40, 0.52) < 55.0, "initial /k/ VOT is about 46 ms");
        CHECK(vot(km, 0.90, 1.02) < 0.75 * vot(ki, 0.40, 0.52), "medial_vot = 1 (speech mode): medial /k/ VOT is clearly shorter than initial /k/");
        { Singer s0; s0.natural(0.f); s0.auto_expression(false); s0.style().vibrato_depth = 0.f; s0.style().coarticulation = 0.f; s0.rest_sec(0.5); s0.note_sec(60, 1.0, "{a k a}");
          KeyTrack kd = s0.key_track(); CHECK(std::fabs(vot(kd, 0.90, 1.02) - vot(ki, 0.40, 0.52)) < 4.0, "default (medial_vot = 0): a sung /k/ between vowels keeps the full VOT"); }
        CHECK(bi.at(0.47)[VOICE] < 0.5f, "prevoice_initial = 0 removes prevoicing on word-initial voiced stop");
        CHECK(bi1.at(0.47)[VOICE] >= 0.5f, "prevoice_initial = 1 restores the voiced closure");
        CHECK(bm.at(0.97)[VOICE] >= 0.5f, "medial voiced stop stays prevoiced (voicing through the closure)");
    }
    // ---- VC transition ----
    {
        auto f2_before_closure = [](float vc) { Singer s; s.natural(0.f); s.auto_expression(false); s.style().vibrato_depth = 0.f; s.style().coarticulation = 0.f; s.style().vc_transition = vc;
            s.rest_sec(0.5); s.note_sec(60, 1.0, "{o k a}"); KeyTrack kt = s.key_track(); const float a0 = kt.at(0.75)[AMP]; double toff = 0.9;
            for (double t = 0.80; t < 1.05; t += 0.0002) if (kt.at(t)[AMP] < 0.5f * a0) { toff = t; break; }
            return kt.at(toff - 0.008)[F2] / kt.at(0.75)[F2]; };
        CHECK(f2_before_closure(0.f) < 1.005f, "vc_transition = 0: F2 has not moved 8 ms before the vowel ends (V2 behaviour)");
        CHECK(f2_before_closure(1.f) > 1.10f, "vc_transition = 1: F2 of /o/ has risen toward /k/ by the end of the vowel");
    }
    // ---- V3.6 Japanese vocal elision ----
    {
        // 1. Vowel hiatus (さ -> い) suppresses the artificial re-articulation dip when elision > 0
        auto min_hiatus_amp = [](float el) {
            Singer s; s.natural(0.f); s.auto_expression(false); s.elision(el);
            s.style().legato = 0.5f; s.note_sec(64, 0.25, "さ"); s.note_sec(66, 0.25, "い");
            KeyTrack kt = s.key_track();
            float a_ref = kt.at(0.15)[AMP], a_min = a_ref;
            for (double t = 0.20; t <= 0.32; t += 0.001) a_min = std::min(a_min, kt.at(t)[AMP]);
            return a_min / std::max(1e-5f, a_ref);
        };
        CHECK(min_hiatus_amp(0.8f) > min_hiatus_amp(0.0f) + 0.10f, "V3.6 elision smooths vowel-to-vowel hiatus (さ->い) dip");

        // 2. Intervocalic /h/ stays partially voiced [ɦ] under elision
        auto min_medial_h_voice = [](float el) {
            Singer s; s.natural(0.f); s.auto_expression(false); s.elision(el);
            s.note_sec(64, 0.25, "の"); s.note_sec(66, 0.25, "は");
            KeyTrack kt = s.key_track();
            float vmin = 1.f;
            for (double t = 0.16; t <= 0.26; t += 0.001) vmin = std::min(vmin, kt.at(t)[VOICE]);
            return vmin;
        };
        CHECK(min_medial_h_voice(0.0f) < 0.05f, "elision = 0: intervocalic /h/ drops voicing to 0 (V3.5 behaviour)");
        CHECK(min_medial_h_voice(0.8f) > 0.30f, "V3.6 elision voices intervocalic /h/ as [ɦ]");

        // 3. Intervocalic tap /r/ stays fuller (no deep amplitude hole) under elision
        auto min_tap_amp = [](float el) {
            Singer s; s.natural(0.f); s.auto_expression(false); s.elision(el);
            s.note_sec(64, 0.25, "く"); s.note_sec(66, 0.25, "ら");
            KeyTrack kt = s.key_track();
            float a_ref = kt.at(0.15)[AMP], a_min = a_ref;
            for (double t = 0.20; t <= 0.27; t += 0.001) a_min = std::min(a_min, kt.at(t)[AMP]);
            return a_min / std::max(1e-5f, a_ref);
        };
        CHECK(min_tap_amp(0.8f) > min_tap_amp(0.0f) + 0.15f, "V3.6 elision keeps intervocalic tap /r/ connected");

        // 4. .wvc round-trip preserves style elision
        VoiceProfile vp, vp2 = default_profile(); std::string err;
        make_voice("yune", vp, &err); vp.style.elision = 0.82f;
        CHECK(profile_from_text(profile_to_text(vp), vp2, &err) && std::fabs(vp2.style.elision - 0.82f) < 1e-3f,
              "V3.6 style elision survives .wvc round trip");
    }
    // ---- source: no NaN/inf at extreme pitches ----
    for (int midi : { 40, 60, 84, 96 }) {
        Singer s; s.note_sec(midi, 0.5, "あ");
        char m[64]; std::snprintf(m, sizeof m, "finite output at MIDI %d", midi);
        CHECK(finite(s.render()), m);
    }
    std::printf("\n%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
