#pragma once
// Hybrid Core + Spectral-Residual Engine for Yune V4.
//
// Core architecture:
//   - Rather than destroying a clean time-domain vocal tract through a lossy additive-cosine vocoder,
//     Yune V4 preserves the continuous, zero-buzz time-domain vocal core and uses the WVB2 spectral bank
//     to store per-unit *spectral-detail residual curves* (log|Target(f)| - log|Core(f)|) plus voicing/gain.
//   - When baked from V3, the residual is neutral (0 dB, zero regression); when baked from real human
//     recordings (Xeno V1 / V6), the exact same WVB2 pipeline imprints human vocal-tract color via
//     unity-gain minimum-phase overlap-add convolution.
//   - On top of the clean core, V4 applies a time-domain vocal realism stage: chest/body warmth,
//     Klatt-honk relief, intimate studio-mic presence/air, subtle 2nd-harmonic tube/cord warmth,
//     treated vocal-booth early reflections, and soft phrase breath intakes.
#include "bank.hpp"
#include "../yune-v3/expr.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace wauvio {
    namespace vocal {
        namespace v4 {

            struct PitchView {
                const float* midi = nullptr;
                size_t n = 0;
                double rate = 1000.0;
                double at(double sec) const {
                    if (!n) return 60.0;
                    const double x = sec * rate;
                    if (x <= 0.0) return midi[0];
                    const size_t i = size_t(x);
                    if (i + 1 >= n) return midi[n - 1];
                    const double f = x - double(i);
                    return double(midi[i]) + double(midi[i + 1] - midi[i]) * f;
                }
            };

            inline double midi_to_hz(double m) { return 440.0 * std::pow(2.0, (m - 69.0) / 12.0); }

            namespace hnm_detail {
                constexpr double TWO_PI = 6.28318530717958647692;

                inline void fft(std::vector<double>& re, std::vector<double>& im, bool inverse = false) {
                    const size_t n = re.size();
                    for (size_t i = 1, j = 0; i < n; ++i) {
                        size_t bit = n >> 1;
                        for (; j & bit; bit >>= 1) j ^= bit;
                        j ^= bit;
                        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
                    }
                    const double sign = inverse ? 1.0 : -1.0;
                    for (size_t len = 2; len <= n; len <<= 1) {
                        const double ang = sign * TWO_PI / double(len);
                        const double wr = std::cos(ang), wi = std::sin(ang);
                        for (size_t i = 0; i < n; i += len) {
                            double cr = 1.0, ci = 0.0;
                            for (size_t k = 0; k < len / 2; ++k) {
                                const size_t u = i + k, v = i + k + len / 2;
                                const double xr = re[v] * cr - im[v] * ci;
                                const double xi = re[v] * ci + im[v] * cr;
                                re[v] = re[u] - xr; im[v] = im[u] - xi;
                                re[u] += xr;        im[u] += xi;
                                const double nr = cr * wr - ci * wi;
                                ci = cr * wi + ci * wr; cr = nr;
                            }
                        }
                    }
                    if (inverse) {
                        const double inv = 1.0 / double(n);
                        for (size_t i = 0; i < n; ++i) { re[i] *= inv; im[i] *= inv; }
                    }
                }

                struct Rng {
                    uint32_t s;
                    explicit Rng(uint32_t seed = 0x517CC1B7u) : s(seed * 2654435761u + 0x9E3779B9u) {}
                    uint32_t next() {
                        uint32_t z = (s += 0x9E3779B9u);
                        z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
                        z = (z ^ (z >> 13)) * 0xC2B2AE35u;
                        return z ^ (z >> 16);
                    }
                    double uniform01() { return double(next() >> 8) * (1.0 / 16777216.0); }
                    double signed01()  { return uniform01() * 2.0 - 1.0; }
                };

                inline float sample_mel_curve(const std::vector<float>& vals, float hz, float m0, float m1) {
                    const size_t n = vals.size();
                    if (n == 0) return 0.f;
                    if (n == 1) return vals[0];
                    const double m = hz_to_mel(hz);
                    const double u = (m - double(m0)) / std::max(1e-6, double(m1 - m0)) * double(n - 1);
                    if (u <= 0.0) return vals.front();
                    if (u >= double(n - 1)) return vals.back();
                    const size_t i = size_t(u);
                    const float f = float(u - double(i));
                    return vals[i] + (vals[i + 1] - vals[i]) * f;
                }

                struct Biquad {
                    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
                    double z1 = 0.0, z2 = 0.0;

                    void set_peaking(double sr, double f0, double q, double db_gain) {
                        const double A = std::pow(10.0, db_gain / 40.0);
                        const double w0 = TWO_PI * std::min(0.45 * sr, std::max(20.0, f0)) / sr;
                        const double cw = std::cos(w0), sw = std::sin(w0);
                        const double alpha = sw / (2.0 * std::max(0.1, q));
                        const double a0 = 1.0 + alpha / A;
                        b0 = (1.0 + alpha * A) / a0;
                        b1 = (-2.0 * cw) / a0;
                        b2 = (1.0 - alpha * A) / a0;
                        a1 = (-2.0 * cw) / a0;
                        a2 = (1.0 - alpha / A) / a0;
                    }
                    void set_high_shelf(double sr, double f0, double slope, double db_gain) {
                        const double A = std::pow(10.0, db_gain / 40.0);
                        const double w0 = TWO_PI * std::min(0.45 * sr, std::max(20.0, f0)) / sr;
                        const double cw = std::cos(w0), sw = std::sin(w0);
                        const double alpha = sw / 2.0 * std::sqrt(std::max(0.01, (A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0));
                        const double two_sa = 2.0 * std::sqrt(A) * alpha;
                        const double a0 = (A + 1.0) - (A - 1.0) * cw + two_sa;
                        b0 = (A * ((A + 1.0) + (A - 1.0) * cw + two_sa)) / a0;
                        b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0;
                        b2 = (A * ((A + 1.0) + (A - 1.0) * cw - two_sa)) / a0;
                        a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0;
                        a2 = ((A + 1.0) - (A - 1.0) * cw - two_sa) / a0;
                    }
                    void set_bandpass(double sr, double f0, double q) {
                        const double w0 = TWO_PI * std::min(0.45 * sr, std::max(20.0, f0)) / sr;
                        const double cw = std::cos(w0), sw = std::sin(w0);
                        const double alpha = sw / (2.0 * std::max(0.1, q));
                        const double a0 = 1.0 + alpha;
                        b0 = alpha / a0; b1 = 0.0; b2 = -alpha / a0;
                        a1 = (-2.0 * cw) / a0; a2 = (1.0 - alpha) / a0;
                    }
                    double tick(double x) {
                        const double y = b0 * x + z1;
                        z1 = b1 * x - a1 * y + z2;
                        z2 = b2 * x - a2 * y;
                        return y;
                    }
                };
            } // namespace hnm_detail

            // Analyzes an audio clip into compact mel-spaced spectral frames (used by WVB2 baking and
            // future human-sample spectral-residual extraction).
            inline std::vector<SpecFrame> analyze_unit(const std::vector<float>& audio, uint32_t sr, uint32_t hop,
                                                       double f0_hz, uint32_t n_bins = WVB_DEFAULT_BINS,
                                                       uint32_t n_ap = WVB_DEFAULT_AP,
                                                       float fmin_hz = WVB_FMIN_HZ, float fmax_hz = WVB_FMAX_HZ) {
                std::vector<SpecFrame> frames;
                if (audio.empty() || sr == 0 || hop == 0 || !std::isfinite(f0_hz) || f0_hz <= 0.0) return frames;

                const size_t N = 2048;
                const size_t half = N / 2;
                const double bin_hz = double(sr) / double(N);
                std::vector<double> win(N);
                double win_energy = 0.0;
                for (size_t i = 0; i < N; ++i) {
                    win[i] = 0.5 * (1.0 - std::cos(hnm_detail::TWO_PI * double(i) / double(N - 1)));
                    win_energy += win[i] * win[i];
                }
                const double norm_fft = std::sqrt(2.0 / std::max(1.0, win_energy));
                const std::vector<float> env_f = make_mel_freqs(n_bins, fmin_hz, fmax_hz);
                const std::vector<float> ap_f  = make_mel_freqs(n_ap, fmin_hz, fmax_hz);
                const size_t n_frames = std::max<size_t>(1, (audio.size() + hop / 2) / hop);
                frames.resize(n_frames);

                std::vector<double> re(N), im(N), mag(half + 1), v_scratch;
                for (size_t fi = 0; fi < n_frames; ++fi) {
                    const long center = long(fi * hop + hop / 2);
                    double e2 = 0.0;
                    for (size_t i = 0; i < N; ++i) {
                        const long idx = center - long(half) + long(i);
                        const double s = (idx >= 0 && idx < long(audio.size())) ? double(audio[size_t(idx)]) : 0.0;
                        const double ws = s * win[i];
                        re[i] = ws; im[i] = 0.0;
                        e2 += ws * ws;
                    }
                    const double rms = std::sqrt(e2 / std::max(1.0, win_energy));
                    hnm_detail::fft(re, im, false);
                    for (size_t k = 0; k <= half; ++k)
                        mag[k] = std::sqrt(re[k] * re[k] + im[k] * im[k]) * norm_fft;

                    auto local_peak = [&](double hz, double rad_hz) {
                        const long k0 = std::max<long>(1, long(std::floor((hz - rad_hz) / bin_hz)));
                        const long k1 = std::min<long>(long(half), long(std::ceil((hz + rad_hz) / bin_hz)));
                        double mx = 0.0;
                        for (long k = k0; k <= k1; ++k) mx = std::max(mx, mag[size_t(k)]);
                        return mx;
                    };
                    auto local_valley_p2 = [&](double hz, double rad_hz) {
                        const long k0 = std::max<long>(1, long(std::floor((hz - rad_hz) / bin_hz)));
                        const long k1 = std::min<long>(long(half), long(std::ceil((hz + rad_hz) / bin_hz)));
                        v_scratch.clear();
                        for (long k = k0; k <= k1; ++k) v_scratch.push_back(mag[size_t(k)] * mag[size_t(k)]);
                        if (v_scratch.empty()) return 0.0;
                        const size_t mid = v_scratch.size() / 2;
                        std::nth_element(v_scratch.begin(), v_scratch.begin() + std::ptrdiff_t(mid), v_scratch.end());
                        return v_scratch[mid] / 0.69314718056;
                    };

                    double h_sum = 0.0, v_sum = 0.0;
                    const double rad = std::max(bin_hz * 1.1, 0.22 * f0_hz);
                    const double v_rad = std::max(bin_hz, 0.12 * f0_hz);
                    const double bins_per_h = std::max(1.5, f0_hz / bin_hz);
                    for (int h = 1; h <= 6; ++h) {
                        const double fh = f0_hz * double(h);
                        if (fh + 0.5 * f0_hz >= 0.45 * double(sr)) break;
                        const double pk = local_peak(fh, rad);
                        const double vp2 = local_valley_p2(fh + 0.5 * f0_hz, v_rad);
                        h_sum += std::max(0.0, 1.5 * pk * pk - 1.5 * vp2);
                        v_sum += vp2 * bins_per_h;
                    }
                    const double hnr_ratio = h_sum / (h_sum + v_sum + 1e-12);
                    const float voicing = rms > 1e-4 ? float(std::max(0.0, std::min(1.0, (hnr_ratio - 0.25) / 0.45))) : 0.f;

                    SpecFrame fr;
                    fr.env.resize(n_bins, 0.f);
                    fr.ap.resize(n_ap, 0.f);
                    fr.voicing = voicing;
                    fr.gain = float(rms);

                    int first_valid = -1;
                    for (uint32_t b = 0; b < n_ap; ++b) {
                        if (voicing < 0.05f) { fr.ap[b] = 1.f; continue; }
                        const double f_lo = b == 0 ? double(fmin_hz) : 0.5 * (double(ap_f[b - 1]) + double(ap_f[b]));
                        const double f_hi = b + 1 == n_ap ? double(fmax_hz) : 0.5 * (double(ap_f[b]) + double(ap_f[b + 1]));
                        double hb = 0.0, vb = 0.0; int cnt = 0;
                        const int h0 = std::max(1, int(std::ceil(f_lo / f0_hz)));
                        const int h1 = std::min(int(std::floor(std::min(f_hi, 0.45 * double(sr)) / f0_hz)), h0 + 24);
                        for (int h = h0; h <= h1; ++h) {
                            const double fh = f0_hz * double(h);
                            const double pk = local_peak(fh, rad);
                            const double vp2 = local_valley_p2(fh + 0.5 * f0_hz, v_rad);
                            hb += std::max(0.0, 1.5 * pk * pk - 1.5 * vp2);
                            vb += vp2 * bins_per_h;
                            ++cnt;
                        }
                        if (cnt == 0) {
                            fr.ap[b] = b > 0 ? fr.ap[b - 1] : -1.f;
                        } else {
                            const double raw_ap = vb / (hb + vb + 1e-12);
                            const double ap_v = std::min(1.0, std::max(0.0, raw_ap));
                            fr.ap[b] = float(1.0 - double(voicing) * (1.0 - ap_v));
                            if (first_valid < 0) first_valid = int(b);
                        }
                    }
                    if (voicing >= 0.05f) {
                        const float fv = first_valid >= 0 ? fr.ap[size_t(first_valid)] : 0.f;
                        for (uint32_t b = 0; b < n_ap; ++b) if (fr.ap[b] < 0.f) fr.ap[b] = fv;
                    }

                    const double scale = rms > 1e-6 ? (1.0 / rms) : 0.0;
                    for (uint32_t b = 0; b < n_bins; ++b) {
                        const double fc = double(env_f[b]);
                        const double bw = std::max(bin_hz * 1.5, 0.5 * ((b + 1 < n_bins ? double(env_f[b + 1]) : double(fmax_hz)) - (b > 0 ? double(env_f[b - 1]) : double(fmin_hz))));
                        const long k0 = std::max<long>(1, long(std::floor((fc - bw) / bin_hz)));
                        const long k1 = std::min<long>(long(half), long(std::ceil((fc + bw) / bin_hz)));
                        double p2 = 0.0; long c = 0;
                        for (long k = k0; k <= k1; ++k) { p2 += mag[size_t(k)] * mag[size_t(k)]; ++c; }
                        const double amp_v = c > 0 ? std::sqrt(p2 / double(c)) : 0.0;
                        fr.env[b] = float(std::log(std::max(1e-5, amp_v * scale)));
                    }
                    frames[fi] = std::move(fr);
                }
                return frames;
            }

            // Converts raw spectral frames into spectral-detail residual frames relative to a reference
            // (log|target| - log|ref|, clamped to +-12 dB). When target == ref (V3-baked bank), env == 0.0.
            inline std::vector<SpecFrame> make_residual_frames(const std::vector<SpecFrame>& target,
                                                               const std::vector<SpecFrame>& ref) {
                std::vector<SpecFrame> out = target;
                for (size_t fi = 0; fi < out.size(); ++fi) {
                    const size_t ri = ref.empty() ? 0 : std::min(ref.size() - 1, fi);
                    for (size_t b = 0; b < out[fi].env.size(); ++b) {
                        const float rv = (!ref.empty() && b < ref[ri].env.size()) ? ref[ri].env[b] : out[fi].env[b];
                        const float delta = out[fi].env[b] - rv;
                        out[fi].env[b] = std::max(-1.38f, std::min(1.38f, delta)); // +-12 dB log-amplitude residual
                    }
                }
                return out;
            }

            // Minimal RIFF WAV reader (16-bit PCM or 32-bit IEEE float, mono or stereo downmixed) for human vowel imprinting.
            inline bool read_wav_mono(const std::string& path, std::vector<float>& out, uint32_t& out_sr) {
                std::ifstream f(path, std::ios::binary);
                if (!f) return false;
                auto rd16 = [&](uint16_t& v) { f.read(reinterpret_cast<char*>(&v), 2); return bool(f); };
                auto rd32 = [&](uint32_t& v) { f.read(reinterpret_cast<char*>(&v), 4); return bool(f); };
                char riff[4], wave[4]; uint32_t fsz = 0;
                if (!f.read(riff, 4) || !rd32(fsz) || !f.read(wave, 4)) return false;
                if (std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(wave, "WAVE", 4) != 0) return false;
                uint16_t fmt = 0, ch = 0, bps = 0; uint32_t sr = 0;
                bool have_fmt = false;
                while (f) {
                    char id[4]; uint32_t sz = 0;
                    if (!f.read(id, 4) || !rd32(sz)) break;
                    if (std::memcmp(id, "fmt ", 4) == 0 && sz >= 16) {
                        uint32_t br = 0; uint16_t ba = 0;
                        rd16(fmt); rd16(ch); rd32(sr); rd32(br); rd16(ba); rd16(bps);
                        if (sz > 16) f.seekg(sz - 16, std::ios::cur);
                        have_fmt = (fmt == 1 || fmt == 3) && (ch == 1 || ch == 2) && sr >= 8000;
                    } else if (std::memcmp(id, "data", 4) == 0 && have_fmt) {
                        const size_t bytes_per_samp = bps / 8;
                        if (bytes_per_samp == 0) return false;
                        const size_t n_frames = sz / (bytes_per_samp * ch);
                        out.resize(n_frames);
                        if (fmt == 1 && bps == 16) {
                            std::vector<int16_t> raw(n_frames * ch);
                            f.read(reinterpret_cast<char*>(raw.data()), std::streamsize(raw.size() * 2));
                            for (size_t i = 0; i < n_frames; ++i)
                                out[i] = ch == 1 ? float(raw[i]) / 32768.f : 0.5f * (float(raw[2 * i]) + float(raw[2 * i + 1])) / 32768.f;
                        } else if (fmt == 3 && bps == 32) {
                            std::vector<float> raw(n_frames * ch);
                            f.read(reinterpret_cast<char*>(raw.data()), std::streamsize(raw.size() * 4));
                            for (size_t i = 0; i < n_frames; ++i)
                                out[i] = ch == 1 ? raw[i] : 0.5f * (raw[2 * i] + raw[2 * i + 1]);
                        } else {
                            return false;
                        }
                        out_sr = sr;
                        return !out.empty();
                    } else {
                        f.seekg(sz + (sz & 1u), std::ios::cur);
                    }
                }
                return false;
            }

            // Extracts a pitch-independent smooth mel log-amplitude envelope from an audio clip (e.g. human vowel sample).
            inline std::vector<float> compute_smooth_mel_envelope(const std::vector<float>& audio, uint32_t sr,
                                                                  uint32_t n_bins = WVB_DEFAULT_BINS,
                                                                  float fmin_hz = WVB_FMIN_HZ, float fmax_hz = WVB_FMAX_HZ) {
                std::vector<float> env(n_bins, 0.f);
                if (audio.size() < 512 || sr == 0) return env;
                const size_t N = 2048, half = N / 2, hop = 512;
                const double bin_hz = double(sr) / double(N);
                std::vector<double> win(N);
                for (size_t i = 0; i < N; ++i) win[i] = 0.5 * (1.0 - std::cos(hnm_detail::TWO_PI * double(i) / double(N - 1)));
                const auto env_f = make_mel_freqs(n_bins, fmin_hz, fmax_hz);

                // Find peak frame RMS so silence at start/end is ignored
                double peak_rms = 0.0;
                for (size_t pos = 0; pos + N <= audio.size(); pos += hop) {
                    double e2 = 0.0;
                    for (size_t i = 0; i < N; ++i) { const double s = audio[pos + i] * win[i]; e2 += s * s; }
                    peak_rms = std::max(peak_rms, std::sqrt(e2 / double(N)));
                }
                if (peak_rms < 1e-5) return env;

                std::vector<double> re(N), im(N), acc(n_bins, 0.0);
                size_t used = 0;
                for (size_t pos = 0; pos + N <= audio.size(); pos += hop) {
                    double e2 = 0.0;
                    for (size_t i = 0; i < N; ++i) { re[i] = double(audio[pos + i]) * win[i]; im[i] = 0.0; e2 += re[i] * re[i]; }
                    const double rms = std::sqrt(e2 / double(N));
                    if (rms < 0.25 * peak_rms) continue;
                    hnm_detail::fft(re, im, false);
                    for (uint32_t b = 0; b < n_bins; ++b) {
                        const double fc = double(env_f[b]);
                        const double bw = std::max(bin_hz * 2.5, 0.75 * ((b + 1 < n_bins ? double(env_f[b + 1]) : double(fmax_hz)) - (b > 0 ? double(env_f[b - 1]) : double(fmin_hz))));
                        const long k0 = std::max<long>(1, long(std::floor((fc - bw) / bin_hz)));
                        const long k1 = std::min<long>(long(half), long(std::ceil((fc + bw) / bin_hz)));
                        double p2 = 0.0; long c = 0;
                        for (long k = k0; k <= k1; ++k) { p2 += re[size_t(k)] * re[size_t(k)] + im[size_t(k)] * im[size_t(k)]; ++c; }
                        const double a = c > 0 ? std::sqrt(p2 / double(c)) / (rms * double(N)) : 0.0;
                        acc[b] += std::log(std::max(1e-5, a));
                    }
                    ++used;
                }
                if (used == 0) return env;
                for (uint32_t b = 0; b < n_bins; ++b) env[b] = float(acc[b] / double(used));
                // Gentle 5-tap binomial smoothing across mel bins to keep only smooth vocal-tract timbre color
                std::vector<float> sm(n_bins, 0.f);
                for (uint32_t b = 0; b < n_bins; ++b) {
                    auto at = [&](int idx) { return env[size_t(std::max(0, std::min(int(n_bins) - 1, idx)))]; };
                    sm[b] = (at(int(b) - 2) + 4.f * at(int(b) - 1) + 6.f * at(int(b)) + 4.f * at(int(b) + 1) + at(int(b) + 2)) / 16.f;
                }
                return sm;
            }

            inline void accum_spec_frame(SpecFrame& dst, float& w_sum, const SpecFrame& src, float w) {
                if (w <= 0.f) return;
                if (w_sum <= 0.f) {
                    dst.env.assign(src.env.size(), 0.f);
                    dst.ap.assign(src.ap.size(), 0.f);
                    dst.voicing = 0.f;
                    dst.gain = 0.f;
                }
                for (size_t i = 0; i < src.env.size(); ++i) dst.env[i] += src.env[i] * w;
                for (size_t i = 0; i < src.ap.size(); ++i)  dst.ap[i]  += src.ap[i] * w;
                dst.voicing += src.voicing * w;
                dst.gain    += src.gain * w;
                w_sum += w;
            }
            inline void finish_spec_frame(SpecFrame& dst, float w_sum) {
                if (w_sum <= 1e-6f) return;
                const float inv = 1.f / w_sum;
                for (float& v : dst.env) v *= inv;
                for (float& v : dst.ap)  v = std::max(0.f, std::min(1.f, v * inv));
                dst.voicing = std::max(0.f, std::min(1.f, dst.voicing * inv));
                if (w_sum > 1.f) dst.gain *= inv;
            }

            struct RealismParams {
                float realism_amount  = 1.0f;   // 0 = pure V3 + WVB2 residual, 1 = full studio vocal realism
                float residual_amount = 1.0f;   // strength of WVB2 spectral-detail residual EQ imprint
                float room_air        = 0.065f; // subtle treated vocal-booth early reflections (0 = dry)
                bool  phrase_breath   = true;   // soft vocal breath intakes before phrases
            };

            // Hybrid Core + Spectral-Residual Realism Processor.
            // Applies WVB2 minimum-phase spectral-residual filtering (bit-transparent when env == 0)
            // followed by clean time-domain acoustic vocal realism (chest warmth, Klatt-honk relief,
            // studio-mic air, gentle 2nd-harmonic warmth, and treated vocal-booth early reflections).
            class HybridRealismProcessor {
            public:
                HybridRealismProcessor(const WvbBank* bank, double sr, uint32_t seed = 0xA17E5u)
                    : bank_(bank), sr_(sr), rng_(seed) {
                    if (bank_) {
                        hop_ = bank_->hop_samples();
                        fmin_ = bank_->head().fmin_hz;
                        fmax_ = bank_->head().fmax_hz;
                        m0_ = float(hz_to_mel(fmin_));
                        m1_ = float(hz_to_mel(fmax_));
                    }
                }

                // Adds a soft, realistic vocal breath intake centered in [t_start, t_end].
                void add_breath_intake(std::vector<float>& buf, double t_start, double t_end, float level) {
                    if (t_end <= 0.0 || t_end <= t_start || level <= 1e-6f) return;
                    const size_t i0 = size_t(std::max(0.0, t_start) * sr_);
                    const size_t i1 = std::min(buf.size(), size_t(t_end * sr_));
                    if (i1 <= i0 + 32) return;

                    hnm_detail::Biquad bp1, bp2;
                    bp1.set_bandpass(sr_, 1650.0, 1.3);
                    bp2.set_bandpass(sr_, 3400.0, 1.6);
                    const double len = double(i1 - i0);
                    double lp = 0.0;
                    for (size_t i = i0; i < i1; ++i) {
                        const double u = double(i - i0) / len;
                        // Smooth asymmetric breath swell (gentler inhale rise, soft taper into onset)
                        const double s = std::sin(3.141592653589793 * std::pow(u, 0.85));
                        const double env = s * s;
                        const double wn = rng_.signed01();
                        lp = 0.72 * lp + 0.28 * wn;
                        const double shaped = 0.65 * bp1.tick(wn) + 0.45 * bp2.tick(wn) + 0.18 * lp;
                        buf[i] += float(shaped * env * double(level));
                    }
                }

                // Applies WVB2 spectral-detail residual convolution + time-domain vocal realism to `audio`.
                void process(std::vector<float>& audio, const std::vector<SpecFrame>& residual_timeline,
                             const RealismParams& rp, const PitchView* pitch = nullptr) {
                    if (audio.empty()) return;

                    // Measure dry RMS for fair loudness matching at the end
                    double dry_e2 = 0.0;
                    for (float x : audio) dry_e2 += double(x) * double(x);
                    const double dry_rms = std::sqrt(dry_e2 / double(audio.size()));

                    // --- Stage 1: Minimum-phase WVB2 Spectral-Detail Residual Convolver ---
                    // Check if any frame actually has a non-trivial spectral residual (> 0.015 log-amp ~ 0.13 dB).
                    bool has_residual = false;
                    if (bank_ && rp.residual_amount > 1e-4f && !residual_timeline.empty()) {
                        for (const auto& fr : residual_timeline) {
                            for (float v : fr.env) {
                                if (std::fabs(v) > 0.015f) { has_residual = true; break; }
                            }
                            if (has_residual) break;
                        }
                    }

                    if (has_residual) {
                        constexpr size_t N = 512;
                        constexpr size_t nhop = N / 4; // 75% overlap Hann -> sum(w) == 2.0 -> exact unity gain!
                        constexpr size_t half = N / 2;
                        const double bin_hz = sr_ / double(N);
                        std::vector<double> win(N), re(N), im(N), mp_re(N), mp_im(N);
                        for (size_t i = 0; i < N; ++i)
                            win[i] = 0.5 * (1.0 - std::cos(hnm_detail::TWO_PI * double(i) / double(N - 1)));

                        std::vector<float> filtered(audio.size(), 0.f);
                        const double hop_s = double(hop_) / double(bank_->sample_rate());
                        for (size_t pos = 0; pos < audio.size(); pos += nhop) {
                            const double t_mid = (double(pos) + 0.5 * double(N)) / sr_;
                            const size_t fi = std::min(residual_timeline.size() - 1, size_t(std::max(0.0, t_mid / hop_s)));
                            const SpecFrame& fr = residual_timeline[fi];

                            for (size_t i = 0; i < N; ++i) {
                                const size_t idx = pos + i;
                                re[i] = (idx < audio.size() ? double(audio[idx]) : 0.0) * win[i];
                                im[i] = 0.0;
                            }
                            hnm_detail::fft(re, im, false);

                            // Compute minimum-phase response of the WVB2 spectral residual
                            for (size_t k = 0; k <= half; ++k) {
                                const double fk = std::max(double(fmin_), double(k) * bin_hz);
                                const double ld = double(hnm_detail::sample_mel_curve(fr.env, float(fk), m0_, m1_)) * double(rp.residual_amount);
                                mp_re[k] = std::max(-1.38, std::min(1.38, ld));
                                mp_im[k] = 0.0;
                                if (k > 0 && k < half) { mp_re[N - k] = mp_re[k]; mp_im[N - k] = 0.0; }
                            }
                            hnm_detail::fft(mp_re, mp_im, true);
                            for (size_t q = 1; q < half; ++q) { mp_re[q] *= 2.0; mp_im[q] = 0.0; }
                            for (size_t q = half + 1; q < N; ++q) { mp_re[q] = 0.0; mp_im[q] = 0.0; }
                            mp_im[0] = 0.0; mp_im[half] = 0.0;
                            hnm_detail::fft(mp_re, mp_im, false);

                            for (size_t k = 0; k <= half; ++k) {
                                const double g = std::exp(mp_re[k]);
                                const double ph = mp_im[k];
                                const double cr = g * std::cos(ph), ci = g * std::sin(ph);
                                const double yr = re[k] * cr - im[k] * ci;
                                const double yi = re[k] * ci + im[k] * cr;
                                re[k] = yr; im[k] = yi;
                                if (k > 0 && k < half) { re[N - k] = yr; im[N - k] = -yi; }
                            }
                            hnm_detail::fft(re, im, true);
                            // 75%-overlap Hann analysis window sums to 2.0 => multiply by 0.5 for exact unity gain
                            for (size_t i = 0; i < N && pos + i < audio.size(); ++i)
                                filtered[pos + i] += float(re[i] * 0.5);
                        }
                        audio.swap(filtered);
                    }

                    // --- Stage 2: Time-Domain Acoustic Vocal Realism ---
                    const double amt = std::max(0.0, std::min(1.5, double(rp.realism_amount)));
                    if (amt <= 1e-4) return;

                    // 2a. Studio vocal-tract EQ polish:
                    //   - Chest/body warmth (+1.6 dB @ 240 Hz)
                    //   - Klatt-synth mid-honk relief (-1.5 dB @ 1180 Hz)
                    //   - Intimate vocal presence (+1.4 dB @ 3400 Hz) & silky mic air (+1.6 dB shelf @ 8200 Hz)
                    hnm_detail::Biquad eq_body, eq_honk, eq_pres, eq_air;
                    eq_body.set_peaking(sr_, 240.0,  0.85,  1.6 * amt);
                    eq_honk.set_peaking(sr_, 1180.0, 1.40, -1.5 * amt);
                    eq_pres.set_peaking(sr_, 3400.0, 1.00,  1.4 * amt);
                    eq_air.set_high_shelf(sr_, 8200.0, 0.70, 1.6 * amt);

                    // 2b. Gentle dynamic sibilant de-esser (6.8 kHz sidechain, ducks only harsh /s,sh,ts/ peaks)
                    //     + subtle 2nd-harmonic vocal-cord / condenser-mic warmth + vibrato-linked AM swell
                    hnm_detail::Biquad sib_bp;
                    sib_bp.set_bandpass(sr_, 6800.0, 1.25);
                    const double att_a = std::exp(-1.0 / std::max(1.0, 0.002 * sr_));
                    const double rel_a = std::exp(-1.0 / std::max(1.0, 0.035 * sr_));
                    const double deess_thresh = std::max(0.015, 0.42 * dry_rms);
                    double sib_env = 0.0;

                    // Track slow pitch baseline (~220 ms) to extract instantaneous vibrato deviation for natural AM
                    const double p_lp_a = std::exp(-1.0 / std::max(1.0, 0.220 * sr_));
                    double p_base = (pitch && pitch->n > 0) ? pitch->at(0.0) : 64.0;

                    const double sat = 0.015 * amt;
                    double dcx = 0.0, dcy = 0.0;
                    for (size_t i = 0; i < audio.size(); ++i) {
                        double x = double(audio[i]);
                        x = eq_air.tick(eq_pres.tick(eq_honk.tick(eq_body.tick(x))));

                        // Subtractive high-band de-esser: leaves vowels 100% untouched, tames sharp /s,sh/ up to -4.5 dB
                        const double sib = sib_bp.tick(x);
                        const double a_sib = std::fabs(sib);
                        sib_env = (a_sib > sib_env ? att_a : rel_a) * sib_env + (1.0 - (a_sib > sib_env ? att_a : rel_a)) * a_sib;
                        if (sib_env > deess_thresh) {
                            const double over = (sib_env - deess_thresh) / (sib_env + 1e-9);
                            const double cut = std::min(0.42, 0.65 * over) * amt;
                            x -= cut * sib;
                        }

                        // Vibrato-linked subtle AM (~0.6 dB swell in sync with real vocal vibrato)
                        if (pitch && pitch->n > 0) {
                            const double m = pitch->at(double(i) / sr_);
                            p_base = p_lp_a * p_base + (1.0 - p_lp_a) * m;
                            const double vib = std::max(-0.8, std::min(0.8, m - p_base));
                            // Only engage gently for genuine vibrato excursions (< 0.8 st, ignore big note jumps)
                            if (std::fabs(m - p_base) < 1.2)
                                x *= (1.0 + 0.065 * amt * vib);
                        }

                        // Gentle asymmetric soft warmth (< -36 dB THD, completely clean)
                        const double w = x + sat * (x * x) - (0.5 * sat) * (x * x * x);
                        const double y = w - dcx + 0.996 * dcy;
                        dcx = w; dcy = y;
                        audio[i] = float(y);
                    }

                    // 2c. Ultra-clean treated vocal-booth early reflections (6 prime-spaced taps, 7..29 ms, LP @ 4.2 kHz)
                    const double room = std::max(0.0, std::min(0.25, double(rp.room_air) * amt));
                    if (room > 1e-4) {
                        static constexpr double tap_ms[6] = { 7.3, 11.7, 15.9, 20.4, 24.8, 29.1 };
                        static constexpr double tap_g[6]  = { 0.34, -0.28, 0.24, -0.20, 0.16, -0.13 };
                        size_t dly[6];
                        size_t max_d = 1;
                        for (int t = 0; t < 6; ++t) {
                            dly[t] = std::max<size_t>(1, size_t(std::llround(tap_ms[t] * 0.001 * sr_)));
                            max_d = std::max(max_d, dly[t]);
                        }
                        std::vector<double> ring(max_d + 2, 0.0);
                        size_t wp = 0;
                        const double lp_a = std::exp(-hnm_detail::TWO_PI * 4200.0 / sr_);
                        double lp_s = 0.0;
                        const size_t rsz = ring.size();
                        for (size_t i = 0; i < audio.size(); ++i) {
                            const double x = double(audio[i]);
                            ring[wp] = x;
                            double er = 0.0;
                            for (int t = 0; t < 6; ++t) {
                                const size_t rp_idx = (wp >= dly[t]) ? (wp - dly[t]) : (wp + rsz - dly[t]);
                                er += tap_g[t] * ring[rp_idx];
                            }
                            lp_s = (1.0 - lp_a) * er + lp_a * lp_s;
                            audio[i] = float(x + room * lp_s);
                            if (++wp >= rsz) wp = 0;
                        }
                    }

                    // 2d. Match processed RMS cleanly back to dry RMS so A/B levels stay identical
                    double wet_e2 = 0.0;
                    for (float x : audio) wet_e2 += double(x) * double(x);
                    const double wet_rms = std::sqrt(wet_e2 / double(audio.size()));
                    if (dry_rms > 1e-6 && wet_rms > 1e-6) {
                        const float g = float(dry_rms / wet_rms);
                        for (float& x : audio) x *= g;
                    }
                }

            private:
                const WvbBank* bank_ = nullptr;
                double sr_ = 44100.0;
                uint32_t hop_ = 220;
                float fmin_ = WVB_FMIN_HZ, fmax_ = WVB_FMAX_HZ, m0_ = 0.f, m1_ = 1.f;
                hnm_detail::Rng rng_;
            };

        }
    }
}
