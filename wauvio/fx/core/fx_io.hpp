#pragma once
#include "fx_common.hpp"
#include "../../core/wav_reader.hpp"

namespace wauvio {
    namespace fx {
        struct AudioData {
            int sample_rate = 44100;
            std::vector<std::vector<float>> channels;
            uint8_t provenance = PROVENANCE_NONE;
            bool    watermarked = false;
            uint8_t sub_flags = SUB_NONE;
            std::vector<SingerTag> singers;
            size_t frames() const { return channels.empty() ? 0 : channels[0].size(); }
            StereoBuffer to_stereo(int target_sr = 0) const;
        };

        /// Read a WAV file of any channel count. See detail::read_wav_contents for the formats.
        inline AudioData read_wav(const std::string& path) {
            wauvio::detail::WavContents w = wauvio::detail::read_wav_contents(path, "read_wav");
            AudioData out;
            out.sample_rate = w.sample_rate;
            out.channels    = std::move(w.channels);
            out.provenance  = w.provenance;
            out.watermarked = w.watermarked;
            out.sub_flags   = w.sub_flags;
            out.singers     = std::move(w.singers);
            return out;
        }

        inline std::vector<float> resample_linear(const std::vector<float>& in, int from_sr, int to_sr) {
            if (from_sr <= 0 || to_sr <= 0 || from_sr == to_sr || in.empty()) return in;
            const double ratio = static_cast<double>(from_sr) / to_sr;
            const size_t n = static_cast<size_t>(std::floor(static_cast<double>(in.size()) / ratio));
            std::vector<float> out(n);
            for (size_t i = 0; i < n; ++i) {
                const double p = i * ratio; const size_t k = std::min(static_cast<size_t>(p), in.size() - 1); const float fr = static_cast<float>(p - k);
                const float a = in[k], b = (k + 1 < in.size()) ? in[k + 1] : in[k];
                out[i] = a + (b - a) * fr;
            }
            return out;
        }

        inline StereoBuffer AudioData::to_stereo(int target_sr) const {
            StereoBuffer sb;
            sb.provenance  = provenance;
            sb.watermarked = watermarked;
            sb.sub_flags   = sub_flags;
            sb.singers     = singers;
            if (channels.empty()) return sb;
            const bool rs = (target_sr > 0 && target_sr != sample_rate);
            sb.L = rs ? resample_linear(channels[0], sample_rate, target_sr) : channels[0];
            if (channels.size() >= 2) {
                sb.R = rs ? resample_linear(channels[1], sample_rate, target_sr) : channels[1];
            } else {
                sb.R = sb.L;
            }
            return sb;
        }

        inline StereoBuffer read_wav_stereo(const std::string& path, int target_sr = 0) {
            return read_wav(path).to_stereo(target_sr);
        }
    }
}
