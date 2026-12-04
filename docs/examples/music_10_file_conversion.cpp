// music_10_file_conversion.cpp — Convert a rendered WAV into MP3, FLAC, and Ogg via wauvio/ext/files
#include "wauvio/ext.hpp"
#include <iostream>

int main() {
    using namespace wauvio;

    music::Arrangement arr;
    arr.tempo = music::Tempo(112);

    instruments::Trumpet lead;
    lead.reverb(0.45f, 0.22f, 0.5f);
    music::Melody tune = {
        {60, 0.5}, {64, 0.5}, {67, 0.5, music::Dynamics::f},
        music::rest(0.5), {72, 1.0, music::Dynamics::ff}
    };
    arr.add(lead, tune);
    arr.limiter();

    // 1. Render the master WAV as usual
    const std::string wav = "fanfare.wav";
    render(arr, wav);

    // 2. Convert the rendered WAV via FFmpeg (no shell invocation; safe with spaces & Unicode)
    if (!files::ffmpeg_available()) {
        std::cerr << "FFmpeg not found on PATH; skipping conversion.\n";
        return 0;
    }

    auto opts = files::ConvertOptions::mp3(320);
    opts.metadata.title  = "Fanfare";
    opts.metadata.artist = "Wauvio";
    opts.metadata.year   = "2026";

    auto results = files::convert_many(
        wav,
        { files::Format::Mp3, files::Format::Flac, files::Format::Ogg },
        opts);

    for (const auto& r : results) {
        std::cout << files::format_name(r.format) << ": " << r.output_path
                  << " (" << r.output_bytes << " bytes, "
                  << static_cast<int>(r.compression_ratio() * 100.0) << "% of WAV)\n";
    }
    return 0;
}
