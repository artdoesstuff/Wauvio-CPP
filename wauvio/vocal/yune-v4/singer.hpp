#pragma once
// Yune V4 Singer: Spectral HNM back end with the exact same public surface as v3::Singer.
//
//  * Front end is V3's: lyrics, kanji, Mora, Style, personas, lanes, humanize/natural/auto-expression,
//    build_events, build_pitch_track, build_expr_track.
//  * Notes covered by the spectral WVB2 bank are assembled onto a continuous 5 ms SpecFrame timeline
//    (crossfading spectral envelopes and aperiodicities across token boundaries) and rendered by HnmSynth.
//  * Uncovered notes (event tags, devoiced morae, whispers, or no bank) render through V3 islands and crossfade in.
#include "voices.hpp"
#include "hnm.hpp"
#include "../yune-v3/singer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace wauvio {
    namespace vocal {
        namespace v4 {

            using NoteRef = v3::NoteRef;

            struct SingerOptions {
                float  style_tolerance  = 0.05f;
                float  lane_tolerance   = 0.25f;
                double crossfade_s      = 0.020;  // spectral residual crossfade between consecutive tokens
                double vowel_glide_s    = 0.075;  // legato vowel -> vowel spectral glide
                double island_fade_s    = 0.020;  // V4 <-> V3 island crossfade
                double island_lead_s    = 0.030;
                float  realism_amount   = 1.0f;   // 0 = pure V3 + WVB2 residual, 1 = full studio vocal realism
                float  residual_amount  = 1.0f;   // strength of WVB2 spectral-detail residual imprint
                float  room_air         = 0.065f; // subtle treated vocal-booth early reflections (0 = dry)
                bool   phrase_breath    = true;   // soft vocal breath intakes before phrases
                bool   force_v3         = false;
            };

            struct RenderReport {
                size_t notes_total = 0, notes_v4 = 0, notes_v3 = 0, units_used = 0, islands = 0;
                std::vector<std::string> fallback_reasons;
            };

            inline float vel_amp(const v3::Style& s, float vel) {
                const float vr = s.velocity_response;
                float a = std::pow(std::max(0.02f, vel), 1.6f);
                a = (1.f - vr) + vr * a;
                a = std::pow(a, 1.f - 0.6f * s.compression);
                return s.volume * (0.18f + 0.82f * a);
            }

            class Stream {
            public:
                Stream() = default;
                Stream(Buffer b, int sr) : buf_(std::move(b)), sr_(sr) {}
                size_t total_samples() const noexcept { return buf_.size(); }
                size_t position() const noexcept { return pos_; }
                double position_seconds() const noexcept { return sr_ > 0 ? double(pos_) / sr_ : 0.0; }
                bool   finished() const noexcept { return pos_ >= buf_.size(); }
                int    sample_rate() const noexcept { return sr_; }
                size_t read(float* dst, size_t n) {
                    const size_t c = std::min(n, buf_.size() - pos_);
                    for (size_t i = 0; i < c; ++i) dst[i] = buf_[pos_ + i];
                    pos_ += c;
                    return c;
                }
                Buffer read_all() {
                    Buffer out(buf_.begin() + std::ptrdiff_t(pos_), buf_.end());
                    pos_ = buf_.size();
                    return out;
                }
            private:
                Buffer buf_;
                size_t pos_ = 0;
                int sr_ = 0;
            };

            class Singer {
            public:
                Singer() { init(v3::default_profile(), nullptr); }
                explicit Singer(const Voice& v) { init(v.profile, v.bank); }
                Singer(const v3::VoiceProfile& p, std::shared_ptr<const WvbBank> bank) { init(p, std::move(bank)); }
                explicit Singer(std::shared_ptr<const WvbBank> bank) {
                    const v3::VoiceProfile p = (bank && bank->has_profile()) ? bank->profile() : v3::default_profile();
                    init(p, std::move(bank));
                }

                // ---- configuration (mirrors v3::Singer) ----
                Singer& set_profile(const v3::VoiceProfile& p, std::shared_ptr<const WvbBank> bank = nullptr) {
                    init(p, bank ? std::move(bank) : bank_); return *this;
                }
                const v3::VoiceProfile& profile() const { return base_.profile(); }
                const v3::PersonaLibrary& personas() const { return base_.personas(); }
                Singer& set_voice(const v3::VoiceModel& v) { base_.set_voice(v); return *this; }
                const v3::VoiceModel& voice() const { return base_.voice(); }
                Singer& set_tempo(double bpm, int ppq = 480) { base_.set_tempo(bpm, ppq); return *this; }
                v3::Style& style() { return base_.style(); }
                const v3::Style& style() const { return base_.style(); }
                v3::ParseOptions& parse_options() { return base_.parse_options(); }
                v3::KanjiDictionary& kanji_dictionary() { return base_.kanji_dictionary(); }
                bool load_kanji_dictionary(const std::string& path, std::string* err = nullptr) { return base_.load_kanji_dictionary(path, err); }
                Singer& phrase_pitch_curve(const v3::Curve& c) { phrase_curve_ = c; return *this; }
                Singer& seed(uint32_t s) { seed_ = s; return *this; }
                Singer& accent_height(float st) { base_.accent_height(st); return *this; }
                Singer& persona(const std::string& n, float a = 1.f) { base_.persona(n, a); return *this; }
                Singer& persona_blend(const std::string& a, const std::string& b, float t, float amount = 1.f) {
                    base_.persona_blend(a, b, t, amount); return *this;
                }
                Singer& humanize(double timing_s = 0.012, double pitch_st = 0.05, double length = 0.03, double bias_s = 0.0, uint32_t take = 1) {
                    human_.on = true; human_.timing = timing_s; human_.pitch = pitch_st; human_.length = length; human_.bias = bias_s; human_.seed = take;
                    return *this;
                }
                Singer& natural(float amount = -1.f, uint32_t take = 1) {
                    if (amount < 0.f) amount = base_.profile().natural_amount;
                    const double a = std::max(0.0, std::min(1.0, double(amount)));
                    base_.style().natural = static_cast<float>(a);
                    if (a <= 0.0) { human_ = v3::Humanize(); return *this; }
                    // Matches our reworked V3 musical singing scale
                    human_.on = true; human_.timing = 0.018 * a; human_.pitch = 0.09 * a; human_.length = 0.05 * a; human_.bias = 0.004 * a;
                    human_.entry = 0.15 * a; human_.tone = 0.6 * a; human_.pressure = 0.7 * a; human_.seed = take;
                    seed_ = 0xA17E5u + take * 7919u;
                    return *this;
                }
                Singer& auto_expression(bool on = true, double phrase_gap = 0.30) { auto_.on = on; auto_.phrase_gap = phrase_gap; return *this; }
                v3::AutoExpr& auto_expression_options() { return auto_; }
                Singer& phrase_arc(const std::string& kind, double t0, double t1, float depth = 1.f) {
                    const double d = std::max(0.0, std::min(1.0, double(depth)));
                    v3::Curve c;
                    if (kind == "swell" || kind == "arch") {
                        const double tm = 0.5 * (t0 + t1);
                        c = { { t0, -0.25 * d }, { tm, 0.25 * d }, { t1, -0.25 * d } };
                    } else if (kind == "crescendo") {
                        c = { { t0, -0.35 * d }, { t1, 0.25 * d } };
                    } else if (kind == "decrescendo" || kind == "fade") {
                        c = { { t0, 0.20 * d }, { t1, -0.40 * d } };
                    }
                    if (!c.empty()) lanes_.push_back({ v3::Ch::Volume, std::move(c) });
                    return *this;
                }
                Singer& lane(const std::string& name, const v3::Curve& c) {
                    if (name == "pitch") { phrase_curve_ = v3::curve_add(phrase_curve_, c); return *this; }
                    v3::Ch ch; if (v3::channel_from_name(name, ch)) lanes_.push_back({ ch, c });
                    return *this;
                }
                SingerOptions& options() { return opt_; }
                const SingerOptions& options() const { return opt_; }
                const std::shared_ptr<const WvbBank>& bank() const { return bank_; }

                // ---- notes ----
                NoteRef say(const std::string& text, double seconds, const std::string& kind = "statement", int base_midi = 64, float velocity = 0.7f, int accent = -1) {
                    return base_.say(text, seconds, kind, base_midi, velocity, accent);
                }
                std::vector<std::string> diagnostics() const { return base_.diagnostics(); }
                NoteRef note(int midi, int ticks, const std::string& lyric, float velocity = 0.75f) { return base_.note(midi, ticks, lyric, velocity); }
                Singer& rest(int ticks) { base_.rest(ticks); return *this; }
                NoteRef note_sec(int midi, double seconds, const std::string& lyric, float velocity = 0.75f) { return base_.note_sec(midi, seconds, lyric, velocity); }
                Singer& rest_sec(double seconds) { base_.rest_sec(seconds); return *this; }
                NoteRef event(const std::string& kind, int midi, double seconds, float intensity = 0.6f, const std::string& variant = "") {
                    return base_.event(kind, midi, seconds, intensity, variant);
                }
                NoteRef note_at(double start_sec, int midi, double seconds, const std::string& lyric, float velocity = 0.75f) {
                    return base_.note_at(start_sec, midi, seconds, lyric, velocity);
                }
                NoteRef note_at(double start_sec, int midi, double seconds, const std::vector<v3::Mora>& morae, float velocity = 0.75f) {
                    return base_.note_at(start_sec, midi, seconds, morae, velocity);
                }
                void clear() { base_.clear(); phrase_curve_.clear(); lanes_.clear(); }
                size_t size() const { return base_.size(); }
                const std::deque<v3::SynthNote>& notes() const { return base_.notes(); }
                double cursor() const { return base_.cursor(); }
                double ticks_to_sec(int ticks) const { return base_.ticks_to_sec(ticks); }
                Singer transposed(int semitones) const { Singer c(*this); c.base_ = base_.transposed(semitones); return c; }

                // ---- rendering ----
                Buffer render(int sample_rate = 0) const {
                    const int sr = sample_rate > 0 ? sample_rate : global_config().sample_rate;
                    Buffer r = render_buffer(sr);
                    if (v3::Singer::render_tap()) v3::Singer::render_tap()(r, sr);
                    return r;
                }
                Stream stream(int sample_rate = 0) const {
                    const int sr = sample_rate > 0 ? sample_rate : global_config().sample_rate;
                    return Stream(render_buffer(sr), sr);
                }
                uint8_t active_vocal_gen() const noexcept {
                    return (bank_ && !opt_.force_v3) ? VOCAL_GEN_V4 : VOCAL_GEN_V3;
                }
                StereoBuffer render_stereo(int sample_rate = 0) const {
                    const int sr = sample_rate > 0 ? sample_rate : global_config().sample_rate;
                    StereoBuffer st = pan_mono(render(sr), 0.0f, sr);
                    st.sub_flags = static_cast<uint8_t>(st.sub_flags | SUB_VOCAL);
                    merge_singers(st.singers, { make_singer_tag(base_.profile().id, active_vocal_gen()) });
                    return st;
                }
                void save(const std::string& path, int sample_rate = 0) const {
                    Buffer b = render(sample_rate);
                    normalize(b, 0.9f);
                    save_wav_tagged(b, path, SUB_VOCAL, { make_singer_tag(base_.profile().id, active_vocal_gen()) }, sample_rate);
                }
                const RenderReport& report() const { return report_; }

                std::vector<v3::SynthNote> prepare_notes() const {
                    std::vector<v3::SynthNote> ns(base_.notes().begin(), base_.notes().end());
                    std::stable_sort(ns.begin(), ns.end(), [](const v3::SynthNote& a, const v3::SynthNote& b) { return a.start < b.start; });
                    v3::apply_humanize(ns, human_);
                    v3::apply_pressure(ns, human_);
                    std::vector<v3::SynthNote> out;
                    for (size_t i = 0; i < ns.size(); ++i) {
                        if (ns[i].event.empty()) { out.push_back(std::move(ns[i])); continue; }
                        v3::EventSpec sp;
                        if (!v3::parse_event_tag(ns[i].event, sp)) continue;
                        for (v3::SynthNote& e : v3::expand_event(ns[i], sp, seed_ ^ (static_cast<uint32_t>(i + 1) * 2654435761u)))
                            out.push_back(std::move(e));
                    }
                    std::stable_sort(out.begin(), out.end(), [](const v3::SynthNote& a, const v3::SynthNote& b) { return a.start < b.start; });
                    v3::apply_auto_expression(out, auto_, base_.voice());
                    return out;
                }

            private:
                v3::Singer base_;
                std::shared_ptr<const WvbBank> bank_;
                v3::Humanize human_;
                v3::AutoExpr auto_;
                v3::Curve phrase_curve_;
                std::vector<v3::Lane> lanes_;
                uint32_t seed_ = 0xA17E5u;
                SingerOptions opt_;
                mutable RenderReport report_;

                void init(const v3::VoiceProfile& p, std::shared_ptr<const WvbBank> bank) {
                    bank_ = std::move(bank);
                    base_.set_profile(p);
                    human_ = v3::Humanize();
                    auto_.on = true;
                    natural();
                }

                static bool timbre_art(wauvio::music::Articulation a) {
                    using A = wauvio::music::Articulation;
                    return a == A::Whisper || a == A::Breath || a == A::Humming;
                }
                static uint16_t onset_key(const v3::Ev& e) { return make_mora_key(int(e.sm.surf), int(e.v), e.sm.palatal, e.sm.labial); }
                static uint16_t vowel_key(int v) { return make_mora_key(0, v, false, false); }

                std::vector<v3::Style> persona_looks() const {
                    std::vector<v3::Style> looks;
                    const v3::VoiceProfile& p = base_.profile();
                    for (const std::string& n : p.personas.names()) {
                        v3::Style s = p.style;
                        v3::apply_persona(p.personas, s, n, 1.f);
                        looks.push_back(s);
                    }
                    if (looks.empty()) looks.push_back(p.style);
                    return looks;
                }

                int match_persona(const v3::Style& s, const std::vector<v3::Style>& looks) const {
                    const auto& nm = v3::profile_detail::style_names();
                    int best = -1; float bd = 1e9f;
                    for (size_t pi = 0; pi < looks.size() && pi < bank_->head().persona_count; ++pi) {
                        float d = 0.f;
                        for (size_t i = 0; i < nm.size(); ++i) {
                            if (bank_->head().style_bit(i)) continue;
                            auto m = v3::style_field(nm[i]);
                            if (m) d = std::max(d, std::fabs(s.*m - looks[pi].*m));
                        }
                        if (d <= opt_.style_tolerance && d < bd) { bd = d; best = int(pi); }
                    }
                    return best;
                }

                // Picks the closest unit in (persona, pitch, velocity layer) for a given mora_key and type.
                uint32_t pick_unit(uint16_t key, uint8_t type, int persona, double midi, float vel) const {
                    const auto r = bank_->by_mora(key);
                    uint32_t best = WVB_NONE;
                    double best_cost = 1e18;
                    for (const uint32_t* p = r.begin; p != r.end; ++p) {
                        const UnitRecord& u = bank_->unit(*p);
                        if (u.type != type || int(u.persona) != persona) continue;
                        const double dp = std::fabs(midi - (double(u.midi) + double(u.cents) / 100.0));
                        const double dv = std::fabs(double(vel) - double(bank_->head().layer_vel[u.layer]));
                        const double cost = dp + 6.0 * dv;
                        if (best == WVB_NONE || cost < best_cost || (cost == best_cost && u.id < bank_->unit(best).id)) {
                            best_cost = cost;
                            best = *p;
                        }
                    }
                    return best;
                }

                std::vector<v3::PitchNote> pitch_notes(const std::vector<v3::SynthNote>& ns, size_t a, size_t b, double t_off) const {
                    std::vector<v3::PitchNote> pn;
                    for (size_t k = a; k <= b; ++k) {
                        const v3::SynthNote& n = ns[k];
                        v3::PitchNote p;
                        p.start = n.start - t_off; p.end = n.start + n.dur - t_off;
                        p.midi = n.midi; p.style = n.style; p.bend = n.bend; p.glide_from = n.glide_from;
                        p.index = int(k - a); p.vel = n.vel;
                        p.connected = k > a && (n.start - (ns[k - 1].start + ns[k - 1].dur)) < 0.012 && n.start >= ns[k - 1].start;
                        p.followed_by_gap = (k + 1 > b) || (ns[k + 1].start - (n.start + n.dur)) > 0.03;
                        v3::add_vibrato_lanes(p, n.lanes, lanes_, n.start);
                        pn.push_back(std::move(p));
                    }
                    return pn;
                }
                static v3::Curve shifted(const v3::Curve& c, double t_off) {
                    v3::Curve o = c; for (auto& p : o) p.first -= t_off; return o;
                }

                Buffer render_island(const std::vector<v3::SynthNote>& ns, const std::vector<v3::Ev>& evs,
                                     const std::vector<size_t>& evfirst, size_t a, size_t b, int sr, double& t_off_out) const {
                    const size_t ca = a > 0 ? a - 1 : a, cb = b + 1 < ns.size() ? b + 1 : b;
                    const double t_off = ca == 0 ? 0.0 : std::max(0.0, ns[ca].start - 0.02);
                    t_off_out = t_off;
                    std::vector<v3::Ev> sub(evs.begin() + std::ptrdiff_t(evfirst[ca]), evs.begin() + std::ptrdiff_t(evfirst[cb + 1]));
                    for (v3::Ev& e : sub) { e.t0 -= t_off; e.t1 -= t_off; }
                    v3::Articulator art(base_.voice(), sr, seed_);
                    double end_time = 0.0;
                    v3::KeyTrack kt = art.build(sub, end_time);
                    const double total = end_time + 0.5;
                    v3::PitchTrack pt = v3::build_pitch_track(pitch_notes(ns, ca, cb, t_off), total, base_.voice(), shifted(phrase_curve_, t_off), seed_);
                    std::vector<v3::ExprNote> en;
                    for (size_t k = ca; k <= cb; ++k) {
                        v3::ExprNote e; e.start = ns[k].start - t_off; e.end = ns[k].start + ns[k].dur - t_off;
                        e.style = ns[k].style; e.lanes = ns[k].lanes; en.push_back(std::move(e));
                    }
                    std::vector<v3::Lane> gl = lanes_;
                    for (v3::Lane& l : gl) l.curve = shifted(l.curve, t_off);
                    v3::ExprTrack ex = v3::build_expr_track(en, gl, total);
                    v3::VoiceStream st(base_.voice(), sr, std::move(kt), std::move(pt), std::move(ex), true, total, seed_);
                    return st.read_all();
                }

                Buffer render_buffer(int sr) const {
                    RenderReport rep;
                    const std::vector<v3::SynthNote> ns = prepare_notes();
                    if (ns.empty()) { report_ = rep; return Buffer(); }
                    rep.notes_total = ns.size();
                    const std::vector<v3::Ev> evs = v3::build_events(ns);
                    std::vector<size_t> evfirst(ns.size() + 1, 0), note_of_ev;
                    for (size_t i = 0; i < ns.size(); ++i) {
                        const size_t c = std::max<size_t>(1, ns[i].morae.size());
                        evfirst[i + 1] = evfirst[i] + c;
                        for (size_t k = 0; k < c; ++k) note_of_ev.push_back(i);
                    }
                    double end_time = 0.0;
                    for (const v3::Ev& e : evs) if (e.sm.surf != v3::Surf::GEM) end_time = std::max(end_time, e.t1);
                    const double total = end_time + 0.5;
                    const size_t N = size_t(total * sr) + 1;

                    const bool have_bank = bank_ && bank_->unit_count() > 0 && !opt_.force_v3;
                    std::vector<char> native(ns.size(), 0);
                    std::vector<int> persona_of(ns.size(), 0);
                    std::vector<v3::Style> looks;
                    if (have_bank) {
                        looks = persona_looks();
                        for (size_t i = 0; i < ns.size(); ++i) {
                            const v3::SynthNote& n = ns[i];
                            std::string why;
                            if (n.kind != v3::NoteKind::Normal || !n.event.empty()) why = "event / non-normal note";
                            else if (timbre_art(n.art)) why = "whisper/breath/humming articulation";
                            else {
                                const int pi = match_persona(n.style, looks);
                                if (pi < 0) why = "Style outside bank persona tolerance";
                                else {
                                    persona_of[i] = pi;
                                    for (size_t k = evfirst[i]; why.empty() && k < evfirst[i + 1]; ++k) {
                                        const v3::Ev& e = evs[k];
                                        if (e.devoiced) why = "devoiced mora";
                                        else if (e.sm.surf == v3::Surf::GEM) continue;
                                        else if (e.sm.surf == v3::Surf::MORAIC_N) {
                                            if (pick_unit(onset_key(e), UT_N_TSU, pi, n.midi, n.vel) == WVB_NONE) why = "no moraic n unit";
                                        } else {
                                            if (pick_unit(onset_key(e), UT_CV_ONSET, pi, n.midi, n.vel) == WVB_NONE) why = "no onset unit";
                                            else if (pick_unit(vowel_key(int(e.v)), UT_STEADY_VOWEL, pi, n.midi, n.vel) == WVB_NONE) why = "no steady vowel unit";
                                        }
                                    }
                                }
                            }
                            if (why.empty()) { native[i] = 1; ++rep.notes_v4; }
                            else { ++rep.notes_v3; rep.fallback_reasons.push_back(why); }
                        }
                    } else {
                        rep.notes_v3 = ns.size();
                    }

                    // ---- V3 fallback islands ----
                    struct Island { size_t a, b; double t_off; Buffer buf; };
                    std::vector<Island> islands;
                    for (size_t i = 0; i < ns.size();) {
                        if (native[i]) { ++i; continue; }
                        size_t j = i;
                        while (j + 1 < ns.size() && !native[j + 1]) ++j;
                        Island is{ i, j, 0.0, Buffer() };
                        is.buf = render_island(ns, evs, evfirst, i, j, sr, is.t_off);
                        islands.push_back(std::move(is));
                        i = j + 1;
                    }
                    rep.islands = islands.size();

                    Buffer v4(N, 0.f);
                    if (rep.notes_v4 > 0) {
                        const double bsr = double(bank_->sample_rate());
                        const double hop_s = double(bank_->hop_samples()) / bsr;
                        const size_t n_frames = size_t(std::ceil(total / hop_s)) + 2;

                        const v3::PitchTrack pt = v3::build_pitch_track(pitch_notes(ns, 0, ns.size() - 1, 0.0), total, base_.voice(), phrase_curve_, seed_);
                        std::vector<v3::ExprNote> en;
                        for (const v3::SynthNote& n : ns) {
                            v3::ExprNote e; e.start = n.start; e.end = n.start + n.dur;
                            e.style = n.style; e.lanes = n.lanes; en.push_back(std::move(e));
                        }
                        const v3::ExprTrack ex = v3::build_expr_track(en, lanes_, total);


                        // Assemble continuous spectral timeline by crossfading unit spectral envelopes.
                        std::vector<SpecFrame> timeline(n_frames);
                        std::vector<float> weights(n_frames, 0.f);
                        for (auto& fr : timeline) fr.resize(bank_->n_bins(), bank_->n_ap());

                        auto place_unit = [&](uint32_t ui, double t_start, double t_end, double fade_in_s, double fade_out_s, bool loop, float gain_scale) {
                            if (ui == WVB_NONE || t_end <= t_start) return;
                            ++rep.units_used;
                            const UnitRecord& u = bank_->unit(ui);
                            const long f0 = std::max<long>(0, long(std::floor(t_start / hop_s)));
                            const long f1 = std::min<long>(long(n_frames) - 1, long(std::ceil(t_end / hop_s)));
                            SpecFrame fr;
                            for (long fi = f0; fi <= f1; ++fi) {
                                const double t = (double(fi) + 0.5) * hop_s;
                                if (t < t_start || t > t_end) continue;
                                float w = 1.f;
                                if (fade_in_s > 0.0)  w = std::min(w, float((t - t_start) / fade_in_s));
                                if (fade_out_s > 0.0) w = std::min(w, float((t_end - t) / fade_out_s));
                                w = std::max(0.f, std::min(1.f, w));
                                // Smooth cosine fade weight
                                w = 0.5f - 0.5f * std::cos(3.14159265f * w);
                                if (w <= 1e-5f) continue;

                                double u_fpos = (t - t_start) / hop_s;
                                if (loop && (u.flags & UF_LOOPABLE) && u.loop_end_frame > u.loop_start_frame) {
                                    const double ls = double(u.loop_start_frame), ll = double(u.loop_end_frame - u.loop_start_frame);
                                    if (u_fpos > ls) {
                                        const double m = std::fmod(u_fpos - ls, 2.0 * ll);
                                        u_fpos = ls + (m <= ll ? m : (2.0 * ll - m));
                                    }
                                }
                                bank_->read_frame_interp(ui, u_fpos, fr);
                                fr.gain *= gain_scale;
                                accum_spec_frame(timeline[size_t(fi)], weights[size_t(fi)], fr, w);
                            }
                        };

                        const double xf = opt_.crossfade_s;
                        // Pre-pick units and compute true consonant onset times so preceding vowels never
                        // overlap/erase the next mora's stop closure, burst, fricative, or tap.
                        struct EvPlan {
                            uint32_t uo = WVB_NONE, uv = WVB_NONE;
                            double lead_s = 0.0, onset_t0 = 0.0, closure_s = 0.0;
                            bool is_nasal = false, has_cons = false, is_stop = false;
                        };
                        std::vector<EvPlan> plans(evs.size());
                        for (size_t k = 0; k < evs.size(); ++k) {
                            const size_t ni = note_of_ev[k];
                            if (!native[ni]) continue;
                            const v3::Ev& e = evs[k];
                            if (e.sm.surf == v3::Surf::GEM) continue;
                            const int pi = persona_of[ni];
                            const float vel = ns[ni].vel;
                            const double midi = pt.at(0.5 * (e.t0 + e.t1));
                            EvPlan& pl = plans[k];
                            if (e.sm.surf == v3::Surf::MORAIC_N) {
                                pl.is_nasal = true;
                                pl.uo = pick_unit(onset_key(e), UT_N_TSU, pi, midi, vel);
                                pl.onset_t0 = e.t0;
                            } else {
                                pl.uo = pick_unit(onset_key(e), UT_CV_ONSET, pi, pt.at(e.t0), vel);
                                pl.uv = pick_unit(vowel_key(int(e.v)), UT_STEADY_VOWEL, pi, midi, vel);
                                if (pl.uo != WVB_NONE) {
                                    pl.lead_s = double(bank_->unit(pl.uo).vowel_onset_frame) * hop_s;
                                    pl.onset_t0 = std::max(0.0, e.t0 - pl.lead_s);
                                    pl.has_cons = (e.sm.surf != v3::Surf::None && pl.lead_s > 0.010);
                                    pl.is_stop  = (e.sm.surf == v3::Surf::K || e.sm.surf == v3::Surf::G ||
                                                   e.sm.surf == v3::Surf::T || e.sm.surf == v3::Surf::D ||
                                                   e.sm.surf == v3::Surf::P || e.sm.surf == v3::Surf::B ||
                                                   e.sm.surf == v3::Surf::TS || e.sm.surf == v3::Surf::CH || e.sm.surf == v3::Surf::J);
                                    // Medial stop consonants (/k,t,p,g,d,b,ch,ts,j/) need a clean silent/dipped closure before release
                                    if (pl.is_stop) pl.closure_s = v3::is_voiced(e.sm.surf) ? 0.018 : 0.032;
                                }
                            }
                        }

                        for (size_t k = 0; k < evs.size(); ++k) {
                            const size_t ni = note_of_ev[k];
                            if (!native[ni]) continue;
                            const v3::Ev& e = evs[k];
                            if (e.sm.surf == v3::Surf::GEM) continue;
                            const EvPlan& pl = plans[k];
                            if (pl.uo == WVB_NONE) continue;

                            const int pi = persona_of[ni];
                            const float vel = ns[ni].vel;
                            const bool next_contig = (k + 1 < evs.size()) && native[note_of_ev[k + 1]] &&
                                                     evs[k + 1].sm.surf != v3::Surf::GEM && (evs[k + 1].t0 - e.t1 < 0.012);

                            // Determine exact end time and fade-out for this mora without trampling the next consonant
                            double mora_end = e.t1;
                            double rel_fade = std::min(0.12, std::max(0.02, 0.02 + 0.10 * double(ns[ni].style.release)));
                            if (next_contig) {
                                const EvPlan& nxt = plans[k + 1];
                                if (nxt.is_stop) {
                                    // End cleanly BEFORE the stop closure so /k,t,p,ch,ts/ have crisp silence -> burst
                                    mora_end = std::max(e.t0 + 0.020, nxt.onset_t0 - nxt.closure_s);
                                    rel_fade = 0.012;
                                } else if (nxt.has_cons) {
                                    // Short 10 ms handoff right at the consonant onset (preserves /s,sh,r,m,n,h,f/ cleanly)
                                    mora_end = std::max(e.t0 + 0.020, nxt.onset_t0 + 0.005);
                                    rel_fade = 0.012;
                                } else {
                                    // Pure vowel-to-vowel or moraic-n legato: smooth spectral glide
                                    const double gl = std::min(opt_.vowel_glide_s, 0.45 * (e.t1 - e.t0));
                                    mora_end = e.t1 + 0.5 * gl;
                                    rel_fade = std::max(xf, gl);
                                }
                            }

                            if (pl.is_nasal) {
                                const float ref = vel_amp(looks[size_t(pi)], bank_->head().layer_vel[bank_->unit(pl.uo).layer]);
                                const float gs = ref > 1e-6f ? vel_amp(ns[ni].style, vel) / ref : 1.f;
                                place_unit(pl.uo, e.t0 - 0.5 * xf, mora_end, xf, rel_fade, true, gs);
                                continue;
                            }

                            const UnitRecord& uro = bank_->unit(pl.uo);
                            const float ref_o = vel_amp(looks[size_t(pi)], bank_->head().layer_vel[uro.layer]);
                            const float gs_o  = ref_o > 1e-6f ? vel_amp(ns[ni].style, vel) / ref_o : 1.f;
                            const double onset_dur = double(uro.frame_count) * hop_s;
                            const double onset_t1 = std::min(mora_end, pl.onset_t0 + onset_dur);

                            const bool has_sustain = (pl.uv != WVB_NONE) && (mora_end - onset_t1 > 0.008);
                            const double onset_fade_in = pl.has_cons ? 0.004 : 0.008;
                            const double onset_fade_out = has_sustain ? xf : rel_fade;
                            place_unit(pl.uo, pl.onset_t0, onset_t1 + (has_sustain ? 0.5 * xf : 0.0), onset_fade_in, onset_fade_out, false, gs_o);

                            if (has_sustain) {
                                const UnitRecord& urv = bank_->unit(pl.uv);
                                const float ref_v = vel_amp(looks[size_t(pi)], bank_->head().layer_vel[urv.layer]);
                                const float gs_v  = ref_v > 1e-6f ? vel_amp(ns[ni].style, vel) / ref_v : 1.f;
                                const double sus_t0 = std::max(pl.onset_t0, onset_t1 - 0.5 * xf);
                                place_unit(pl.uv, sus_t0, mora_end, xf, rel_fade, true, gs_v);
                            }
                        }

                        for (size_t fi = 0; fi < n_frames; ++fi) finish_spec_frame(timeline[fi], weights[fi]);

                        // Enrich expression gently with register-aware high-note ease, velocity-coupled brightness,
                        // and soft phrase-tail breath bloom.
                        v3::ExprTrack ex_v4 = ex;
                        if (opt_.realism_amount > 1e-4f) {
                            const double ra = double(opt_.realism_amount);
                            v3::Curve breath_c, bright_c;
                            for (size_t i = 0; i < ns.size(); ++i) {
                                if (!native[i]) continue;
                                const double t0 = ns[i].start, t1 = ns[i].start + ns[i].dur;
                                const double tm = 0.5 * (t0 + t1);
                                // Register ease: above A4 (69) slightly airier/softer head-voice; below E4 (64) firmer chest
                                const double hi_ease = std::max(0.0, std::min(1.0, (double(ns[i].midi) - 69.0) / 8.0));
                                const double lo_chest = std::max(0.0, std::min(1.0, (64.0 - double(ns[i].midi)) / 8.0));
                                // Velocity coupling: softer notes warmer/breathier, stronger notes more open/present
                                const double vel_d = std::max(-0.35, std::min(0.35, double(ns[i].vel) - 0.72));
                                const double br_val = ra * (0.06 * hi_ease - 0.025 * lo_chest - 0.10 * vel_d);
                                const double bi_val = ra * (-0.06 * hi_ease + 0.04 * lo_chest + 0.22 * vel_d);
                                breath_c.push_back({ t0 + 0.01, br_val });
                                bright_c.push_back({ tm, bi_val });

                                // Soft breathy bloom on phrase-final sustained notes (> 0.35s)
                                const bool phrase_end = (i + 1 >= ns.size()) || (ns[i + 1].start - t1 > 0.15);
                                if (phrase_end && ns[i].dur >= 0.35) {
                                    const double t_b0 = std::max(t0 + 0.12, t1 - 0.18);
                                    breath_c.push_back({ t_b0, br_val });
                                    breath_c.push_back({ t1, br_val + 0.08 * ra });
                                    breath_c.push_back({ t1 + 0.05, 0.0 });
                                }
                            }
                            if (!breath_c.empty() || !bright_c.empty()) {
                                std::vector<v3::Lane> gl_v4 = lanes_;
                                if (!breath_c.empty()) gl_v4.push_back({ v3::Ch::Breath, breath_c });
                                if (!bright_c.empty()) gl_v4.push_back({ v3::Ch::Brightness, bright_c });
                                ex_v4 = v3::build_expr_track(en, gl_v4, total);
                            }
                        }

                        // Render the zero-artifact continuous time-domain vocal core
                        v3::Articulator art_sr(base_.voice(), sr, seed_);
                        double kt_sr_end = 0.0;
                        v3::KeyTrack kt_sr = art_sr.build(evs, kt_sr_end);
                        v3::VoiceStream core_stream(base_.voice(), sr, std::move(kt_sr), pt, std::move(ex_v4), true, total, seed_);
                        Buffer mix = core_stream.read_all();

                        // Apply WVB2 minimum-phase spectral-detail residual + time-domain vocal realism
                        HybridRealismProcessor proc(bank_.get(), double(sr), seed_);
                        RealismParams rp;
                        rp.realism_amount  = opt_.realism_amount;
                        rp.residual_amount = opt_.residual_amount;
                        rp.room_air        = opt_.room_air;
                        rp.phrase_breath   = opt_.phrase_breath;
                        const PitchView pv{ pt.midi.data(), pt.midi.size(), v3::PITCH_RATE };
                        proc.process(mix, timeline, rp, &pv);

                        // Add soft, subtle vocal breath intakes before phrases (when room exists before phrase start)
                        if (opt_.phrase_breath && opt_.realism_amount > 1e-4f) {
                            for (size_t i = 0; i < ns.size(); ++i) {
                                if (!native[i]) continue;
                                const double prev_end = (i > 0) ? (ns[i - 1].start + ns[i - 1].dur) : 0.0;
                                const double gap = ns[i].start - prev_end;
                                if (i > 0 && gap >= 0.18) {
                                    const double b_dur = std::min(0.105, std::max(0.065, 0.42 * gap));
                                    const double b_end = ns[i].start - 0.025;
                                    const double b_start = b_end - b_dur;
                                    if (b_start >= prev_end + 0.02)
                                        proc.add_breath_intake(mix, b_start, b_end, 0.018f * opt_.realism_amount);
                                }
                            }
                        }

                        for (size_t n = 0; n < N && n < mix.size(); ++n) v4[n] = mix[n];
                    }

                    // ---- mix V3 islands with normalized complementary crossfades ----
                    Buffer out = std::move(v4);
                    if (!islands.empty()) {
                        std::vector<float> W(N, 0.f);
                        Buffer isl(N, 0.f);
                        for (const Island& is : islands) {
                            const double c0 = is.a == 0 ? -1e9 : ns[is.a].start - opt_.island_lead_s;
                            const double c1 = is.b + 1 >= ns.size() ? 1e9 : ns[is.b].start + ns[is.b].dur + 0.02;
                            const double h = std::max(1e-6, 0.5 * opt_.island_fade_s);
                            const size_t off = size_t(std::llround(is.t_off * sr));
                            for (size_t j = 0; j < is.buf.size(); ++j) {
                                const size_t n = j + off;
                                if (n >= N) break;
                                const double t = double(n) / sr;
                                double w = 1.0;
                                if (t < c0 + h) w = std::max(0.0, std::min(1.0, (t - (c0 - h)) / (2.0 * h)));
                                if (t > c1 - h) w = std::min(w, std::max(0.0, std::min(1.0, ((c1 + h) - t) / (2.0 * h))));
                                W[n] += float(w);
                                isl[n] += float(w) * is.buf[j];
                            }
                        }
                        for (size_t n = 0; n < N; ++n) {
                            const float w = W[n];
                            out[n] = out[n] * (1.f - std::min(1.f, w)) + (w > 1.f ? isl[n] / w : isl[n]);
                        }
                    }
                    report_ = rep;
                    return out;
                }
            };

        }
    }
}
