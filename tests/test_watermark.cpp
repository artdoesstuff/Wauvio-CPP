// Audio watermark: naming, older marks, private keys, double marks, changed speed, quiet passages and attacks.
#include "check.hpp"
#include "wauvio/core/watermark.hpp"

#include <vector>

using namespace wauvio;
namespace wm = wauvio::watermark;

namespace {
    constexpr uint32_t kRate = 44100;

    /// Plucked chords over soft noise, interleaved stereo.
    std::vector<float> music(double seconds) {
        std::vector<float> pcm(static_cast<size_t>(seconds * kRate) * 2, 0.0f);
        wm::detail::SplitMix64 rng(7);
        auto unit = [&] { return static_cast<double>(rng.next_u64() >> 11) / 9007199254740992.0; };
        const size_t frames = pcm.size() / 2, step = kRate / 4;
        for (size_t start = 0; start < frames; start += step) {
            for (int voice = 0; voice < 4; ++voice) {
                const double hz = 110.0 * std::pow(2.0, std::floor(unit() * 36.0) / 12.0), pan = unit();
                for (size_t i = 0; i < 2 * step && start + i < frames; ++i) {
                    const double t = static_cast<double>(i) / kRate;
                    double v = 0.0;
                    for (int h = 1; h <= 24 && h * hz < 12000.0; ++h) v += std::sin(TWO_PI * hz * h * t) / h;
                    v *= 0.05 * std::exp(-5.0 * t);
                    pcm[2 * (start + i)]     += static_cast<float>(v * (1.0 - pan));
                    pcm[2 * (start + i) + 1] += static_cast<float>(v * pan);
                }
            }
        }
        for (float& x : pcm) x += static_cast<float>((unit() - 0.5) * 0.02);
        return pcm;
    }

    wm::EmbedConfig with_id(uint64_t id, uint16_t version = wm::kDefaultEngineVersion) {
        wm::EmbedConfig cfg;
        cfg.payload = wm::pack_payload(version, id);
        return cfg;
    }

    std::vector<float> marked(std::vector<float> pcm, const wm::EmbedConfig& cfg) {
        CHECK(wm::embed_interleaved(pcm.data(), pcm.size() / 2, kRate, 2, cfg));
        return pcm;
    }

    wm::VerifyResult check(const std::vector<float>& pcm, const wm::VerifyConfig& cfg = {}) {
        return wm::verify(pcm.data(), pcm.size() / 2, kRate, 2, cfg);
    }

    bool names(const wm::VerifyResult& r, uint64_t id) {
        return std::any_of(r.marks.begin(), r.marks.end(), [&](const wm::KnownMark& m) {
            return (m.payload & 0xFFFFFFFFFFULL) == id;
        });
    }

    void marks_are_read_back(const std::vector<float>& pcm) {
        const auto r = check(marked(pcm, with_id(1234567)));
        CHECK(r.detected && r.payload_valid && r.creator_track_id == 1234567 && r.marks.size() == 1);
        CHECK(!check(pcm).detected);

        wm::EmbedConfig vocal = with_id(77);
        vocal.origin    = wm::Origin::Compose;
        vocal.sub_flags = wm::kSubVocal;
        vocal.singers   = { wm::make_singer_info("yune", wm::kVocalGenV3) };
        const auto v = check(marked(pcm, vocal));
        CHECK(v.origin == wm::Origin::Compose && v.sub_flags == wm::kSubVocal && v.creator_track_id == 77);
        CHECK(v.singers.size() == 1 && v.singers[0].id == "yune");
        CHECK(!v.marks.empty() && v.marks[0].payload == wm::known_mark(vocal).payload &&
              v.marks[0].flags4 == wm::known_mark(vocal).flags4);
    }

    // Each official singer has a fixed bit in the mark. A new singer must not change what the older bits mean.
    void official_singers_are_named(const std::vector<float>& pcm) {
        const std::vector<std::string> cast = { "yune", "yune-old", "reiha", "koharu", "itsuki", "akari", "mio", "kyouka" };
        CHECK(static_cast<int>(cast.size()) == wm::kOfficialSingerCount);
        for (int bit = 0; bit < wm::kOfficialSingerCount; ++bit) {
            const std::string& id = cast[static_cast<size_t>(bit)];
            CHECK(wm::official_singer_bit(id) == bit && wm::official_singer_id(bit) == id && wauvio::is_official_singer_id(id));
        }

        auto heard = [&](const std::vector<std::string>& ids) {
            wm::EmbedConfig cfg = with_id(88);
            cfg.sub_flags = wm::kSubVocal;
            for (const auto& id : ids) cfg.singers.push_back(wm::make_singer_info(id, wm::kVocalGenV3));
            std::vector<std::string> out;
            for (const auto& s : check(marked(pcm, cfg)).singers) if (s.official) out.push_back(s.id);
            return out;
        };
        CHECK(heard({ "kyouka" }) == std::vector<std::string>({ "kyouka" }));
        CHECK(heard({ "kyouka", "yune" }) == std::vector<std::string>({ "yune", "kyouka" }));
        CHECK(heard(cast) == cast);
    }

    void planar_and_interleaved_agree(const std::vector<float>& pcm) {
        std::vector<float> l(pcm.size() / 2), r(pcm.size() / 2);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = pcm[2 * i]; r[i] = pcm[2 * i + 1]; }
        float* channels[2] = { l.data(), r.data() };
        CHECK(wm::embed_planar(channels, l.size(), kRate, 2, with_id(9)));
        const auto both = marked(pcm, with_id(9));
        bool same = true;
        for (size_t i = 0; i < l.size(); ++i) same = same && l[i] == both[2 * i] && r[i] == both[2 * i + 1];
        CHECK(same);
    }

    void older_marks_still_read(const std::vector<float>& pcm) {
        wm::EmbedConfig cfg = with_id(4242);
        cfg.legacy_layout = true;
        const auto r = check(marked(pcm, cfg));
        CHECK(r.payload_valid && r.creator_track_id == 4242);
    }

    void a_private_key_hides_the_whole_mark(const std::vector<float>& pcm) {
        wm::EmbedConfig cfg = with_id(5);
        cfg.key = wm::Key::from_uint64(987654321);
        const auto song = marked(pcm, cfg);
        CHECK(!check(song).detected);
        wm::VerifyConfig own;
        own.key = cfg.key;
        CHECK(check(song, own).creator_track_id == 5);

        // Every key must give a sync pattern that is easy to place.
        for (uint64_t k = 1; k <= 12; ++k) {
            wm::EmbedConfig one = with_id(k);
            one.key = wm::Key::from_uint64(k * 0x9E3779B97F4A7C15ULL);
            wm::VerifyConfig look;
            look.key = one.key;
            const auto r = check(marked(pcm, one), look);
            CHECK(r.creator_track_id == k && r.confidence_sigma > 7.0f);
        }

        // Someone without the key measures what the public pattern would add and takes it away.
        auto attacked = marked(song, with_id(5));
        for (size_t i = 0; i < song.size(); ++i) attacked[i] = 2.0f * song[i] - attacked[i];
        CHECK(check(attacked, own).creator_track_id == 5);
    }

    void a_known_mark_is_named_when_it_cannot_be_decoded(const std::vector<float>& pcm) {
        // The noise is set right at the edge of what can be decoded, and that edge moves a little with the
        // payload, so this mark keeps one version number instead of the current one.
        const uint16_t version = wm::pack_engine_version(2u, 16u, 2u);
        auto song = marked(pcm, with_id(31337, version));
        song.resize(static_cast<size_t>(4 * kRate) * 2);
        wm::detail::SplitMix64 rng(3);
        for (float& x : song) x += static_cast<float>((static_cast<double>(rng.next_u64() >> 11) / 9007199254740992.0 - 0.5) * 0.06);
        wm::VerifyConfig cfg;
        for (uint64_t id = 31000; id < 32000; ++id) cfg.known.push_back(wm::known_mark(with_id(id, version)));
        CHECK(!check(song).payload_valid);
        const auto r = check(song, cfg);
        CHECK(names(r, 31337) && r.marks.size() == 1 && r.creator_track_id == 31337);
        const auto plain = check(pcm, cfg);
        CHECK(!plain.detected && plain.marks.empty() && plain.match_score < 6.0f);
    }

    void two_marks_are_both_named(const std::vector<float>& pcm) {
        wm::VerifyConfig cfg;
        for (uint64_t id = 0; id < 500; ++id) cfg.known.push_back(wm::known_mark(with_id(id)));
        const auto r = check(marked(marked(pcm, with_id(11)), with_id(400)), cfg);
        CHECK(names(r, 11) && names(r, 400) && r.marks.size() == 2);
    }

    void a_changed_speed_is_found(const std::vector<float>& pcm) {
        const auto song = marked(pcm, with_id(2024));
        const double speed = 1.03;
        std::vector<float> fast(static_cast<size_t>(static_cast<double>(song.size() / 2 - 2) / speed) * 2);
        for (size_t i = 0; i < fast.size() / 2; ++i) {
            const double pos = static_cast<double>(i) * speed;
            const size_t n = static_cast<size_t>(pos);
            const float f = static_cast<float>(pos - static_cast<double>(n));
            for (size_t c = 0; c < 2; ++c) fast[2 * i + c] = song[2 * n + c] * (1.0f - f) + song[2 * n + 2 + c] * f;
        }
        CHECK(!check(fast).payload_valid);
        wm::VerifyConfig cfg;
        cfg.speed_search = wm::SpeedSearch::Standard;
        cfg.min_speed = 0.95f;
        cfg.max_speed = 1.05f;
        const auto r = check(fast, cfg);
        CHECK(r.payload_valid && r.creator_track_id == 2024);
        CHECK(near(r.speed, speed, 0.002) && near(r.pitch, speed, 0.004));
    }

    void silence_and_attacks_stay_clean() {
        // Near-silence, then a burst: the mark must not be heard ahead of the burst. (The last 3 ms are left out:
        // the burst itself hides them.)
        std::vector<float> pcm(static_cast<size_t>(kRate) * 2 * 2, 0.0f);
        wm::detail::SplitMix64 rng(5);
        for (size_t i = 0; i < pcm.size(); ++i) {
            const double noise = static_cast<double>(rng.next_u64() >> 11) / 9007199254740992.0 - 0.5;
            const size_t frame = i / 2;
            pcm[i] = frame < 20000 ? 0.0f : static_cast<float>(noise * (frame < 44100 ? 0.002 : 0.5));
        }
        const auto song = marked(pcm, with_id(1));
        double added = 0.0, there = 0.0, silent = 0.0;
        for (size_t i = 0; i < pcm.size(); ++i) {
            const double d = song[i] - pcm[i];
            const size_t frame = i / 2;
            if (frame < 17000) silent += d * d;
            if (frame >= 43100 && frame < 43968) { added += d * d; there += pcm[i] * pcm[i]; }
        }
        CHECK(silent == 0.0);
        CHECK(added < 0.25 * there);
    }
}

int main() {
    const auto pcm = music(12.0);
    marks_are_read_back(pcm);
    official_singers_are_named(pcm);
    planar_and_interleaved_agree(pcm);
    older_marks_still_read(pcm);
    a_private_key_hides_the_whole_mark(pcm);
    a_known_mark_is_named_when_it_cannot_be_decoded(pcm);
    two_marks_are_both_named(pcm);
    a_changed_speed_is_found(pcm);
    silence_and_attacks_stay_clean();
    return finish();
}
