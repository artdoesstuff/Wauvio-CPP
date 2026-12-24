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
    // ---- V3.7 phrase shaping, fast clarity, fricative polish, body warmth & phrasing shortcuts ----
    {
        // 1. V3.7 toggles at 0 produce deterministic V3.6-parity output and differ from V3.7 defaults
        auto make_s = [](bool v37) {
            Singer s; s.natural(0.f); s.auto_expression(false);
            if (!v37) s.phrasing_preset("classic_v36");
            s.note_sec(69, 0.35, "さ"); s.note_sec(74, 0.35, "く"); s.note_sec(71, 0.50, "ら");
            return s;
        };
        Buffer b36 = make_s(false).render(), b37 = make_s(true).render();
        CHECK(finite(b36) && finite(b37) && !same(b36, b37), "V3.7 defaults shape audio distinctly from classic_v36 baseline");

        // 2. Item 1: phrase_shaping builds tension on melodic peaks and relaxes phrase-final tails
        {
            Singer s0, s1;
            s0.natural(0.f); s0.auto_expression(false); s0.phrasing_preset("classic_v36");
            s1.natural(0.f); s1.auto_expression(false); s1.phrasing_preset("classic_v36"); s1.phrase_shaping(0.8f);
            for (Singer* sp : { &s0, &s1 }) {
                sp->note_sec(64, 0.30, "あ"); sp->note_sec(74, 0.35, "あ"); sp->note_sec(67, 0.50, "あ");
            }
            CHECK(!same(s0.render(), s1.render()), "V3.7 phrase_shaping modulates phrase effort and release");
            // Voice-adaptive reg_auto passaggio: high-register note differs cleanly with phrase_shaping on vs off
            VoiceProfile itsuki; std::string err;
            CHECK(make_voice("itsuki", itsuki, &err), "itsuki voice loads for male passaggio check");
            Singer m0(itsuki), m1(itsuki);
            m0.natural(0.f); m0.auto_expression(false); m0.phrasing_preset("classic_v36"); m0.style().reg_auto = 0.7f;
            m1.natural(0.f); m1.auto_expression(false); m1.phrasing_preset("classic_v36"); m1.phrase_shaping(0.8f); m1.style().reg_auto = 0.7f;
            m0.note_sec(66, 0.5, "あ"); m1.note_sec(66, 0.5, "あ");
            CHECK(!same(m0.render(), m1.render()), "V3.7 phrase_shaping adapts reg_auto passaggio to voice range (male voice)");
        }

        // 3. Item 2: fast_clarity tightens fast-passage articulation (< 100 ms) without altering slow notes
        {
            auto fast_run = [](float fc) {
                Singer s; s.natural(0.f); s.auto_expression(false); s.phrasing_preset("classic_v36"); s.fast_clarity(fc);
                for (const char* l : { "さ", "た", "か", "ら" }) s.note_sec(69, 0.085, l);
                return s.render();
            };
            auto slow_run = [](float fc) {
                Singer s; s.natural(0.f); s.auto_expression(false); s.phrasing_preset("classic_v36"); s.fast_clarity(fc);
                for (const char* l : { "さ", "た" }) s.note_sec(69, 0.40, l);
                return s.render();
            };
            CHECK(!same(fast_run(0.f), fast_run(0.8f)), "V3.7 fast_clarity adjusts fast 180 BPM articulation");
            CHECK(same(slow_run(0.f), slow_run(0.8f)), "V3.7 fast_clarity leaves slow notes (> 220 ms) untouched");
        }

        // 4. Item 3: fricative_polish & body_warmth are independently toggleable and streaming-invariant
        {
            Singer sf0, sf1, sw1;
            sf0.natural(0.f); sf0.auto_expression(false); sf0.phrasing_preset("classic_v36");
            sf1.natural(0.f); sf1.auto_expression(false); sf1.phrasing_preset("classic_v36"); sf1.fricative_polish(0.8f);
            sw1.natural(0.f); sw1.auto_expression(false); sw1.phrasing_preset("classic_v36"); sw1.body_warmth(0.8f);
            for (Singer* sp : { &sf0, &sf1, &sw1 }) { sp->note_sec(69, 0.35, "さ"); sp->note_sec(69, 0.35, "し"); }
            Buffer bf0 = sf0.render(), bf1 = sf1.render(), bw1 = sw1.render();
            CHECK(!same(bf0, bf1), "V3.7 fricative_polish shapes sibilants independently");
            CHECK(!same(bf0, bw1), "V3.7 body_warmth shapes vocal body/Klatt-honk independently");
            // Streaming chunk invariance with full V3.7 DSP enabled
            Singer st_s; st_s.note_sec(69, 0.30, "/~さ"); st_s.note_sec(74, 0.30, "!し"); st_s.note_sec(71, 0.45, "ら\\");
            Buffer whole = st_s.render();
            VoiceStream vs = st_s.stream(); Buffer chunked; float tmp[13];
            for (;;) { const size_t n = vs.read(tmp, 13); if (!n) break; chunked.insert(chunked.end(), tmp, tmp + n); }
            CHECK(same(whole, chunked), "V3.7 full DSP + shortcuts stays streaming-invariant (chunk=13 == render)");
        }

        // 5. Item 4: inline lyric shortcuts & phrasing presets
        {
            LyricShortcuts sc = extract_lyric_shortcuts("/~さくら\\");
            CHECK(sc.shakuri && sc.breathy_onset && !sc.glottal_catch && sc.fall_off && sc.clean == "さくら",
                  "V3.7 extract_lyric_shortcuts parses combined /, ~, \\ markers");
            LyricShortcuts ev = extract_lyric_shortcuts("<laugh:ha>");
            CHECK(!ev.shakuri && !ev.fall_off && ev.clean == "<laugh:ha>", "V3.7 shortcuts ignore <event> tags");
            LyricShortcuts ph = extract_lyric_shortcuts("{s a}");
            CHECK(!ph.shakuri && ph.clean == "{s a}", "V3.7 shortcuts ignore {phoneme} blocks");

            Singer s; s.phrasing_preset("ballad");
            CHECK(s.style().phrase_shaping > 0.8f && s.style().body_warmth > 0.65f, "V3.7 Singer::phrasing_preset('ballad') applies preset");
            s.note_sec(69, 0.5, "/あ").breathy_onset(0.6f).fall_off(0.7f);
            s.note_sec(71, 0.4, "!た").glottal_catch(0.8f);
            CHECK(finite(s.render()), "V3.7 inline shortcuts + NoteRef phrasing helpers render finite audio");
        }

        // 6. .wvc round-trip preserves all 4 V3.7 Style fields
        {
            VoiceProfile vp, vp2 = default_profile(); std::string err;
            make_voice("yune", vp, &err);
            vp.style.phrase_shaping = 0.77f; vp.style.fast_clarity = 0.81f;
            vp.style.fricative_polish = 0.63f; vp.style.body_warmth = 0.49f;
            CHECK(profile_from_text(profile_to_text(vp), vp2, &err) &&
                  std::fabs(vp2.style.phrase_shaping - 0.77f) < 1e-3f &&
                  std::fabs(vp2.style.fast_clarity - 0.81f) < 1e-3f &&
                  std::fabs(vp2.style.fricative_polish - 0.63f) < 1e-3f &&
                  std::fabs(vp2.style.body_warmth - 0.49f) < 1e-3f,
                  "V3.7 Style fields survive .wvc round trip");
        }
    }
    // ---- V3.8: lower-register identity, transition glue, glottal realism, clean whisper, events & real-take doubled ----
    {
        auto rms_of = [](const Buffer& b) -> float {
            double s = 0.0;
            for (float v : b) s += double(v) * double(v);
            return b.empty() ? 0.f : static_cast<float>(std::sqrt(s / double(b.size())));
        };
        auto peak_of = [](const Buffer& b) -> float {
            float m = 0.f;
            for (float v : b) m = std::max(m, std::fabs(v));
            return m;
        };

        // 1. Presets & strict 0.0f V3.7 parity
        {
            Singer s37, s36;
            s37.phrasing_preset("classic_v37");
            s36.phrasing_preset("classic_v36");
            CHECK(s37.style().low_reg_identity == 0.f && s37.style().transition_glue == 0.f && s37.style().glottal_realism == 0.f &&
                  s37.style().phrase_shaping > 0.f && s37.style().body_warmth > 0.f,
                  "V3.8 classic_v37 preset zeros V3.8 fields while keeping V3.7 active");
            CHECK(s36.style().low_reg_identity == 0.f && s36.style().transition_glue == 0.f && s36.style().glottal_realism == 0.f &&
                  s36.style().phrase_shaping == 0.f && s36.style().body_warmth == 0.f,
                  "V3.8 classic_v36 preset zeros both V3.7 and V3.8 fields");

            Singer a, b;
            a.natural(0.f); a.auto_expression(false); a.phrasing_preset("classic_v37");
            b.natural(0.f); b.auto_expression(false); b.phrasing_preset("classic_v38");
            b.low_reg_identity(0.f); b.transition_glue(0.f); b.glottal_realism(0.f);
            for (Singer* sp : { &a, &b }) {
                sp->note_sec(64, 0.30, "さ"); sp->note_sec(69, 0.35, "く"); sp->note_sec(67, 0.40, "ら");
            }
            CHECK(same(a.render(), b.render()), "V3.8 toggles at 0.0f match classic_v37 bit-identically");
        }

        // 2. Lower-register identity lock: brightens Yune low register (F3..G3) without touching Itsuki male range
        {
            VoiceProfile yune, itsuki; std::string err;
            CHECK(make_voice("yune", yune, &err) && make_voice("itsuki", itsuki, &err),
                  "V3.8 yune and itsuki load for low_reg_identity test");
            auto render_low = [](const VoiceProfile& vp, int m0, int m1, float lri) {
                Singer s(vp); s.natural(0.f); s.auto_expression(false);
                s.phrasing_preset("classic_v37"); s.low_reg_identity(lri);
                s.note_sec(m0, 0.45, "あ"); s.note_sec(m1, 0.45, "お");
                return s.render();
            };
            Buffer y0 = render_low(yune, 53, 55, 0.f);
            Buffer y1 = render_low(yune, 53, 55, 0.65f);
            CHECK(!same(y0, y1) && finite(y1), "V3.8 low_reg_identity actively shapes Yune low register (F3-G3)");
            Buffer i0 = render_low(itsuki, 43, 47, 0.f);
            Buffer i1 = render_low(itsuki, 43, 47, 0.65f);
            CHECK(same(i0, i1), "V3.8 low_reg_identity leaves Itsuki male range bit-identical");
        }

        // 3. transition_glue & glottal_realism toggle independently + high-pitch vowel modification (> E5)
        {
            auto run_cfg = [](float tg, float gr, int midi, const char* l1, const char* l2) {
                Singer s; s.natural(0.f); s.auto_expression(false); s.phrasing_preset("classic_v37");
                s.transition_glue(tg); s.glottal_realism(gr);
                s.note_sec(midi, 0.30, l1); s.note_sec(midi + 2, 0.35, l2);
                return s.render();
            };
            Buffer base = run_cfg(0.f, 0.f, 67, "さ", "た");
            Buffer btg  = run_cfg(0.75f, 0.f, 67, "さ", "た");
            Buffer bgr  = run_cfg(0.f, 0.75f, 67, "さ", "た");
            CHECK(!same(base, btg) && finite(btg), "V3.8 transition_glue smooths consonant-vowel boundaries independently");
            CHECK(!same(base, bgr) && finite(bgr), "V3.8 glottal_realism shapes glottal/formant dynamics independently");
            Buffer hi0 = run_cfg(0.f, 0.f, 79, "い", "う");
            Buffer hi1 = run_cfg(0.f, 0.8f, 79, "い", "う");
            CHECK(!same(hi0, hi1) && finite(hi1), "V3.8 glottal_realism applies smooth high-pitch vowel modification (> E5)");
        }

        // 4. Clean <whisper> protection: finite, smooth, no harsh amplitude spikes
        {
            auto render_whisp = [](float gr) {
                Singer s; s.natural(0.f); s.auto_expression(false); s.phrasing_preset("classic_v37");
                s.glottal_realism(gr);
                s.note_sec(67, 0.40, "<whisper>き", 0.55f);
                s.note_sec(65, 0.45, "<whisper>み", 0.50f);
                return s.render();
            };
            Buffer w0 = render_whisp(0.f);
            Buffer w1 = render_whisp(0.60f);
            CHECK(finite(w1) && !same(w0, w1) && rms_of(w1) > 0.002f, "V3.8 <whisper> renders cleanly with glottal_realism");
            CHECK(peak_of(w1) <= peak_of(w0) * 1.15f, "V3.8 <whisper> avoids harsh amplitude spikes");
        }

        // 5. Overhauled V2 vocal events (range-anchored & backward-compatible 3-arg expand_event)
        {
            VoiceProfile yune; std::string err;
            make_voice("yune", yune, &err);
            Singer s(yune);
            for (const char* ev : { "<laugh>", "<giggle>", "<sob>", "<hum>", "<hm?>", "<mhm>", "<shout>", "<kyaa>", "<ah>", "<eh>" }) {
                s.note_sec(67, 0.45, ev);
            }
            Buffer eb = s.render();
            CHECK(finite(eb) && rms_of(eb) > 0.005f, "V3.8 overhauled vocal events render finite audible output");
            // Backward-compatible 3-arg expand_event call still works
            SynthNote ne{}; ne.start = 0.0; ne.dur = 0.45; ne.midi = 67; ne.vel = 0.7f;
            EventSpec sp{};
            CHECK(parse_event_tag("<laugh>", sp) && !expand_event(ne, sp, 123u).empty(),
                  "V3.8 expand_event keeps backward-compatible 3-arg overload");
        }

        // 6. Streaming chunk invariance (chunk=1 and chunk=73 == render) with ALL V3.8 features + events + whisper
        {
            Singer s;
            s.note_sec(55, 0.30, "さ");
            s.note_sec(67, 0.30, "<whisper>く");
            s.note_sec(79, 0.35, "い");
            s.note_sec(69, 0.40, "<laugh>");
            Buffer whole = s.render();
            for (size_t ch : { size_t(1), size_t(73) }) {
                VoiceStream vs = s.stream();
                Buffer chunked; float tmp[73];
                for (;;) { const size_t n = vs.read(tmp, ch); if (!n) break; chunked.insert(chunked.end(), tmp, tmp + n); }
                CHECK(same(whole, chunked), ch == 1 ? "V3.8 full DSP + events + whisper chunk=1 == render"
                                                    : "V3.8 full DSP + events + whisper chunk=73 == render");
            }
        }

        // 7. Real-take Singer::doubled() variation (distinct & deterministic)
        {
            Singer s1; s1.note_sec(67, 0.40, "あ"); s1.note_sec(71, 0.40, "ら");
            Singer s2; s2.note_sec(67, 0.40, "あ"); s2.note_sec(71, 0.40, "ら");
            Buffer orig = s1.render();
            Buffer d1 = s1.doubled(1, 0.6f).render();
            Buffer d2 = s2.doubled(1, 0.6f).render();
            CHECK(finite(d1) && !d1.empty(), "V3.8 Singer::doubled() renders finite audio");
            CHECK(same(d1, d2), "V3.8 Singer::doubled() real-take micro-variation is deterministic");
            CHECK(!same(orig, d1), "V3.8 Singer::doubled() produces distinct vocal take from lead");
        }

        // 8. .wvc round-trip & style_field() reflection for all 3 V3.8 fields
        {
            CHECK(style_field("low_reg_identity") && style_field("transition_glue") && style_field("glottal_realism"),
                  "V3.8 style_field() resolves all 3 new Style fields");
            VoiceProfile vp, vp2 = default_profile(); std::string err;
            make_voice("yune", vp, &err);
            vp.style.low_reg_identity = 0.72f; vp.style.transition_glue = 0.58f; vp.style.glottal_realism = 0.64f;
            CHECK(profile_from_text(profile_to_text(vp), vp2, &err) &&
                  std::fabs(vp2.style.low_reg_identity - 0.72f) < 1e-3f &&
                  std::fabs(vp2.style.transition_glue - 0.58f) < 1e-3f &&
                  std::fabs(vp2.style.glottal_realism - 0.64f) < 1e-3f,
                  "V3.8 Style fields survive .wvc round trip");
        }
    }

    // ---- V3.9: open-tract de-stuffing, source realism, coarticulated bursts, head-mix bloom & micro-prosody ----
    {
        auto rms_of = [](const Buffer& b) -> float {
            double s = 0.0;
            for (float v : b) s += double(v) * double(v);
            return b.empty() ? 0.f : static_cast<float>(std::sqrt(s / double(b.size())));
        };

        // 1. Presets & strict 0.0f V3.8 parity
        {
            Singer s38, s37, s36;
            s38.phrasing_preset("classic_v38");
            s37.phrasing_preset("classic_v37");
            s36.phrasing_preset("classic_v36");
            CHECK(s38.style().open_tract == 0.f && s38.style().source_realism == 0.f &&
                  s38.style().coart_bursts == 0.f && s38.style().head_bloom == 0.f &&
                  s38.style().micro_prosody == 0.f && s38.style().glottal_realism > 0.f,
                  "V3.9 classic_v38 preset zeros V3.9 fields while keeping V3.8 active");
            CHECK(s37.style().open_tract == 0.f && s37.style().source_realism == 0.f &&
                  s36.style().open_tract == 0.f && s36.style().micro_prosody == 0.f,
                  "V3.9 classic_v37 and classic_v36 zero all V3.9 fields");

            Singer a, b;
            a.natural(0.f); a.auto_expression(false); a.phrasing_preset("classic_v38");
            b.natural(0.f); b.auto_expression(false);
            b.open_tract(0.f); b.source_realism(0.f); b.coart_bursts(0.f); b.head_bloom(0.f); b.micro_prosody(0.f);
            for (Singer* sp : { &a, &b }) {
                sp->note_sec(67, 0.30, "き"); sp->note_sec(74, 0.35, "ん"); sp->note_sec(79, 0.40, "い");
            }
            CHECK(same(a.render(), b.render()), "V3.9 toggles at 0.0f match classic_v38 bit-identically");
        }

        // 2. All 5 V3.9 upgrades act independently & produce finite audio
        {
            auto run_one = [](float ot, float sr_v, float cb, float hb, float mp) {
                Singer s; s.natural(0.f); s.auto_expression(false); s.phrasing_preset("classic_v38");
                s.open_tract(ot); s.source_realism(sr_v); s.coart_bursts(cb); s.head_bloom(hb); s.micro_prosody(mp);
                s.note_sec(67, 0.25, "き");
                s.note_sec(74, 0.30, "ん");
                s.note_sec(79, 0.45, "い");
                return s.render();
            };
            Buffer base = run_one(0.f, 0.f, 0.f, 0.f, 0.f);
            Buffer b1   = run_one(0.65f, 0.f, 0.f, 0.f, 0.f);
            Buffer b2   = run_one(0.f, 0.60f, 0.f, 0.f, 0.f);
            Buffer b3   = run_one(0.f, 0.f, 0.65f, 0.f, 0.f);
            Buffer b4   = run_one(0.f, 0.f, 0.f, 0.65f, 0.f);
            Buffer b5   = run_one(0.f, 0.f, 0.f, 0.f, 0.60f);
            CHECK(finite(b1) && !same(base, b1), "V3.9 open_tract shapes tract/nasal response independently");
            CHECK(finite(b2) && !same(base, b2), "V3.9 source_realism shapes glottal source independently");
            CHECK(finite(b3) && !same(base, b3), "V3.9 coart_bursts shapes consonant bursts & onsets independently");
            CHECK(finite(b4) && !same(base, b4), "V3.9 head_bloom shapes high-register bloom independently");
            CHECK(finite(b5) && !same(base, b5), "V3.9 micro_prosody shapes leap overshoot & vowel arc independently");
        }

        // 3. Vowel-coarticulated bursts: /ki/ burst frequency > /ku/ burst frequency under coart_bursts
        {
            auto burst_f = [](const char* lyr, float cb) {
                Singer s; s.natural(0.f); s.auto_expression(false); s.phrasing_preset("classic_v38"); s.coart_bursts(cb);
                s.rest_sec(0.2); s.note_sec(69, 0.35, lyr);
                KeyTrack kt = s.key_track();
                float best_fric = -1.f, best_f = 0.f;
                for (double t = 0.10; t < 0.30; t += 0.0005) {
                    PV pv = kt.at(t);
                    if (pv[FRIC] > best_fric) { best_fric = pv[FRIC]; best_f = pv[FRIC_F]; }
                }
                return best_f;
            };
            const float f_ki = burst_f("き", 0.9f), f_ku = burst_f("く", 0.9f);
            CHECK(f_ki > f_ku + 800.f, "V3.9 coart_bursts colors /ki/ burst brighter than /ku/ burst");
        }

        // 4. Streaming chunk invariance (chunk=1, 13, 73 == render) with ALL V3.9 features + <whisper> + <laugh>
        {
            VoiceProfile akari; std::string err;
            CHECK(make_voice("akari", akari, &err), "V3.9 akari voice loads for streaming & upper-mid check");
            Singer s(akari);
            s.phrasing_preset("jpop");
            s.note_sec(67, 0.25, "つ", 0.72f);
            s.note_sec(74, 0.25, "ぎ", 0.80f);
            s.note_sec(79, 0.40, "い", 0.86f);
            s.note_sec(76, 0.35, "ん", 0.42f);
            s.note_sec(69, 0.35, "<whisper>み", 0.45f);
            s.note_sec(69, 0.40, "<laugh>");
            Buffer whole = s.render();
            CHECK(finite(whole) && rms_of(whole) > 0.005f, "V3.9 full Akari upper-mid + quiet + whisper renders cleanly");
            for (size_t ch : { size_t(1), size_t(13), size_t(73) }) {
                VoiceStream vs = s.stream();
                Buffer chunked; float tmp[73];
                for (;;) { const size_t n = vs.read(tmp, ch); if (!n) break; chunked.insert(chunked.end(), tmp, tmp + n); }
                CHECK(same(whole, chunked), ch == 1 ? "V3.9 full DSP chunk=1 == render"
                                                    : (ch == 13 ? "V3.9 full DSP chunk=13 == render"
                                                                : "V3.9 full DSP chunk=73 == render"));
            }
        }

        // 5. .wvc round-trip & style_field() reflection for all 5 V3.9 fields
        {
            CHECK(style_field("open_tract") && style_field("source_realism") && style_field("coart_bursts") &&
                  style_field("head_bloom") && style_field("micro_prosody"),
                  "V3.9 style_field() resolves all 5 new Style fields");
            VoiceProfile vp, vp2 = default_profile(); std::string err;
            make_voice("yune", vp, &err);
            vp.style.open_tract = 0.71f; vp.style.source_realism = 0.62f; vp.style.coart_bursts = 0.77f;
            vp.style.head_bloom = 0.69f; vp.style.micro_prosody = 0.54f;
            CHECK(profile_from_text(profile_to_text(vp), vp2, &err) &&
                  std::fabs(vp2.style.open_tract - 0.71f) < 1e-3f &&
                  std::fabs(vp2.style.source_realism - 0.62f) < 1e-3f &&
                  std::fabs(vp2.style.coart_bursts - 0.77f) < 1e-3f &&
                  std::fabs(vp2.style.head_bloom - 0.69f) < 1e-3f &&
                  std::fabs(vp2.style.micro_prosody - 0.54f) < 1e-3f,
                  "V3.9 Style fields survive .wvc round trip");
        }
    }

    // ---- V3.10: noise_blend ----
    {
        auto sing = [](float noise) {
            VoiceProfile yune; make_voice("yune", yune);
            Singer s(yune); s.noise_blend(noise);
            s.note_sec(52, 0.3, "お"); s.note_sec(64, 0.3, "に"); s.note_sec(76, 0.3, "す"); s.note_sec(88, 0.4, "<whisper>あ"); s.note_sec(90, 0.3, "い");
            return s;
        };
        const Buffer off = sing(0.f).render(), full = sing(1.f).render();
        float peak = 0.f; for (float v : full) peak = std::max(peak, std::fabs(v));
        CHECK(finite(full) && peak < 1.f && !same(full, off), "V3.10 noise_blend changes the sound and stays in range");
        VoiceProfile yune; make_voice("yune", yune);
        CHECK(yune.style.noise_blend == 0.f, "V3.10 noise_blend is off by default");

        Singer s = sing(0.7f);
        const Buffer whole = s.render();
        VoiceStream vs = s.stream(); Buffer chunked; float tmp[13];
        while (const size_t n = vs.read(tmp, 13)) chunked.insert(chunked.end(), tmp, tmp + n);
        CHECK(same(whole, chunked), "V3.10 noise_blend streams identically");

        VoiceProfile vp, vp2 = default_profile(); vp.style.noise_blend = 0.7f;
        CHECK(profile_from_text(profile_to_text(vp), vp2) && std::fabs(vp2.style.noise_blend - 0.7f) < 1e-3f, "V3.10 noise_blend survives .wvc round trip");
    }

    // ---- 3.11: realism controls ----
    {
        VoiceProfile yune; make_voice("yune", yune);
        auto sing = [&](const Realism& r) {
            Singer s(yune); s.realism(r);
            s.rest_sec(0.5); s.note_sec(52, 0.4, "ら"); s.note_sec(64, 0.3, "る"); s.note_sec(76, 0.3, "す"); s.note_sec(69, 0.9, "た");
            s.rest_sec(0.4); s.note_sec(88, 0.4, "<whisper>あ"); s.note_sec(57, 0.4, "ん"); s.note_sec(90, 0.5, "い");
            return s;
        };
        const Buffer off = sing(Realism{}).render();
        auto check_one = [&](const char* name, auto set) {
            Realism r; set(r);
            const Buffer b = sing(r).render();
            float peak = 0.f; for (float v : b) peak = std::max(peak, std::fabs(v));
            CHECK(finite(b) && peak < 1.f && !same(b, off), name);
        };
        check_one("3.11 noise_bands",     [](Realism& r) { r.noise_bands = 1.f; });
        check_one("3.11 phase_scatter",   [](Realism& r) { r.phase_scatter = 1.f; });
        check_one("3.11 breath_tract",    [](Realism& r) { r.breath_tract = 1.f; });
        check_one("3.11 piriform",        [](Realism& r) { r.piriform = 1.f; });
        check_one("3.11 open_damping",    [](Realism& r) { r.open_damping = 1.f; });
        check_one("3.11 exhale",          [](Realism& r) { r.exhale = 1.f; });
        check_one("3.11 inhale",          [](Realism& r) { r.inhale = 1.f; });
        check_one("3.11 vib_formant",     [](Realism& r) { r.vib_formant = 1.f; });
        check_one("3.11 tap",             [](Realism& r) { r.tap = 1.f; });
        check_one("3.11 sibilant_glide",  [](Realism& r) { r.sibilant_glide = 1.f; });
        check_one("3.11 burst_click",     [](Realism& r) { r.burst_click = 1.f; });

        {
            Singer s(yune), t(yune);
            for (Singer* x : { &s, &t }) { x->rest_sec(0.5); x->note_sec(60, 0.6, "さ"); }
            const Buffer before = s.render();
            t.realism();
            CHECK(!same(t.render(), before), "3.11 realism() turns the tuned set on");
            t.realism(Realism{});
            CHECK(same(t.render(), before), "3.11 realism(Realism{}) is exactly 3.10");
        }

        Realism all;
        for (float Realism::* f : { &Realism::noise_bands, &Realism::phase_scatter, &Realism::breath_tract, &Realism::piriform, &Realism::open_damping, &Realism::exhale,
                                    &Realism::inhale, &Realism::vib_formant, &Realism::tap, &Realism::sibilant_glide, &Realism::burst_click }) all.*f = 1.f;
        for (int rate : { 22050, 44100, 96000 }) {
            const Buffer b = sing(all).render(rate);
            float peak = 0.f; for (float v : b) peak = std::max(peak, std::fabs(v));
            char m[80]; std::snprintf(m, sizeof m, "3.11 everything on stays in range at %d Hz", rate);
            CHECK(finite(b) && peak < 1.f, m);
        }
        Singer s = sing(all);
        const Buffer whole = s.render();
        VoiceStream vs = s.stream(); Buffer chunked; float tmp[13];
        while (const size_t n = vs.read(tmp, 13)) chunked.insert(chunked.end(), tmp, tmp + n);
        CHECK(same(whole, chunked), "3.11 streams identically");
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
