// A composed song as a .wscore file: read it, change a few notes in a text editor, and play it again.
#include "wauvio/compose/score.hpp"
#include <cstdio>

using namespace wauvio;
using namespace wauvio::compose;

int main() {
    ComposedSong song = Composer()
        .key(PitchClass::A, ScaleType::NaturalMinor)
        .tempo(84)
        .mood(Mood::Chill)
        .seed(7)
        .compose();

    ScoreExportOptions opt;
    opt.title = "Late Train";
    for (const std::string& missing : save_wscore(song, "late_train.wscore", opt))   // usually nothing
        std::printf("not in the score: %s\n", missing.c_str());

    score::render_to_wav("late_train.wscore", "late_train.wav");   // or: wauvio_score late_train.wscore late_train.wav
}
