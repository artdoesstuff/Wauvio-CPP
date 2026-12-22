// Yune: kanji shared by all versions, and the v4 style mask. The singing itself is covered by
// wauvio/vocal/yune-v3/tools/selfcheck.cpp and yune-v4/tools/selfcheck.cpp.
#include "check.hpp"
#include "wauvio/vocal/v1.hpp"
#include "wauvio/vocal/v2.hpp"
#include "wauvio/vocal/v3.hpp"
#include "wauvio/vocal/v4.hpp"

using namespace wauvio::vocal;

namespace {
    void kanji_read_the_same_in_every_version() {
        const std::string text = "夜空《よぞら》の星";
        const std::string kana = v3::kanji_to_kana(text, v3::KanjiDictionary::builtin());
        CHECK(kana.find("よぞら") == 0 && !v3::has_kanji(kana));
        CHECK(v1::kanji_to_kana(text, v1::KanjiDictionary::builtin()) == kana);
        CHECK(v2::kanji_to_kana(text, v2::KanjiDictionary::builtin()) == kana);

        v3::KanjiDictionary own = v3::KanjiDictionary::with_builtin();
        own.add("星", "ほしぼし");
        CHECK(v3::kanji_to_kana("星", own) == "ほしぼし");
        CHECK(v3::kanji_to_kana("星", v3::KanjiDictionary::builtin()) != "ほしぼし");
    }

    void style_mask_holds_every_style() {
        const size_t count = v3::profile_detail::style_names().size() + 1;   // and "devoicing"
        CHECK(count > 64 && count <= 96);
        for (size_t set = 0; set < count; ++set) {
            v4::HeadBlock head{};
            head.set_style_bit(set);
            for (size_t i = 0; i < count; ++i) CHECK(head.style_bit(i) == (i == set));
        }
        v4::HeadBlock old_bank{};      // written before there was room for more than 64 bits
        old_bank.style_mask = 1u << 3;
        CHECK(old_bank.style_bit(3) && old_bank.style_bit(67) && !old_bank.style_bit(4));
    }
}

int main() {
    kanji_read_the_same_in_every_version();
    style_mask_holds_every_style();
    return finish();
}
