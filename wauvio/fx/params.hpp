#pragma once

#include "../fx.hpp"

#include <string>
#include <vector>

namespace wauvio {
    namespace fx {

        /// A setting of an effect that may change while it plays: no clicks from its own side, no allocation.
        struct ParamRef {
            const char* name  = "";
            double      min   = 0.0;
            double      max   = 1.0;
            double*     value = nullptr;      ///< points into the effect
        };

        /// The settings of `e` that can be automated, by the name of their field. Settings that rebuild the effect, such as
        /// the size of a reverb or the time of a delay, are left out. Empty for effects that have none.
        inline std::vector<ParamRef> automatable_params(Effect& e) {
            if (auto* x = dynamic_cast<Utility*>(&e))
                return {{"gain_db", -60, 24, &x->gain_db}, {"pan", -1, 1, &x->pan}};
            if (auto* x = dynamic_cast<Compressor*>(&e))
                return {{"threshold_db", -60, 0, &x->threshold_db}, {"ratio", 1, 20, &x->ratio}, {"attack_ms", 0.1, 200, &x->attack_ms},
                        {"release_ms", 5, 1000, &x->release_ms}, {"makeup_db", -24, 24, &x->makeup_db}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<Gate*>(&e))
                return {{"threshold_db", -80, 0, &x->threshold_db}, {"range_db", -80, 0, &x->range_db}, {"release_ms", 5, 1000, &x->release_ms}};
            if (auto* x = dynamic_cast<Pump*>(&e))
                return {{"depth", 0, 1, &x->depth}, {"release_ms", 20, 1000, &x->release_ms}};
            if (auto* x = dynamic_cast<MultibandCompressor*>(&e))
                return {{"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<Saturator*>(&e))
                return {{"drive_db", 0, 36, &x->drive_db}, {"mix", 0, 1, &x->mix}, {"output_db", -24, 12, &x->output_db}};
            if (auto* x = dynamic_cast<Bitcrusher*>(&e))
                return {{"bits", 2, 24, &x->bits}, {"downsample", 1, 40, &x->downsample}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<Tremolo*>(&e))
                return {{"rate_hz", 0.05, 20, &x->rate_hz}, {"depth", 0, 1, &x->depth}};
            if (auto* x = dynamic_cast<AutoPan*>(&e))
                return {{"rate_hz", 0.02, 10, &x->rate_hz}, {"depth", 0, 1, &x->depth}};
            if (auto* x = dynamic_cast<StereoChorus*>(&e))
                return {{"rate_hz", 0.05, 8, &x->rate_hz}, {"depth_ms", 0, 10, &x->depth_ms}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<StereoDelay*>(&e))
                return {{"feedback", 0, 0.95, &x->feedback}, {"highcut_hz", 200, 18000, &x->highcut_hz}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<TempoSyncDelay*>(&e))
                return {{"feedback", 0, 0.95, &x->feedback}, {"damping_hz", 200, 18000, &x->damping_hz}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<StereoImager*>(&e))
                return {{"width", 0, 2, &x->width}, {"mid_gain_db", -24, 24, &x->mid_gain_db}, {"side_gain_db", -24, 24, &x->side_gain_db},
                        {"balance", -1, 1, &x->balance}};
            if (auto* x = dynamic_cast<FdnReverb*>(&e))
                return {{"decay_s", 0.1, 30, &x->decay_s}, {"damping_hz", 500, 18000, &x->damping_hz}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<ConvolutionReverb*>(&e))
                return {{"mix", 0, 1, &x->mix}, {"wet_gain_db", -40, 12, &x->wet_gain_db}};
            if (auto* x = dynamic_cast<ShimmerReverb*>(&e))
                return {{"shimmer", 0, 1, &x->shimmer}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<Tape*>(&e))
                return {{"drive_db", 0, 24, &x->drive_db}, {"tone_hz", 1000, 18000, &x->tone_hz}, {"output_db", -24, 12, &x->output_db}};
            if (auto* x = dynamic_cast<Vinyl*>(&e))
                return {{"crackle", 0, 1, &x->crackle}, {"tone_hz", 1000, 18000, &x->tone_hz}, {"output_db", -24, 12, &x->output_db}};
            if (auto* x = dynamic_cast<DeEsser*>(&e))
                return {{"amount_db", 0, 24, &x->amount_db}, {"threshold_db", -60, 0, &x->threshold_db}};
            if (auto* x = dynamic_cast<TransientShaper*>(&e))
                return {{"attack_db", -24, 24, &x->attack_db}, {"sustain_db", -24, 24, &x->sustain_db}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<SidechainDuck*>(&e))
                return {{"depth_db", 0, 48, &x->depth_db}, {"mix", 0, 1, &x->mix}};
            if (auto* x = dynamic_cast<TempoSyncMod*>(&e))
                return {{"depth", 0, 1, &x->depth}, {"base_cutoff_hz", 60, 12000, &x->base_cutoff_hz}, {"sweep_hz", 0, 16000, &x->sweep_hz},
                        {"resonance", 0.4, 12, &x->resonance}, {"mix", 0, 1, &x->mix}};
            return {};
        }

        /// One setting by name; `value` is null when the effect has no such setting to automate.
        inline ParamRef automatable_param(Effect& e, const std::string& name) {
            for (const auto& p : automatable_params(e)) if (name == p.name) return p;
            return {};
        }

    } // namespace fx
} // namespace wauvio
