#pragma once
// Runtime voicebank discovery for yune-v3.
// No character voicebank data is embedded in C++ headers; official voicebanks are external .wvc files
// governed by VOICEBANK_EULA.md. Call set_voicebank_dir() or set WAUVIO_VOICEBANKS_DIR if needed.
#include "profile.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace wauvio {
    namespace vocal {
        namespace v3 {

            /// Neutral generic VoiceProfile with zero character voicebank data.
            inline VoiceProfile default_profile() {
                VoiceProfile p;
                p.id = "neutral";
                p.display = "Neutral Generic";
                p.language = "ja";
                p.notes = "Neutral generic acoustic template (load an external .wvc voicebank for a character voice).";
                p.natural_amount = 0.3f;
                p.personas.add("normal", p.style);
                return p;
            }

            inline std::string& voicebank_dir_override() {
                static std::string dir;
                return dir;
            }

            /// Sets an explicit directory to search for external .wvc voicebank files.
            inline void set_voicebank_dir(const std::string& dir) {
                voicebank_dir_override() = dir;
            }

            inline std::vector<std::filesystem::path> voicebank_search_dirs() {
                namespace fs = std::filesystem;
                std::vector<fs::path> dirs;
                if (!voicebank_dir_override().empty()) dirs.emplace_back(voicebank_dir_override());
                if (const char* env = std::getenv("WAUVIO_VOICEBANKS_DIR")) {
                    if (env[0] != '\0') dirs.emplace_back(env);
                }
                dirs.emplace_back("wauvio/vocal/yune-v3/voicebanks");
                dirs.emplace_back("vocal/yune-v3/voicebanks");
                dirs.emplace_back("yune-v3/voicebanks");
                dirs.emplace_back("voicebanks");
                dirs.emplace_back("../voicebanks");
                dirs.emplace_back("../../voicebanks");
                return dirs;
            }

            inline std::string voice_id_from_filename(const std::string& stem) {
                if (stem.rfind("voice-", 0) == 0 && stem.size() > 6) return stem.substr(6);
                return stem;
            }

            /// Discovers external .wvc voicebank IDs available on disk in the search directories.
            inline std::vector<std::string> voice_ids() {
                namespace fs = std::filesystem;
                std::vector<std::string> ids;
                for (const auto& d : voicebank_search_dirs()) {
                    std::error_code ec;
                    if (!fs::exists(d, ec) || !fs::is_directory(d, ec)) continue;
                    for (const auto& entry : fs::directory_iterator(d, ec)) {
                        if (!entry.is_regular_file(ec)) continue;
                        if (entry.path().extension() != ".wvc") continue;
                        std::string id = voice_id_from_filename(entry.path().stem().string());
                        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(std::move(id));
                    }
                    if (!ids.empty()) break;
                }
                std::sort(ids.begin(), ids.end());
                return ids;
            }

            /// Resolves a voicebank ID to an external .wvc path on disk (or returns empty if not found).
            inline std::string find_voicebank_path(const std::string& id) {
                namespace fs = std::filesystem;
                if (id.empty()) return {};
                for (const auto& d : voicebank_search_dirs()) {
                    std::error_code ec;
                    fs::path p1 = d / ("voice-" + id + ".wvc");
                    if (fs::is_regular_file(p1, ec)) return p1.string();
                    fs::path p2 = d / (id + ".wvc");
                    if (fs::is_regular_file(p2, ec)) return p2.string();
                }
                return {};
            }

        }
    }
}
