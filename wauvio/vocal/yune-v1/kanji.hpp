#pragma once
// Kanji in lyrics: every Yune version uses the same dictionary and conversion, see ../kanji.hpp.
#include "../kanji.hpp"

namespace wauvio {
    namespace vocal {
        namespace v1 {
            namespace kanji_detail = ::wauvio::vocal::kanji::kanji_detail;
            using kanji::KanjiDictionary;
            using kanji::has_kanji;
            using kanji::kanji_to_kana;
            using kanji::needs_kanji_pass;
        }
    }
}
