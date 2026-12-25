#pragma once
#include "../mastering/master.hpp"
#include "../effects/smart_duck.hpp"
#include "../effects/vocoder.hpp"

namespace wauvio {
    namespace fx {
        struct Source {
            std::string  name;
            StereoBuffer audio;
            double       start_sec = 0.0;   ///< where this source begins on the timeline
            float        gain      = 1.0f;  ///< fader (linear)
        };

        struct SidechainSettings {
            double threshold_db = -30.0;
            double ratio        = 6.0;
            double attack_ms    = 5.0;
            double release_ms   = 150.0;
            double knee_db      = 4.0;
            double makeup_db    = 0.0;
        };

        class Mixer {
        public:
            explicit Mixer(int sample_rate = 0) : sr_(sample_rate > 0 ? sample_rate : global_config().sample_rate) {}
            int sample_rate() const noexcept { return sr_; }

            size_t add_source(Source s) { srcs_.push_back(Entry{std::move(s), Chain(), false}); return srcs_.size() - 1; }
            size_t source_count() const noexcept { return srcs_.size(); }
            Source& source(size_t i) { return srcs_.at(i).src; }
            /// Insert chain for a source (runs on the source before sidechain, fader and sends).
            Chain& insert(size_t i) { return srcs_.at(i).chain; }

            size_t add_bus(const std::string& name) { buses_.push_back(Bus{name, Chain()}); return buses_.size() - 1; }
            size_t bus_count() const noexcept { return buses_.size(); }
            Chain& bus(size_t i) { return buses_.at(i).chain; }
            /// Look a bus up by name; throws std::out_of_range if missing.
            size_t bus_index(const std::string& name) const {
                for (size_t i = 0; i < buses_.size(); ++i) if (buses_[i].name == name) return i;
                throw std::out_of_range("Mixer: no bus named '" + name + "'");
            }
            /// Send `amount` (linear) of a source to a bus. post_fader = scaled by the source fader.
            void send(size_t src, size_t bus_idx, double amount, bool post_fader = true) {
                if (src >= srcs_.size() || bus_idx >= buses_.size()) throw std::out_of_range("Mixer::send: bad index");
                sends_.push_back(Send{src, bus_idx, static_cast<float>(amount), post_fader});
            }
            void send(size_t src, const std::string& bus_name, double amount, bool post_fader = true) { send(src, bus_index(bus_name), amount, post_fader); }

            /// Duck `target` by the level of `trigger` (post-insert, pre-fader signal of the trigger).
            void sidechain(size_t target, size_t trigger, const SidechainSettings& s = SidechainSettings()) {
                if (target >= srcs_.size() || trigger >= srcs_.size() || target == trigger) throw std::out_of_range("Mixer::sidechain: bad index");
                sc_.push_back(Sc{target, trigger, s});
            }

            /// Duck an entire send bus by the level of a trigger source (post-insert, pre-fader).
            void sidechain_bus(size_t target_bus, size_t trigger_src, const SidechainSettings& s = SidechainSettings()) {
                if (target_bus >= buses_.size() || trigger_src >= srcs_.size()) throw std::out_of_range("Mixer::sidechain_bus: bad index");
                bus_sc_.push_back(Sc{target_bus, trigger_src, s});
            }
            void sidechain_bus(const std::string& bus_name, size_t trigger_src, const SidechainSettings& s = SidechainSettings()) {
                sidechain_bus(bus_index(bus_name), trigger_src, s);
            }

            /// Make `instrument` say what `voice` sings (both post-insert, pre-fader; before any sidechain). The voice is still
            /// heard as well: set source(voice).gain = 0 to hear only the instrument. Put reverb on a bus or the
            /// master, because an insert on the instrument runs before the vocoder.
            void vocode(size_t instrument, size_t voice, const Vocoder& v = Vocoder()) {
                if (instrument >= srcs_.size() || voice >= srcs_.size() || instrument == voice) throw std::out_of_range("Mixer::vocode: bad index");
                voc_.push_back(Voc{instrument, voice, v});
            }

            /// Make room for a voice: while `voice` sings, everything else dips, only in the frequencies where it covers the
            /// voice. `amount` 0..1 is the strength (0 = off, 0.5 = up to 6 dB, 1 = up to 12 dB). It listens to the levels after
            /// the faders. Call it once per voice for several voices: they don't dip under each other, and the last amount counts.
            void smart_duck(size_t voice, double amount = 0.5) {
                if (voice >= srcs_.size()) throw std::out_of_range("Mixer::smart_duck: bad index");
                srcs_[voice].in_front = true;
                room_.amount = amount;
            }

            struct NamedStem {
                std::string  name;
                StereoBuffer audio;
            };

            struct StemMixResult {
                StereoBuffer           master;
                std::vector<NamedStem> source_stems; ///< Aligned to master length, post-insert/sidechain/fader
                std::vector<NamedStem> bus_stems;    ///< Aligned to master length, post-bus-chain/sidechain
            };

            Chain& master() { return master_; }
            /// Optional final stage: master the summed mix to a loudness target (after the master chain).
            void set_mastering(const MasterSettings& s) { mastering_ = s; do_mastering_ = true; }
            void clear_mastering() { do_mastering_ = false; }
            bool has_mastering() const noexcept { return do_mastering_; }
            const MasterReport& last_master_report() const noexcept { return report_; }

            /// One-pass stem + master render (inserts -> vocoder -> sidechain -> smart ducking -> sends/buses -> bus sidechain -> sum -> master).
            StemMixResult render_stems() { return mix(true); }

            /// Renders the mix (inserts -> vocoder -> sidechain -> smart ducking -> sends/buses -> sum -> master chain -> mastering).
            /// The result is NOT normalised or clamped; write it with a level-preserving writer
            /// (see fx::write_wav in wauvio/fx/ext.hpp) when mastering to a loudness target.
            StereoBuffer render() { return mix(false).master; }

        private:
            StemMixResult mix(bool keep_stems) {
                const size_t N = srcs_.size();
                // 1) insert chains (extend each source by its tail)
                std::vector<StereoBuffer> buf(N);
                for (size_t i = 0; i < N; ++i) {
                    buf[i] = srcs_[i].src.audio;
                    srcs_[i].chain.process(buf[i], sr_, true);
                }
                // 1b) vocoders, all voices taken from stage-1 signals
                if (!voc_.empty()) {
                    std::vector<StereoBuffer> spoken = buf;
                    for (Voc& vc : voc_) {
                        const StereoBuffer& voice = buf[vc.voice];
                        StereoBuffer aligned(spoken[vc.instrument].size());
                        const long long shift = static_cast<long long>(off_of(vc.instrument)) - static_cast<long long>(off_of(vc.voice));
                        for (size_t j = 0; j < aligned.size(); ++j) {
                            const long long k = static_cast<long long>(j) + shift;
                            if (k >= 0 && static_cast<size_t>(k) < voice.size()) { aligned.L[j] = voice.L[static_cast<size_t>(k)]; aligned.R[j] = voice.R[static_cast<size_t>(k)]; }
                        }
                        aligned.provenance = voice.provenance;
                        aligned.sub_flags  = voice.sub_flags;
                        aligned.singers    = voice.singers;
                        vc.fx.process(spoken[vc.instrument], aligned, sr_);
                    }
                    buf = std::move(spoken);
                }
                // 2) source-to-source sidechain ducking, all keys taken from stage-1 signals
                if (!sc_.empty()) {
                    std::vector<StereoBuffer> ducked = buf;
                    for (const Sc& sc : sc_) {
                        StereoBuffer& tgt = ducked[sc.target];
                        const StereoBuffer& key = buf[sc.trigger];
                        const long long shift = std::llround((std::max(0.0, srcs_[sc.target].src.start_sec) - std::max(0.0, srcs_[sc.trigger].src.start_sec)) * sr_);
                        Buffer kl(tgt.size(), 0.0f), kr(tgt.size(), 0.0f);
                        for (size_t j = 0; j < tgt.size(); ++j) {
                            const long long k = static_cast<long long>(j) + shift;
                            if (k >= 0 && static_cast<size_t>(k) < key.size()) { kl[j] = key.L[static_cast<size_t>(k)]; kr[j] = key.R[static_cast<size_t>(k)]; }
                        }
                        Compressor c;
                        c.threshold_db = sc.s.threshold_db; c.ratio = sc.s.ratio; c.attack_ms = sc.s.attack_ms;
                        c.release_ms = sc.s.release_ms; c.knee_db = sc.s.knee_db; c.makeup_db = sc.s.makeup_db;
                        c.detector = Compressor::Detect::Peak; c.stereo_link = 1.0;
                        c.prepare(sr_);
                        c.process_sidechain(tgt.L.data(), tgt.R.data(), tgt.size(), kl.data(), kr.data());
                        tgt.sub_flags = static_cast<uint8_t>(tgt.sub_flags | SUB_FX);
                    }
                    buf = std::move(ducked);
                }
                // 2b) smart ducking: one set of dips, worked out from the whole band and applied to each part of it
                if (room_.amount > 0.0) {
                    StereoBuffer voices, band;
                    for (size_t i = 0; i < N; ++i) {
                        StereoBuffer& sum = srcs_[i].in_front ? voices : band;
                        const size_t off = off_of(i); const float g = srcs_[i].src.gain;
                        if (sum.size() < off + buf[i].size()) { sum.L.resize(off + buf[i].size(), 0.0f); sum.R.resize(off + buf[i].size(), 0.0f); }
                        for (size_t j = 0; j < buf[i].size(); ++j) { sum.L[off + j] += g * buf[i].L[j]; sum.R[off + j] += g * buf[i].R[j]; }
                    }
                    const SmartDuck::Dips dips = room_.listen(voices, band, sr_);
                    for (size_t i = 0; i < N; ++i) if (!srcs_[i].in_front) SmartDuck::apply(buf[i], dips, sr_, off_of(i));
                }
                // 3) buses
                std::vector<StereoBuffer> busbuf(buses_.size());
                std::vector<WatermarkMix> bus_marks(buses_.size());
                for (const Send& sd : sends_) {
                    const StereoBuffer& s = buf[sd.src];
                    const double start = srcs_[sd.src].src.start_sec;
                    const size_t off = static_cast<size_t>(std::llround(std::max(0.0, start) * sr_));
                    StereoBuffer& b = busbuf[sd.bus];
                    if (b.size() < off + s.size()) { b.L.resize(off + s.size(), 0.0f); b.R.resize(off + s.size(), 0.0f); }
                    const float g = sd.amount * (sd.post ? srcs_[sd.src].src.gain : 1.0f);
                    for (size_t j = 0; j < s.size(); ++j) { b.L[off + j] += s.L[j] * g; b.R[off + j] += s.R[j] * g; }
                    b.provenance = static_cast<uint8_t>(b.provenance | s.provenance);
                    bus_marks[sd.bus].add(s);
                    b.watermarked = bus_marks[sd.bus].marked();
                    b.sub_flags = static_cast<uint8_t>(b.sub_flags | s.sub_flags);
                    merge_singers(b.singers, s.singers);
                }
                for (size_t i = 0; i < buses_.size(); ++i) if (!busbuf[i].empty()) buses_[i].chain.process(busbuf[i], sr_, true);

                // 3b) bus-level sidechain ducking (e.g., kick ducking a reverb/pad bus)
                for (const Sc& sc : bus_sc_) {
                    StereoBuffer& tgt = busbuf[sc.target];
                    if (tgt.empty()) continue;
                    const StereoBuffer& key = buf[sc.trigger];
                    const size_t trig_off = off_of(sc.trigger);
                    Buffer kl(tgt.size(), 0.0f), kr(tgt.size(), 0.0f);
                    for (size_t j = 0; j < key.size() && trig_off + j < tgt.size(); ++j) {
                        kl[trig_off + j] = key.L[j];
                        kr[trig_off + j] = key.R[j];
                    }
                    Compressor c;
                    c.threshold_db = sc.s.threshold_db; c.ratio = sc.s.ratio; c.attack_ms = sc.s.attack_ms;
                    c.release_ms = sc.s.release_ms; c.knee_db = sc.s.knee_db; c.makeup_db = sc.s.makeup_db;
                    c.detector = Compressor::Detect::Peak; c.stereo_link = 1.0;
                    c.prepare(sr_);
                    c.process_sidechain(tgt.L.data(), tgt.R.data(), tgt.size(), kl.data(), kr.data());
                    tgt.sub_flags = static_cast<uint8_t>(tgt.sub_flags | SUB_FX);
                }

                // 4) sum & build aligned stems
                size_t total = 0;
                for (size_t i = 0; i < N; ++i) total = std::max(total, off_of(i) + buf[i].size());
                for (auto& b : busbuf) total = std::max(total, b.size());

                StemMixResult res;
                res.master = StereoBuffer(total);
                WatermarkMix marks;
                res.source_stems.reserve(N);
                res.bus_stems.reserve(buses_.size());

                for (size_t i = 0; i < N; ++i) {
                    const size_t off = off_of(i); const float g = srcs_[i].src.gain;
                    StereoBuffer stem(keep_stems ? total : 0);
                    for (size_t j = 0; j < buf[i].size(); ++j) {
                        const float sl = buf[i].L[j] * g;
                        const float sr_v = buf[i].R[j] * g;
                        if (keep_stems) { stem.L[off + j] = sl; stem.R[off + j] = sr_v; }
                        res.master.L[off + j] += sl;
                        res.master.R[off + j] += sr_v;
                    }
                    if (keep_stems) {
                        stem.provenance  = buf[i].provenance;
                        stem.watermarked = buf[i].watermarked;
                        stem.sub_flags   = buf[i].sub_flags;
                        stem.singers     = buf[i].singers;
                        res.source_stems.push_back({srcs_[i].src.name.empty() ? ("track_" + std::to_string(i + 1)) : srcs_[i].src.name, std::move(stem)});
                    }

                    res.master.provenance = static_cast<uint8_t>(res.master.provenance | buf[i].provenance);
                    marks.add(buf[i]);
                    res.master.sub_flags = static_cast<uint8_t>(res.master.sub_flags | buf[i].sub_flags);
                    merge_singers(res.master.singers, buf[i].singers);
                }
                for (size_t i = 0; i < busbuf.size(); ++i) {
                    StereoBuffer& b = busbuf[i];
                    StereoBuffer bstem(keep_stems ? total : 0);
                    for (size_t j = 0; j < b.size(); ++j) {
                        if (keep_stems) { bstem.L[j] = b.L[j]; bstem.R[j] = b.R[j]; }
                        res.master.L[j] += b.L[j];
                        res.master.R[j] += b.R[j];
                    }
                    if (keep_stems) {
                        bstem.provenance  = b.provenance;
                        bstem.watermarked = b.watermarked;
                        bstem.sub_flags   = b.sub_flags;
                        bstem.singers     = b.singers;
                        res.bus_stems.push_back({buses_[i].name.empty() ? ("bus_" + std::to_string(i + 1)) : buses_[i].name, std::move(bstem)});
                    }

                    res.master.provenance = static_cast<uint8_t>(res.master.provenance | b.provenance);
                    marks.add(b);
                    res.master.sub_flags = static_cast<uint8_t>(res.master.sub_flags | b.sub_flags);
                    merge_singers(res.master.singers, b.singers);
                }

                res.master.watermarked = marks.marked();

                // 5) master chain, then optional loudness mastering
                if (!master_.empty()) master_.process(res.master, sr_, true);
                if (do_mastering_) { report_ = fx::master(res.master, sr_, mastering_); res.master.sub_flags = static_cast<uint8_t>(res.master.sub_flags | SUB_FX); }
                return res;
            }

            struct Entry { Source src; Chain chain; bool in_front = false; };
            struct Bus   { std::string name; Chain chain; };
            struct Send  { size_t src, bus; float amount; bool post; };
            struct Sc    { size_t target, trigger; SidechainSettings s; };
            struct Voc   { size_t instrument, voice; Vocoder fx; };
            size_t off_of(size_t i) const { return static_cast<size_t>(std::llround(std::max(0.0, srcs_[i].src.start_sec) * sr_)); }

            int sr_;
            std::vector<Entry> srcs_;
            std::vector<Bus> buses_;
            std::vector<Send> sends_;
            std::vector<Voc> voc_;
            std::vector<Sc> sc_;
            std::vector<Sc> bus_sc_;
            SmartDuck room_{ 0.0 };
            Chain master_;
            MasterSettings mastering_; bool do_mastering_ = false; MasterReport report_;
        };
    }
}
