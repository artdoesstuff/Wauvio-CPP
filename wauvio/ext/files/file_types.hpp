#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace wauvio {
    namespace files {

        /// Exception thrown when audio file conversion fails or inputs are invalid.
        class FileConvertError : public std::runtime_error {
        public:
            explicit FileConvertError(const std::string& msg) : std::runtime_error(msg) {}
        };

        /// Supported target audio formats for post-render WAV conversion.
        enum class Format {
            Auto,   ///< Infer format from the output file extension
            Wav,    ///< Uncompressed PCM / IEEE float WAV (.wav)
            Flac,   ///< Lossless FLAC (.flac)
            Mp3,    ///< MPEG-1 Layer III (.mp3)
            Aac,    ///< Raw ADTS AAC (.aac)
            M4a,    ///< AAC in MP4/M4A container (.m4a)
            Ogg,    ///< Ogg Vorbis (.ogg)
            Opus,   ///< Opus in Ogg container (.opus)
            Aiff,   ///< Uncompressed big-endian AIFF (.aiff)
            Alac,   ///< Apple Lossless in M4A container (.m4a)
            Webm    ///< Opus in WebM container (.webm)
        };

        /// Optional audio container/ID3/Vorbis metadata tags written during conversion.
        struct Metadata {
            std::string title;
            std::string artist;
            std::string album;
            std::string album_artist;
            std::string genre;
            std::string year;
            std::string track;
            std::string comment;
            std::vector<std::pair<std::string, std::string>> custom;

            bool empty() const noexcept {
                return title.empty() && artist.empty() && album.empty() &&
                       album_artist.empty() && genre.empty() && year.empty() &&
                       track.empty() && comment.empty() && custom.empty();
            }
        };

        /// Configuration for converting a rendered WAV file to another format.
        struct ConvertOptions {
            Format      format           = Format::Auto;
            int         bitrate_kbps     = 0;        ///< 0 = format default (e.g., 320 MP3, 256 AAC, 192 Ogg/Opus)
            int         vbr_quality      = -1;       ///< >= 0 enables VBR where supported (MP3: 0..9, Ogg: 0..10)
            int         flac_compression = 8;        ///< FLAC compression level 0..12 (default 8)
            int         sample_rate      = 0;        ///< 0 = keep source sample rate
            int         channels         = 0;        ///< 0 = keep source channel count (1=mono, 2=stereo)
            int         bit_depth        = 0;        ///< 0 = format default (for WAV/FLAC/AIFF: 16, 24, or 32)
            bool        overwrite        = true;     ///< Overwrite destination if it already exists
            bool        delete_source    = false;
            bool        inject_wauvio_metadata = true; ///< Propagate/inject encoder & WAUVIO_SIG tags    ///< Remove source WAV after successful conversion
            std::string ffmpeg_path      = "ffmpeg"; ///< Executable name or explicit path to ffmpeg
            Metadata    metadata;
            std::vector<std::string> extra_args;     ///< Extra ffmpeg output arguments (appended before output path)

            static ConvertOptions mp3(int kbps = 320) {
                ConvertOptions o;
                o.format = Format::Mp3;
                o.bitrate_kbps = kbps;
                return o;
            }
            static ConvertOptions mp3_vbr(int q = 0) {
                ConvertOptions o;
                o.format = Format::Mp3;
                o.vbr_quality = std::clamp(q, 0, 9);
                return o;
            }
            static ConvertOptions flac(int compression = 8, int bits = 0) {
                ConvertOptions o;
                o.format = Format::Flac;
                o.flac_compression = std::clamp(compression, 0, 12);
                o.bit_depth = bits;
                return o;
            }
            static ConvertOptions aac(int kbps = 256) {
                ConvertOptions o;
                o.format = Format::M4a;
                o.bitrate_kbps = kbps;
                return o;
            }
            static ConvertOptions ogg(int kbps = 192) {
                ConvertOptions o;
                o.format = Format::Ogg;
                o.bitrate_kbps = kbps;
                return o;
            }
            static ConvertOptions opus(int kbps = 160) {
                ConvertOptions o;
                o.format = Format::Opus;
                o.bitrate_kbps = kbps;
                return o;
            }
            static ConvertOptions aiff(int bits = 24) {
                ConvertOptions o;
                o.format = Format::Aiff;
                o.bit_depth = bits;
                return o;
            }
            static ConvertOptions alac() {
                ConvertOptions o;
                o.format = Format::Alac;
                return o;
            }
        };

        /// Summary returned after a successful conversion.
        struct ConvertResult {
            std::string input_path;
            std::string output_path;
            Format      format       = Format::Auto;
            uint64_t    input_bytes  = 0;
            uint64_t    output_bytes = 0;
            int         exit_code    = 0;
            std::string stderr_log;

            /// Output size divided by input size (e.g., 0.15 means 85% smaller).
            double compression_ratio() const noexcept {
                return input_bytes > 0
                    ? static_cast<double>(output_bytes) / static_cast<double>(input_bytes)
                    : 0.0;
            }
        };

        namespace detail {
            inline std::string to_lower_ascii(std::string s) {
                for (char& ch : s)
                    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                return s;
            }
        }

        /// Canonical file extension (including leading dot) for a Format.
        inline const char* extension_for(Format fmt) noexcept {
            switch (fmt) {
                case Format::Wav:  return ".wav";
                case Format::Flac: return ".flac";
                case Format::Mp3:  return ".mp3";
                case Format::Aac:  return ".aac";
                case Format::M4a:  return ".m4a";
                case Format::Ogg:  return ".ogg";
                case Format::Opus: return ".opus";
                case Format::Aiff: return ".aiff";
                case Format::Alac: return ".m4a";
                case Format::Webm: return ".webm";
                case Format::Auto:
                default:           return "";
            }
        }

        /// Human-readable display name for a Format.
        inline const char* format_name(Format fmt) noexcept {
            switch (fmt) {
                case Format::Wav:  return "WAV";
                case Format::Flac: return "FLAC";
                case Format::Mp3:  return "MP3";
                case Format::Aac:  return "AAC";
                case Format::M4a:  return "M4A (AAC)";
                case Format::Ogg:  return "Ogg Vorbis";
                case Format::Opus: return "Opus";
                case Format::Aiff: return "AIFF";
                case Format::Alac: return "ALAC";
                case Format::Webm: return "WebM (Opus)";
                case Format::Auto:
                default:           return "Auto";
            }
        }

        /// Infer Format from a file path or extension (case-insensitive). Returns Format::Auto if unknown.
        inline Format format_from_extension(const std::string& path_or_ext) {
            std::string ext = std::filesystem::path(path_or_ext).extension().string();
            if (ext.empty() && !path_or_ext.empty())   // a bare "mp3" or ".mp3"
                ext = (path_or_ext[0] == '.') ? path_or_ext : "." + path_or_ext;
            ext = detail::to_lower_ascii(std::move(ext));

            if (ext == ".wav"  || ext == ".wave") return Format::Wav;
            if (ext == ".flac")                   return Format::Flac;
            if (ext == ".mp3")                    return Format::Mp3;
            if (ext == ".aac")                    return Format::Aac;
            if (ext == ".m4a")                    return Format::M4a;
            if (ext == ".ogg"  || ext == ".oga")  return Format::Ogg;
            if (ext == ".opus")                   return Format::Opus;
            if (ext == ".aif"  || ext == ".aiff") return Format::Aiff;
            if (ext == ".alac")                   return Format::Alac;
            if (ext == ".webm")                   return Format::Webm;
            return Format::Auto;
        }

    } // namespace files
} // namespace wauvio
