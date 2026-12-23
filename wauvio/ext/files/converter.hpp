#pragma once

#include "file_types.hpp"
#include "../../core/watermark.hpp"

#include <array>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <sys/types.h>
#  include <sys/wait.h>
#  include <unistd.h>
#endif

namespace wauvio {
    namespace files {

        namespace detail {

            struct ProcessResult {
                int         exit_code = -1;
                std::string output;
            };

#ifdef _WIN32
            inline std::string quote_win_arg(const std::string& arg) {
                if (!arg.empty() && arg.find_first_of(" \t\n\v\"") == std::string::npos)
                    return arg;
                std::string out = "\"";
                size_t backslashes = 0;
                for (char ch : arg) {
                    if (ch == '\\') {
                        ++backslashes;
                    } else if (ch == '"') {
                        out.append(backslashes * 2 + 1, '\\');
                        out.push_back('"');
                        backslashes = 0;
                    } else {
                        out.append(backslashes, '\\');
                        out.push_back(ch);
                        backslashes = 0;
                    }
                }
                out.append(backslashes * 2, '\\');
                out.push_back('"');
                return out;
            }

            inline ProcessResult run_process(const std::vector<std::string>& args) {
                ProcessResult res;
                if (args.empty()) return res;

                std::string cmdline;
                for (size_t i = 0; i < args.size(); ++i) {
                    if (i > 0) cmdline.push_back(' ');
                    cmdline += quote_win_arg(args[i]);
                }

                SECURITY_ATTRIBUTES sa{};
                sa.nLength = sizeof(sa);
                sa.bInheritHandle = TRUE;

                HANDLE read_pipe = nullptr, write_pipe = nullptr;
                if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) {
                    res.output = "CreatePipe failed";
                    return res;
                }
                SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

                STARTUPINFOA si{};
                si.cb = sizeof(si);
                si.dwFlags = STARTF_USESTDHANDLES;
                si.hStdOutput = write_pipe;
                si.hStdError  = write_pipe;
                si.hStdInput  = GetStdHandle(STD_INPUT_HANDLE);

                PROCESS_INFORMATION pi{};
                std::vector<char> mutable_cmd(cmdline.begin(), cmdline.end());
                mutable_cmd.push_back('\0');

                BOOL ok = CreateProcessA(
                    nullptr, mutable_cmd.data(), nullptr, nullptr, TRUE,
                    CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
                CloseHandle(write_pipe);

                if (!ok) {
                    CloseHandle(read_pipe);
                    res.output = "Failed to launch executable '" + args[0] + "'";
                    return res;
                }

                std::array<char, 4096> buf{};
                DWORD got = 0;
                while (ReadFile(read_pipe, buf.data(), static_cast<DWORD>(buf.size()), &got, nullptr) && got > 0) {
                    res.output.append(buf.data(), static_cast<size_t>(got));
                }
                CloseHandle(read_pipe);

                WaitForSingleObject(pi.hProcess, INFINITE);
                DWORD code = 1;
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);

                res.exit_code = static_cast<int>(code);
                return res;
            }
#else
            inline ProcessResult run_process(const std::vector<std::string>& args) {
                ProcessResult res;
                if (args.empty()) return res;

                int pipefd[2];
                if (::pipe(pipefd) != 0) {
                    res.output = std::string("pipe() failed: ") + std::strerror(errno);
                    return res;
                }

                // Build argv BEFORE fork() so child never calls async-signal-unsafe malloc()
                std::vector<char*> argv;
                argv.reserve(args.size() + 1);
                for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
                argv.push_back(nullptr);

                const pid_t pid = ::fork();
                if (pid < 0) {
                    const int err = errno;
                    ::close(pipefd[0]);
                    ::close(pipefd[1]);
                    res.output = std::string("fork() failed: ") + std::strerror(err);
                    return res;
                }

                if (pid == 0) {
                    ::close(pipefd[0]);
                    ::dup2(pipefd[1], STDOUT_FILENO);
                    ::dup2(pipefd[1], STDERR_FILENO);
                    ::close(pipefd[1]);

                    ::execvp(argv[0], argv.data());
                    const char* msg = "execvp failed: executable not found\n";
                    const ssize_t ignored = ::write(STDERR_FILENO, msg, std::strlen(msg));
                    (void)ignored;
                    ::_exit(127);
                }

                ::close(pipefd[1]);
                std::array<char, 4096> buf{};
                for (;;) {
                    const ssize_t n = ::read(pipefd[0], buf.data(), buf.size());
                    if (n > 0) {
                        res.output.append(buf.data(), static_cast<size_t>(n));
                    } else if (n < 0 && errno == EINTR) {
                        continue;
                    } else {
                        break;
                    }
                }
                ::close(pipefd[0]);

                int status = 0;
                while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
                if (WIFEXITED(status))       res.exit_code = WEXITSTATUS(status);
                else if (WIFSIGNALED(status)) res.exit_code = 128 + WTERMSIG(status);
                else                          res.exit_code = -1;

                return res;
            }
#endif

            inline void append_metadata(std::vector<std::string>& args, const Metadata& m) {
                auto add = [&](const char* key, const std::string& val) {
                    if (!val.empty()) {
                        args.emplace_back("-metadata");
                        args.emplace_back(std::string(key) + "=" + val);
                    }
                };
                add("title",        m.title);
                add("artist",       m.artist);
                add("album",        m.album);
                add("album_artist", m.album_artist);
                add("genre",        m.genre);
                add("date",         m.year);
                add("track",        m.track);
                add("comment",      m.comment);
                for (const auto& kv : m.custom) {
                    if (!kv.first.empty() && !kv.second.empty()) {
                        args.emplace_back("-metadata");
                        args.emplace_back(kv.first + "=" + kv.second);
                    }
                }
            }

            inline std::vector<std::string> build_ffmpeg_args(
                const std::string& input_path,
                const std::string& output_path,
                Format fmt,
                const ConvertOptions& opts)
            {
                std::vector<std::string> args;
                args.push_back(opts.ffmpeg_path.empty() ? "ffmpeg" : opts.ffmpeg_path);
                args.emplace_back("-hide_banner");
                args.emplace_back("-loglevel");
                args.emplace_back("error");
                args.emplace_back(opts.overwrite ? "-y" : "-n");
                args.emplace_back("-i");
                args.push_back(input_path);
                args.emplace_back("-vn");

                if (opts.sample_rate > 0) {
                    args.emplace_back("-ar");
                    args.push_back(std::to_string(opts.sample_rate));
                }
                if (opts.channels > 0) {
                    args.emplace_back("-ac");
                    args.push_back(std::to_string(opts.channels));
                }

                switch (fmt) {
                    case Format::Wav: {
                        const int bits = opts.bit_depth > 0 ? opts.bit_depth : 16;
                        args.emplace_back("-c:a");
                        if (bits == 32)      args.emplace_back("pcm_f32le");
                        else if (bits == 24) args.emplace_back("pcm_s24le");
                        else                 args.emplace_back("pcm_s16le");
                        break;
                    }
                    case Format::Flac: {
                        args.emplace_back("-c:a");
                        args.emplace_back("flac");
                        args.emplace_back("-compression_level");
                        args.push_back(std::to_string(std::clamp(opts.flac_compression, 0, 12)));
                        if (opts.bit_depth == 16) {
                            args.emplace_back("-sample_fmt");
                            args.emplace_back("s16");
                        } else if (opts.bit_depth == 24) {
                            args.emplace_back("-sample_fmt");
                            args.emplace_back("s32");
                        }
                        break;
                    }
                    case Format::Mp3: {
                        args.emplace_back("-c:a");
                        args.emplace_back("libmp3lame");
                        if (opts.vbr_quality >= 0) {
                            args.emplace_back("-q:a");
                            args.push_back(std::to_string(std::clamp(opts.vbr_quality, 0, 9)));
                        } else {
                            const int kbps = opts.bitrate_kbps > 0 ? opts.bitrate_kbps : 320;
                            args.emplace_back("-b:a");
                            args.push_back(std::to_string(kbps) + "k");
                        }
                        break;
                    }
                    case Format::Aac:
                    case Format::M4a: {
                        args.emplace_back("-c:a");
                        args.emplace_back("aac");
                        const int kbps = opts.bitrate_kbps > 0 ? opts.bitrate_kbps : 256;
                        args.emplace_back("-b:a");
                        args.push_back(std::to_string(kbps) + "k");
                        if (fmt == Format::M4a) {
                            args.emplace_back("-movflags");
                            args.emplace_back("+faststart");
                        }
                        break;
                    }
                    case Format::Ogg: {
                        args.emplace_back("-c:a");
                        args.emplace_back("libvorbis");
                        if (opts.vbr_quality >= 0) {
                            args.emplace_back("-q:a");
                            args.push_back(std::to_string(std::clamp(opts.vbr_quality, 0, 10)));
                        } else {
                            const int kbps = opts.bitrate_kbps > 0 ? opts.bitrate_kbps : 192;
                            args.emplace_back("-b:a");
                            args.push_back(std::to_string(kbps) + "k");
                        }
                        break;
                    }
                    case Format::Opus:
                    case Format::Webm: {
                        args.emplace_back("-c:a");
                        args.emplace_back("libopus");
                        const int kbps = opts.bitrate_kbps > 0 ? opts.bitrate_kbps : 160;
                        args.emplace_back("-b:a");
                        args.push_back(std::to_string(kbps) + "k");
                        break;
                    }
                    case Format::Aiff: {
                        const int bits = opts.bit_depth > 0 ? opts.bit_depth : 16;
                        args.emplace_back("-c:a");
                        if (bits == 24)      args.emplace_back("pcm_s24be");
                        else if (bits == 32) args.emplace_back("pcm_s32be");
                        else                 args.emplace_back("pcm_s16be");
                        break;
                    }
                    case Format::Alac: {
                        args.emplace_back("-c:a");
                        args.emplace_back("alac");
                        args.emplace_back("-movflags");
                        args.emplace_back("+faststart");
                        break;
                    }
                    case Format::Auto:
                    default:
                        break;
                }

                if (!opts.metadata.empty()) append_metadata(args, opts.metadata);
                if (opts.inject_wauvio_metadata) {
                    const auto wav_meta = wauvio::watermark::read_wav_metadata_file(input_path);
                    wauvio::watermark::MetadataConfig mcfg{};
                    if (wav_meta.has_wauv_chunk && wav_meta.crc_valid) {
                        mcfg.payload        = wav_meta.payload;
                        mcfg.engine_version = wav_meta.engine_version;
                        mcfg.origin         = wav_meta.origin;
                        mcfg.sample_rate    = wav_meta.sample_rate;
                        mcfg.sub_flags      = wav_meta.sub_flags;
                        mcfg.singers        = wav_meta.singers;
                    } else if (!wav_meta.software_name.empty()) {
                        mcfg.origin = wauvio::watermark::origin_from_software_label(wav_meta.software_name);
                    }
                    const auto wm_args = wauvio::watermark::build_ffmpeg_metadata_args(mcfg);
                    args.insert(args.end(), wm_args.begin(), wm_args.end());
                }
                for (const auto& extra : opts.extra_args) args.push_back(extra);

                args.push_back(output_path);
                return args;
            }

        } // namespace detail

        /// Returns true if the configured FFmpeg binary is reachable and exits cleanly.
        inline bool ffmpeg_available(const std::string& ffmpeg_path = "ffmpeg") {
            const auto res = detail::run_process({ ffmpeg_path.empty() ? "ffmpeg" : ffmpeg_path, "-version" });
            return res.exit_code == 0;
        }

        /// Returns the first line of `ffmpeg -version`, or an empty string if unavailable.
        inline std::string ffmpeg_version(const std::string& ffmpeg_path = "ffmpeg") {
            const auto res = detail::run_process({ ffmpeg_path.empty() ? "ffmpeg" : ffmpeg_path, "-version" });
            if (res.exit_code != 0) return {};
            const size_t nl = res.output.find_first_of("\r\n");
            return nl == std::string::npos ? res.output : res.output.substr(0, nl);
        }

        /// Convert a rendered WAV (or other audio file) on disk to `output_path`.
        /// Format is taken from `opts.format` or inferred from `output_path`'s extension when Format::Auto.
        inline ConvertResult convert(
            const std::string& input_path,
            const std::string& output_path,
            const ConvertOptions& opts = ConvertOptions())
        {
            namespace fs = std::filesystem;

            if (input_path.empty())  throw FileConvertError("convert: input_path is empty");
            if (output_path.empty()) throw FileConvertError("convert: output_path is empty");

            std::error_code ec;
            const fs::path in_p(input_path);
            const fs::path out_p(output_path);

            if (!fs::exists(in_p, ec) || ec)
                throw FileConvertError("convert: input file does not exist: " + input_path);
            if (!fs::is_regular_file(in_p, ec) || ec)
                throw FileConvertError("convert: input path is not a regular file: " + input_path);

            if (fs::exists(out_p, ec) && !ec) {
                if (!opts.overwrite)
                    throw FileConvertError("convert: output file already exists (overwrite=false): " + output_path);
                if (fs::equivalent(in_p, out_p, ec) && !ec)
                    throw FileConvertError("convert: input and output paths refer to the same file: " + output_path);
            }

            Format fmt = opts.format;
            if (fmt == Format::Auto) {
                fmt = format_from_extension(output_path);
                if (fmt == Format::Auto)
                    throw FileConvertError("convert: cannot infer target format from extension: " + output_path);
            }

            if (out_p.has_parent_path()) {
                fs::create_directories(out_p.parent_path(), ec);
            }

            const uint64_t in_bytes = fs::file_size(in_p, ec);
            const auto args = detail::build_ffmpeg_args(input_path, output_path, fmt, opts);
            const auto proc = detail::run_process(args);

            if (proc.exit_code != 0) {
                std::string msg = "convert: ffmpeg failed (exit " + std::to_string(proc.exit_code) +
                                  ") converting '" + input_path + "' -> '" + output_path + "'";
                if (!proc.output.empty()) msg += ": " + proc.output;
                throw FileConvertError(msg);
            }

            ec.clear();
            const uint64_t out_bytes = fs::exists(out_p, ec) ? fs::file_size(out_p, ec) : 0;
            if (out_bytes == 0)
                throw FileConvertError("convert: ffmpeg succeeded but produced an empty file: " + output_path);

            if (opts.delete_source) {
                fs::remove(in_p, ec);
            }

            ConvertResult result;
            result.input_path   = input_path;
            result.output_path  = output_path;
            result.format       = fmt;
            result.input_bytes  = in_bytes;
            result.output_bytes = out_bytes;
            result.exit_code    = proc.exit_code;
            result.stderr_log   = proc.output;
            return result;
        }

        /// Convert `input_path` to `fmt`, automatically deriving the output filename by replacing the extension.
        /// Example: convert_to("song.wav", Format::Flac) -> writes "song.flac".
        inline ConvertResult convert_to(
            const std::string& input_path,
            Format fmt,
            const ConvertOptions& opts = ConvertOptions())
        {
            if (fmt == Format::Auto)
                throw FileConvertError("convert_to: explicit target Format is required (not Format::Auto)");

            std::filesystem::path out_p(input_path);
            out_p.replace_extension(extension_for(fmt));

            ConvertOptions effective = opts;
            effective.format = fmt;
            return convert(input_path, out_p.string(), effective);
        }

        /// Convert a single rendered WAV into multiple target formats (e.g., {Format::Mp3, Format::Flac, Format::Ogg}).
        /// If `opts.delete_source` is true, the source WAV is removed only after all conversions succeed.
        inline std::vector<ConvertResult> convert_many(
            const std::string& input_path,
            const std::vector<Format>& formats,
            const ConvertOptions& opts = ConvertOptions())
        {
            std::vector<ConvertResult> results;
            results.reserve(formats.size());

            ConvertOptions per_file = opts;
            per_file.delete_source = false;

            for (Format fmt : formats) {
                results.push_back(convert_to(input_path, fmt, per_file));
            }

            if (opts.delete_source && !results.empty()) {
                std::error_code ec;
                std::filesystem::remove(std::filesystem::path(input_path), ec);
            }
            return results;
        }

    } // namespace files
} // namespace wauvio
