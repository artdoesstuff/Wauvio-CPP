#pragma once
// make_voice for V4: loads a WVB2 .wvb spectral bank (with embedded V3 profile),
// or resolves a V3 built-in voice / .wvc file (falling back to V3 synthesis).
#include "bank.hpp"
#include "../yune-v3/voices/voices.hpp"

#include <cctype>
#include <memory>

namespace wauvio {
    namespace vocal {
        namespace v4 {

            struct Voice {
                v3::VoiceProfile profile;
                std::shared_ptr<const WvbBank> bank; // null = V3-only
            };

            inline bool is_wvb_path(const std::string& s) {
                if (s.size() < 4) return false;
                std::string e = s.substr(s.size() - 4);
                for (char& c : e) c = char(std::tolower(static_cast<unsigned char>(c)));
                return e == ".wvb";
            }

            inline bool make_voice(const std::string& id_or_path, Voice& out, std::string* err = nullptr, OpenOptions opt = {}) {
                if (is_wvb_path(id_or_path)) {
                    auto b = std::make_shared<WvbBank>();
                    if (!b->open(id_or_path, err, opt)) return false;
                    if (!b->has_profile()) {
                        if (err) *err = id_or_path + ": bank has no PROF section";
                        return false;
                    }
                    out.profile = b->profile();
                    out.bank = std::move(b);
                    return true;
                }
                out.bank.reset();
                return v3::make_voice(id_or_path, out.profile, err);
            }

        }
    }
}
