#pragma once
// External voicebank loader. No character voicebanks are compiled into headers;
// pass a .wvc file path or a voicebank ID located in the configured voicebanks directory.
#include "voices_registry.hpp"

#include <filesystem>

namespace wauvio {
    namespace vocal {
        namespace v3 {

            /// Loads a voicebank from an explicit .wvc path or resolves a voicebank ID (e.g. "yune") from disk.
            inline bool make_voice(const std::string& id_or_path, VoiceProfile& out, std::string* err = nullptr) {
                namespace fs = std::filesystem;
                std::error_code ec;
                std::string path;
                if (fs::is_regular_file(id_or_path, ec)) {
                    path = id_or_path;
                } else {
                    path = find_voicebank_path(id_or_path);
                    if (path.empty()) {
                        if (id_or_path.size() >= 4 && id_or_path.substr(id_or_path.size() - 4) == ".wvc") {
                            path = id_or_path;
                        } else {
                            if (err) {
                                *err = "voicebank '" + id_or_path + "' not found; pass a .wvc file path, call set_voicebank_dir() or set WAUVIO_VOICEBANKS_DIR. Looked in:";
                                for (const fs::path& d : voicebank_search_dirs()) *err += "\n  " + fs::absolute(d, ec).string();
                            }
                            return false;
                        }
                    }
                }
                VoiceProfile p = default_profile();
                if (!load_profile(path, p, err)) return false;
                out = std::move(p);
                return true;
            }

        }
    }
}
