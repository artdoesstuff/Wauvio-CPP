// Instrument variants (.winst), the operators they are written with, and finding instruments and emoji sounds by tag.
#include "check.hpp"
#include "wauvio/ext.hpp"
#include "wauvio/sfx/emoji/emoji_sounds.hpp"

#include <algorithm>
#include <set>

using namespace wauvio;
using namespace wauvio::music;

namespace {
    bool has(const std::vector<const instruments::InstrumentEntry*>& found, const std::string& id) {
        return std::any_of(found.begin(), found.end(), [&](const instruments::InstrumentEntry* e) { return e->id == id; });
    }

    const TimbreRecipe& recipe(const InstrumentPtr& i) { return static_cast<const ModeledInstrument&>(*i).recipe; }

    void changes_are_relative_to_the_parent() {
        const InstrumentPtr parent = instruments::create_by_name("Flute");
        winst::WinstPreset p;
        std::string err;
        CHECK(winst::parse("name \"Test\"\nid test_flute\nextends Flute\nwind.tilt_soft *= 2\nwind.breath_db += 3\nwind.vib_rate_hz = 4.5\n", p, &err));
        CHECK(p.unknown_keys.empty());
        const InstrumentPtr child = winst::instantiate(p);
        CHECK(child != nullptr);
        if (!child) return;
        CHECK(near(recipe(child).wind.tilt_soft, 2.0 * recipe(parent).wind.tilt_soft, 1e-6));
        CHECK(near(recipe(child).wind.breath_db, 3.0 + recipe(parent).wind.breath_db, 1e-6));
        CHECK(near(recipe(child).wind.vib_rate_hz, 4.5, 1e-6));
        CHECK(near(recipe(child).wind.tilt_loud, recipe(parent).wind.tilt_loud, 1e-9));
    }

    void unknown_lines_are_reported() {
        winst::WinstPreset p;
        CHECK(winst::parse("name \"Test\"\nid test_typo\nextends Flute\nwind.braeth 2\n", p));
        CHECK(p.unknown_keys.size() == 1);
    }

    void variants_are_complete() {
        auto& registry = instruments::ensure_builtin_instruments_registered();
        std::set<std::string> ids;
        for (const auto& v : instruments::variant_pack::kPack) {
            winst::WinstPreset p;
            std::string err;
            const bool good = winst::parse(v.text, p, &err) && p.unknown_keys.empty() && !p.id.empty() && !p.extends_name.empty()
                && !p.tags.empty() && !p.description.empty() && ids.insert(p.id).second
                && registry.find_instrument(p.id) && registry.find_instrument(p.extends_name) && has(registry.by_tag("variant"), p.id);
            if (!good) std::printf("  %s %s\n", p.id.c_str(), err.c_str());
            CHECK(good);
        }
        CHECK(ids.size() == 500 && registry.by_tag("variant").size() == ids.size());
        for (const auto& t : instruments::kInstrumentTags) {                 // no variant took the place of an instrument class
            const auto* e = registry.find_instrument(t.name);
            CHECK(e && e->class_name == t.name);
        }
    }

    void instruments_survive_saving() {
        for (const char* name : { "SoloViolin", "AcousticGrandPiano", "AltoSaxophone", "Marimba", "HammondOrgan", "romantic_solo_violin", "warm_concert_grand" }) {
            const InstrumentPtr a = instruments::create_by_name(name);
            CHECK(a != nullptr);
            if (!a) continue;
            winst::WinstPreset p;
            CHECK(winst::parse(winst::to_text(winst::from_instrument(static_cast<const ModeledInstrument&>(*a))), p));
            const InstrumentPtr b = winst::instantiate(p);
            Note n(64, 0.3); n.take = 2;
            const StereoBuffer x = a->render_note(n, 22050), y = b->render_note(n, 22050);
            double off = x.size() == y.size() ? 0.0 : 1.0;
            for (size_t i = 0; i < std::min(x.size(), y.size()); ++i) off = std::max(off, static_cast<double>(std::fabs(x.L[i] - y.L[i])));
            if (off > 1e-3) std::printf("  %s %g\n", name, off);
            CHECK(off < 1e-3);
        }
    }

    void tags_find_things() {
        auto& registry = instruments::ensure_builtin_instruments_registered();
        for (const auto& e : registry.all_instruments()) {
            if (e.tags.empty() && e.family != "drums") std::printf("  %s has no tags (%s)\n", e.id.c_str(), e.family.c_str());
            CHECK(!e.tags.empty() || e.family == "drums");
        }
        CHECK(has(registry.search("violin warm"), "romantic_solo_violin"));
        CHECK(!has(registry.search("violin warm"), "bebop_alto_sax"));
        CHECK(registry.search("violin nosuchword").empty());

        const auto animals = sfx::emoji_sounds::search("Animal");
        CHECK(animals.size() > 5 && animals.size() < 60);
        CHECK(sfx::emoji_sounds::search("").empty());
    }
}

int main() {
    changes_are_relative_to_the_parent();
    unknown_lines_are_reported();
    variants_are_complete();
    instruments_survive_saving();
    tags_find_things();
    return finish();
}
