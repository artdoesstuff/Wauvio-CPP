#pragma once

// =============================================================================
//  Wauvio Retune — Melovio Studio (.mvc) Interoperability Bridge
//  Namespace: wauvio::retune
//
//  Optional companion header linking wauvio::retune with melovio::format::MvcVoice
//  (.mvc Cask binary derived voicebanks). Include this when building Melovio
//  Studio voice designer tools or saving/loading .mvc files alongside .wvc.
// =============================================================================

#include "../retune.hpp"
#include "../melovio/mvc_resolver.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace wauvio {
    namespace retune {

        /// Derives sensible Melovio post-processing defaults (vocal FX & mic color)
        /// matching a voice's high-level traits.
        inline melovio::format::MvcPostDefaults derive_mvc_post_defaults(const VoiceTraits& raw_traits) {
            const VoiceTraits t = sanitize_traits(raw_traits);
            melovio::format::MvcPostDefaults post;
            if (t.breathiness > 0.52f) {
                post.vocal_fx_preset = "intimate";
                post.mic_proximity   = 0.35f;
                post.mic_air         = clamp01(0.25f + 0.35f * t.breathiness);
                post.mic_de_ess      = 0.35f;
                post.mic_mouth_noise = 0.12f;
            } else if (t.weight > 0.68f || t.brightness > 0.72f) {
                post.vocal_fx_preset = "pop";
                post.mic_proximity   = clamp01(0.15f + 0.25f * t.weight);
                post.mic_air         = clamp01(0.18f + 0.25f * t.brightness);
                post.mic_de_ess      = clamp01(0.30f + 0.35f * t.brightness);
                post.mic_mouth_noise = 0.05f;
            } else {
                post.vocal_fx_preset = "natural";
                post.mic_proximity   = clamp01(0.10f + 0.20f * t.weight);
                post.mic_air         = clamp01(0.12f + 0.20f * t.brightness);
                post.mic_de_ess      = 0.25f;
                post.mic_mouth_noise = 0.05f;
            }
            return post;
        }

        /// Converts any retuned VoiceProfile into a standalone Melovio .mvc container
        /// with embedded base .wvc text (losslessly preserving custom formants, loci, and personas)
        /// and trait-matched Melovio post-processing defaults.
        inline melovio::format::MvcVoice to_mvc(const vocal::v3::VoiceProfile& profile,
                                                const VoiceTraits* traits_hint = nullptr,
                                                const std::string& author = "wauvio::retune",
                                                const std::vector<std::string>& tags = {}) {
            vocal::v3::VoiceProfile clean = profile;
            sanitize_profile(clean);
            melovio::format::MvcVoice mvc = melovio::format::makeMvcFromProfile(clean, /*embed_wvc=*/true);
            mvc.author = author;
            mvc.tags = tags;
            if (mvc.tags.empty()) mvc.tags.push_back("retuned");
            const VoiceTraits t = traits_hint ? sanitize_traits(*traits_hint) : estimate_traits(clean);
            mvc.post = derive_mvc_post_defaults(t);
            return mvc;
        }

        /// Resolves a Melovio .mvc voicebank back into a full Yune V3 VoiceProfile.
        inline vocal::v3::VoiceProfile from_mvc(const melovio::format::MvcVoice& mvc) {
            vocal::v3::VoiceProfile p = melovio::format::resolveMvcToProfile(mvc);
            sanitize_profile(p);
            return p;
        }

        /// Direct 1-call seeded Melovio .mvc voice creation.
        inline melovio::format::MvcVoice seed_mvc(uint64_t seed, const SeedOptions& opt = {},
                                                  const std::string& author = "wauvio::retune") {
            const vocal::v3::VoiceProfile p = seed_voice(seed, opt);
            const VoiceTraits est = estimate_traits(p);
            return to_mvc(p, &est, author, { "retuned", "seeded" });
        }

        /// Direct 1-call morphed Melovio .mvc voice creation.
        inline melovio::format::MvcVoice morph_to_mvc(const std::vector<MorphEntry>& entries,
                                                      const MorphOptions& opt = {},
                                                      const std::string& author = "wauvio::retune") {
            const vocal::v3::VoiceProfile p = morph_voices(entries, opt);
            const VoiceTraits est = estimate_traits(p);
            return to_mvc(p, &est, author, { "retuned", "morphed" });
        }

        /// Unified loader accepting a voicebank ID ("yune"), a .wvc file, or a Melovio .mvc file.
        inline bool load_voice_any(const std::string& id_or_path,
                                   vocal::v3::VoiceProfile& out,
                                   std::string* err = nullptr) {
            if (melovio::format::isMvcPath(id_or_path)) {
                return melovio::format::loadAnyVoicebank(id_or_path, out, err);
            }
            return vocal::v3::make_voice(id_or_path, out, err);
        }

        /// Unified saver: writes Cask binary .mvc when `path` ends with ".mvc", otherwise plain-text .wvc.
        inline bool save_voice_any(const vocal::v3::VoiceProfile& profile,
                                   const std::string& path,
                                   const VoiceTraits* traits_hint = nullptr,
                                   std::string* err = nullptr) {
            if (melovio::format::isMvcPath(path)) {
                const melovio::format::MvcVoice mvc = to_mvc(profile, traits_hint);
                const auto res = melovio::format::saveMvc(std::filesystem::path(path), mvc);
                if (!res.ok()) {
                    if (err) *err = res.error();
                    return false;
                }
                return true;
            }
            if (!vocal::v3::save_profile(profile, path)) {
                if (err) *err = "failed to write voicebank file: " + path;
                return false;
            }
            return true;
        }

    } // namespace retune
} // namespace wauvio
