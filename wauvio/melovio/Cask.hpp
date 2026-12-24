#ifndef CASK_HPP_INCLUDED
#define CASK_HPP_INCLUDED
/**
 * @file cask.hpp
 * @brief Cask v1.0.0 — Single-header C++17 binary serialization library
 *
 * Safe, portable, zero-dependency binary serialization for modern C++17.
 * Rebranded and rebuilt from SimpleDat with endian-portable wire encoding,
 * RTTI-free 64-bit type fingerprints, CRC-32 integrity checks, built-in
 * LZ77 compression, full STL vocabulary support, non-throwing Result<T>
 * APIs, header inspection, and race-free atomic file saves.
 *
 * Wire Format (Cask v1, 28-byte fixed header, explicit Little-Endian):
 *
 *   Offset  Size  Field
 *   ------  ----  -------------------------------------------------------
 *   0       4     Magic bytes: 'C', 'A', 'S', 'K' (0x43 0x41 0x53 0x4B)
 *   4       2     Format version: 0x0001 (uint16_t LE)
 *   6       2     Flags bitmask (uint16_t LE; bit 0 = LZ77 compressed)
 *   8       8     Portable 64-bit FNV-1a type fingerprint (uint64_t LE)
 *   16      4     Stored payload size in bytes (uint32_t LE)
 *   20      4     Uncompressed payload size in bytes (uint32_t LE)
 *   24      4     CRC-32 (IEEE 802.3) of stored payload bytes (uint32_t LE)
 *   28      N     Payload bytes (raw or LZ77-compressed)
 *
 * Quick Start:
 *   #include "cask.hpp"
 *
 *   struct Player {
 *       std::string name;
 *       int level = 1;
 *       std::vector<float> scores;
 *   };
 *   CASK_STRUCT(Player, name, level, scores)
 *
 *   cask::save("save.cask", player);
 *   auto loaded = cask::load<Player>("save.cask");
 *
 * Compile:
 *   g++ -std=c++17 -Wall -Wextra -Wpedantic your_app.cpp
 *
 * License: MIT
 */

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

namespace cask {

// ============================================================================
// 1. Library Version & Configurable Safety Limits
// ============================================================================

inline constexpr const char* LIBRARY_VERSION = "1.0.0";
inline constexpr std::uint16_t FORMAT_VERSION = 0x0001u;

#ifndef CASK_MAX_FILE_BYTES
inline constexpr std::size_t MAX_FILE_BYTES = 512u * 1024u * 1024u;  // 512 MiB: projects carry their audio clips uncompressed
#else
inline constexpr std::size_t MAX_FILE_BYTES = static_cast<std::size_t>(CASK_MAX_FILE_BYTES);
#endif

#ifndef CASK_MAX_COLLECTION_ELEMENTS
inline constexpr std::uint64_t MAX_COLLECTION_ELEMENTS = 64u * 1024u * 1024u;
#else
inline constexpr std::uint64_t MAX_COLLECTION_ELEMENTS =
    static_cast<std::uint64_t>(CASK_MAX_COLLECTION_ELEMENTS);
#endif

#ifndef CASK_MAX_NESTING_DEPTH
inline constexpr std::size_t MAX_NESTING_DEPTH = 64u;
#else
inline constexpr std::size_t MAX_NESTING_DEPTH = static_cast<std::size_t>(CASK_MAX_NESTING_DEPTH);
#endif

inline constexpr std::uint64_t MAX_STRING_BYTES = static_cast<std::uint64_t>(MAX_FILE_BYTES);

// ============================================================================
// 2. Error Codes, Exceptions & Non-Throwing Result<T>
// ============================================================================

enum class ErrorCode : std::uint8_t {
    Ok = 0,
    FileIO,
    DataCorrupt,
    VersionMismatch,
    TypeMismatch,
    ChecksumMismatch,
    SizeLimitExceeded,
    CompressionError,
    NestingDepthExceeded
};

class Error : public std::runtime_error {
public:
    Error(ErrorCode code, const std::string& msg)
        : std::runtime_error(msg), code_(code) {}

    ErrorCode code() const noexcept { return code_; }

private:
    ErrorCode code_;
};

class FileError : public Error {
public:
    explicit FileError(const std::string& msg) : Error(ErrorCode::FileIO, msg) {}
};

class DataError : public Error {
public:
    explicit DataError(const std::string& msg, ErrorCode code = ErrorCode::DataCorrupt)
        : Error(code, msg) {}
};

class VersionError : public DataError {
public:
    explicit VersionError(const std::string& msg)
        : DataError(msg, ErrorCode::VersionMismatch) {}
};

class TypeMismatchError : public DataError {
public:
    explicit TypeMismatchError(const std::string& msg)
        : DataError(msg, ErrorCode::TypeMismatch) {}
};

class ChecksumError : public DataError {
public:
    explicit ChecksumError(const std::string& msg)
        : DataError(msg, ErrorCode::ChecksumMismatch) {}
};

class SizeError : public DataError {
public:
    explicit SizeError(const std::string& msg)
        : DataError(msg, ErrorCode::SizeLimitExceeded) {}
};

class CompressionError : public DataError {
public:
    explicit CompressionError(const std::string& msg)
        : DataError(msg, ErrorCode::CompressionError) {}
};

template <typename T>
class Result {
public:
    static Result success(T val) {
        return Result(std::move(val));
    }

    static Result failure(ErrorCode code, std::string msg) {
        return Result(code, std::move(msg));
    }

    bool ok() const noexcept { return code_ == ErrorCode::Ok; }
    explicit operator bool() const noexcept { return ok(); }

    ErrorCode code() const noexcept { return code_; }
    const std::string& error() const noexcept { return error_; }

    T& value() & {
        if (!ok()) throw Error(code_, error_);
        return *value_;
    }

    const T& value() const& {
        if (!ok()) throw Error(code_, error_);
        return *value_;
    }

    T&& value() && {
        if (!ok()) throw Error(code_, error_);
        return std::move(*value_);
    }

    template <typename U>
    T value_or(U&& fallback) const& {
        return ok() ? *value_ : static_cast<T>(std::forward<U>(fallback));
    }

    template <typename U>
    T value_or(U&& fallback) && {
        return ok() ? std::move(*value_) : static_cast<T>(std::forward<U>(fallback));
    }

private:
    explicit Result(T val)
        : value_(std::move(val)), code_(ErrorCode::Ok) {}

    Result(ErrorCode code, std::string msg)
        : value_(std::nullopt), code_(code), error_(std::move(msg)) {}

    std::optional<T> value_;
    ErrorCode code_;
    std::string error_;
};

template <>
class Result<void> {
public:
    static Result success() {
        return Result();
    }

    static Result failure(ErrorCode code, std::string msg) {
        return Result(code, std::move(msg));
    }

    bool ok() const noexcept { return code_ == ErrorCode::Ok; }
    explicit operator bool() const noexcept { return ok(); }

    ErrorCode code() const noexcept { return code_; }
    const std::string& error() const noexcept { return error_; }

private:
    Result() : code_(ErrorCode::Ok) {}
    Result(ErrorCode code, std::string msg)
        : code_(code), error_(std::move(msg)) {}

    ErrorCode code_;
    std::string error_;
};

// ============================================================================
// 3. Options & Header Inspection Metadata
// ============================================================================

struct SaveOptions {
    bool compress = false;          ///< Enable built-in LZ77 payload compression
    bool skip_type_check = false;   ///< Store FLAG_NO_TYPE_CHECK (advanced use)
};

struct FileInfo {
    std::uint16_t format_version = 0;
    std::uint16_t flags = 0;
    bool compressed = false;
    bool type_checked = true;
    std::uint64_t type_fingerprint = 0;
    std::uint32_t stored_payload_size = 0;
    std::uint32_t uncompressed_payload_size = 0;
    std::uint32_t checksum = 0;
    bool checksum_valid = false;
};

// ============================================================================
// 4. Public Extension Points (Forward Declarations)
// ============================================================================

namespace detail {
class ByteWriter;
class ByteReader;
class TypeHasher;
} // namespace detail

/**
 * Primary serializer extension point.
 * Specialize `cask::Serializer<MyType>` for complete custom control.
 */
template <typename T, typename Enable = void>
struct Serializer;

/**
 * Portable, RTTI-free type fingerprint extension point.
 * Specialize `cask::TypeTag<MyType>` if writing a manual `cask::Serializer<MyType>`.
 */
template <typename T, typename Enable = void>
struct TypeTag;

// ============================================================================
// 5. Internal Implementation
// ============================================================================

namespace detail {

// ----------------------------------------------------------------------------
// 5.1 Wire Format Constants
// ----------------------------------------------------------------------------

inline constexpr std::array<std::uint8_t, 4> MAGIC = {'C', 'A', 'S', 'K'};
inline constexpr std::array<std::uint8_t, 4> LEGACY_SDAT_LE = {'T', 'A', 'D', 'S'};
inline constexpr std::array<std::uint8_t, 4> LEGACY_SDAT_BE = {'S', 'D', 'A', 'T'};

inline constexpr std::uint16_t FLAG_NONE          = 0x0000u;
inline constexpr std::uint16_t FLAG_COMPRESSED    = 0x0001u;
inline constexpr std::uint16_t FLAG_NO_TYPE_CHECK = 0x0002u;
inline constexpr std::uint16_t FLAGS_KNOWN_MASK   = FLAG_COMPRESSED | FLAG_NO_TYPE_CHECK;

inline constexpr std::size_t HEADER_SIZE = 28u;

// ----------------------------------------------------------------------------
// 5.2 Portable Little-Endian Encoding / Decoding
// ----------------------------------------------------------------------------

inline void encode_u16_le(std::uint8_t* dst, std::uint16_t v) noexcept {
    dst[0] = static_cast<std::uint8_t>(v & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((v >> 8u) & 0xFFu);
}

inline void encode_u32_le(std::uint8_t* dst, std::uint32_t v) noexcept {
    dst[0] = static_cast<std::uint8_t>(v & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((v >> 8u) & 0xFFu);
    dst[2] = static_cast<std::uint8_t>((v >> 16u) & 0xFFu);
    dst[3] = static_cast<std::uint8_t>((v >> 24u) & 0xFFu);
}

inline void encode_u64_le(std::uint8_t* dst, std::uint64_t v) noexcept {
    dst[0] = static_cast<std::uint8_t>(v & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((v >> 8u) & 0xFFu);
    dst[2] = static_cast<std::uint8_t>((v >> 16u) & 0xFFu);
    dst[3] = static_cast<std::uint8_t>((v >> 24u) & 0xFFu);
    dst[4] = static_cast<std::uint8_t>((v >> 32u) & 0xFFu);
    dst[5] = static_cast<std::uint8_t>((v >> 40u) & 0xFFu);
    dst[6] = static_cast<std::uint8_t>((v >> 48u) & 0xFFu);
    dst[7] = static_cast<std::uint8_t>((v >> 56u) & 0xFFu);
}

inline std::uint16_t decode_u16_le(const std::uint8_t* src) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(src[0]) |
        (static_cast<std::uint16_t>(src[1]) << 8u));
}

inline std::uint32_t decode_u32_le(const std::uint8_t* src) noexcept {
    return static_cast<std::uint32_t>(src[0]) |
           (static_cast<std::uint32_t>(src[1]) << 8u) |
           (static_cast<std::uint32_t>(src[2]) << 16u) |
           (static_cast<std::uint32_t>(src[3]) << 24u);
}

inline std::uint64_t decode_u64_le(const std::uint8_t* src) noexcept {
    return static_cast<std::uint64_t>(src[0]) |
           (static_cast<std::uint64_t>(src[1]) << 8u) |
           (static_cast<std::uint64_t>(src[2]) << 16u) |
           (static_cast<std::uint64_t>(src[3]) << 24u) |
           (static_cast<std::uint64_t>(src[4]) << 32u) |
           (static_cast<std::uint64_t>(src[5]) << 40u) |
           (static_cast<std::uint64_t>(src[6]) << 48u) |
           (static_cast<std::uint64_t>(src[7]) << 56u);
}

inline bool is_host_little_endian() noexcept {
    const std::uint16_t test = 0x0001u;
    std::uint8_t first_byte = 0;
    std::memcpy(&first_byte, &test, 1);
    return first_byte == 0x01u;
}

// ----------------------------------------------------------------------------
// 5.3 CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320)
// ----------------------------------------------------------------------------

inline std::uint32_t crc32(const std::uint8_t* data, std::size_t len) noexcept {
    static const auto table = []() noexcept {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256u; ++i) {
            std::uint32_t c = i;
            for (int bit = 0; bit < 8; ++bit) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1u)) : (c >> 1u);
            }
            t[i] = c;
        }
        return t;
    }();

    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8u);
    }
    return crc ^ 0xFFFFFFFFu;
}

// ----------------------------------------------------------------------------
// 5.4 Portable 64-bit FNV-1a Type Hashing (RTTI-Free)
// ----------------------------------------------------------------------------

inline constexpr std::uint64_t FNV1A64_OFFSET = 14695981039346656037ull;
inline constexpr std::uint64_t FNV1A64_PRIME  = 1099511628211ull;

inline constexpr std::uint64_t fnv1a_update(std::uint64_t h, std::uint8_t byte) noexcept {
    h ^= static_cast<std::uint64_t>(byte);
    h *= FNV1A64_PRIME;
    return h;
}

inline constexpr std::uint64_t fnv1a_str(std::uint64_t h, std::string_view s) noexcept {
    for (char c : s) {
        h = fnv1a_update(h, static_cast<std::uint8_t>(c));
    }
    return h;
}

inline constexpr std::uint64_t fnv1a_u64(std::uint64_t h, std::uint64_t v) noexcept {
    for (int i = 0; i < 8; ++i) {
        h = fnv1a_update(h, static_cast<std::uint8_t>((v >> (i * 8)) & 0xFFu));
    }
    return h;
}

// ----------------------------------------------------------------------------
// 5.5 ByteWriter & ByteReader (Fast, Bounds-Checked In-Memory Buffers)
// ----------------------------------------------------------------------------

class ByteWriter {
public:
    explicit ByteWriter(std::size_t initial_capacity = 256u) {
        buf_.reserve(initial_capacity);
    }

    void write_bytes(const void* src, std::size_t n) {
        if (n == 0) return;
        const auto* ptr = static_cast<const std::uint8_t*>(src);
        buf_.insert(buf_.end(), ptr, ptr + n);
    }

    void write_u8(std::uint8_t v) { buf_.push_back(v); }

    void write_u16(std::uint16_t v) {
        std::uint8_t tmp[2];
        encode_u16_le(tmp, v);
        write_bytes(tmp, 2);
    }

    void write_u32(std::uint32_t v) {
        std::uint8_t tmp[4];
        encode_u32_le(tmp, v);
        write_bytes(tmp, 4);
    }

    void write_u64(std::uint64_t v) {
        std::uint8_t tmp[8];
        encode_u64_le(tmp, v);
        write_bytes(tmp, 8);
    }

    const std::vector<std::uint8_t>& buffer() const noexcept { return buf_; }
    std::vector<std::uint8_t> take_buffer() noexcept { return std::move(buf_); }
    std::size_t size() const noexcept { return buf_.size(); }

    void enter_scope() {
        if (depth_ >= MAX_NESTING_DEPTH) {
            throw DataError("Maximum serialization nesting depth exceeded",
                            ErrorCode::NestingDepthExceeded);
        }
        ++depth_;
    }

    void leave_scope() noexcept {
        if (depth_ > 0) --depth_;
    }

private:
    std::vector<std::uint8_t> buf_;
    std::size_t depth_ = 0;
};

class ByteReader {
public:
    ByteReader(const std::uint8_t* data, std::size_t size) noexcept
        : data_(data), size_(size), pos_(0), depth_(0) {}

    std::size_t remaining() const noexcept { return size_ - pos_; }
    std::size_t position() const noexcept { return pos_; }

    void read_bytes(void* dst, std::size_t n) {
        if (n > remaining()) {
            throw DataError("Unexpected end of data: payload is truncated or corrupted");
        }
        if (n > 0) {
            std::memcpy(dst, data_ + pos_, n);
            pos_ += n;
        }
    }

    std::uint8_t read_u8() {
        std::uint8_t v = 0;
        read_bytes(&v, 1);
        return v;
    }

    std::uint16_t read_u16() {
        std::uint8_t tmp[2];
        read_bytes(tmp, 2);
        return decode_u16_le(tmp);
    }

    std::uint32_t read_u32() {
        std::uint8_t tmp[4];
        read_bytes(tmp, 4);
        return decode_u32_le(tmp);
    }

    std::uint64_t read_u64() {
        std::uint8_t tmp[8];
        read_bytes(tmp, 8);
        return decode_u64_le(tmp);
    }

    /**
     * Read and defensively validate a container element count.
     * Enforces both MAX_COLLECTION_ELEMENTS and physical payload availability
     * (each element occupies at least `min_bytes_per_elem` bytes) to prevent
     * integer overflow or OOM allocations from corrupted count fields.
     */
    std::size_t read_count(const char* context, std::size_t min_bytes_per_elem = 1u) {
        const std::uint64_t count = read_u64();
        if (count > MAX_COLLECTION_ELEMENTS) {
            std::ostringstream oss;
            oss << "Corrupt data: " << context << " claims " << count
                << " elements (limit " << MAX_COLLECTION_ELEMENTS << ")";
            throw DataError(oss.str());
        }
        if (min_bytes_per_elem > 0) {
            const std::size_t max_possible = remaining() / min_bytes_per_elem;
            if (count > static_cast<std::uint64_t>(max_possible)) {
                std::ostringstream oss;
                oss << "Corrupt data: " << context << " claims " << count
                    << " elements, exceeding remaining payload (" << remaining() << " bytes)";
                throw DataError(oss.str());
            }
        }
        return static_cast<std::size_t>(count);
    }

    std::size_t read_string_length() {
        const std::uint64_t len = read_u64();
        if (len > MAX_STRING_BYTES || len > static_cast<std::uint64_t>(remaining())) {
            std::ostringstream oss;
            oss << "Corrupt data: std::string claims length " << len
                << " bytes (remaining " << remaining() << " bytes)";
            throw DataError(oss.str());
        }
        return static_cast<std::size_t>(len);
    }

    void enter_scope() {
        if (depth_ >= MAX_NESTING_DEPTH) {
            throw DataError("Maximum deserialization nesting depth exceeded",
                            ErrorCode::NestingDepthExceeded);
        }
        ++depth_;
    }

    void leave_scope() noexcept {
        if (depth_ > 0) --depth_;
    }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_;
    std::size_t depth_;
};

struct ScopeGuard {
    ByteWriter* writer = nullptr;
    ByteReader* reader = nullptr;

    explicit ScopeGuard(ByteWriter& w) : writer(&w) { writer->enter_scope(); }
    explicit ScopeGuard(ByteReader& r) : reader(&r) { reader->enter_scope(); }
    ~ScopeGuard() noexcept {
        if (writer) writer->leave_scope();
        if (reader) reader->leave_scope();
    }
    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
};

// ----------------------------------------------------------------------------
// 5.6 Built-in Zero-Dependency LZ77 Block Codec
//
// Format: stream of tokens.
//   Token byte `t`:
//     - If (t & 0x80) == 0: Literal run of length (t + 1) in [1..128],
//       followed by (t + 1) raw literal bytes.
//     - If (t & 0x80) != 0: Back-reference match.
//       length = (t & 0x7F) + 3  (in [3..130])
//       followed by uint16_t LE offset in [1..65535].
// ----------------------------------------------------------------------------

inline std::vector<std::uint8_t> lz_compress(const std::uint8_t* src, std::size_t len) {
    std::vector<std::uint8_t> out;
    if (len == 0) return out;
    out.reserve(len + (len / 128u) + 2u);

    constexpr std::size_t HASH_BITS = 14u;
    constexpr std::size_t HASH_SIZE = 1u << HASH_BITS;
    constexpr std::size_t MAX_OFFSET = 65535u;
    constexpr std::size_t MIN_MATCH = 3u;
    constexpr std::size_t MAX_MATCH = 130u;

    std::vector<std::uint32_t> head(HASH_SIZE, 0xFFFFFFFFu);

    auto hash3 = [](const std::uint8_t* p) noexcept -> std::size_t {
        const std::uint32_t v =
            static_cast<std::uint32_t>(p[0]) |
            (static_cast<std::uint32_t>(p[1]) << 8u) |
            (static_cast<std::uint32_t>(p[2]) << 16u);
        return ((v * 2654435761u) >> (32u - HASH_BITS)) & (HASH_SIZE - 1u);
    };

    std::size_t pos = 0;
    std::size_t lit_start = 0;

    auto flush_literals = [&](std::size_t end) {
        while (lit_start < end) {
            const std::size_t chunk = std::min<std::size_t>(128u, end - lit_start);
            out.push_back(static_cast<std::uint8_t>(chunk - 1u));
            out.insert(out.end(), src + lit_start, src + lit_start + chunk);
            lit_start += chunk;
        }
    };

    while (pos < len) {
        std::size_t best_len = 0;
        std::size_t best_off = 0;

        if (pos + MIN_MATCH <= len) {
            const std::size_t h = hash3(src + pos);
            const std::uint32_t prev = head[h];
            head[h] = static_cast<std::uint32_t>(pos);

            if (prev != 0xFFFFFFFFu && pos > prev && (pos - prev) <= MAX_OFFSET) {
                const std::size_t max_l = std::min<std::size_t>(MAX_MATCH, len - pos);
                std::size_t l = 0;
                while (l < max_l && src[prev + l] == src[pos + l]) {
                    ++l;
                }
                if (l >= MIN_MATCH) {
                    best_len = l;
                    best_off = pos - prev;
                }
            }
        }

        if (best_len >= MIN_MATCH) {
            flush_literals(pos);
            out.push_back(static_cast<std::uint8_t>(0x80u | (best_len - MIN_MATCH)));
            std::uint8_t off_bytes[2];
            encode_u16_le(off_bytes, static_cast<std::uint16_t>(best_off));
            out.push_back(off_bytes[0]);
            out.push_back(off_bytes[1]);

            // Update hash table for intermediate positions for better ratio
            const std::size_t limit = std::min<std::size_t>(pos + best_len,
                                                            len >= MIN_MATCH ? len - MIN_MATCH + 1u : 0u);
            for (std::size_t k = pos + 1u; k < limit; ++k) {
                head[hash3(src + k)] = static_cast<std::uint32_t>(k);
            }
            pos += best_len;
            lit_start = pos;
        } else {
            ++pos;
        }
    }

    flush_literals(len);
    return out;
}

inline std::vector<std::uint8_t> lz_decompress(const std::uint8_t* src,
                                               std::size_t src_len,
                                               std::size_t expected_out_len) {
    if (expected_out_len > MAX_FILE_BYTES) {
        throw SizeError("Compressed payload claims uncompressed size exceeding MAX_FILE_BYTES");
    }

    std::vector<std::uint8_t> out;
    out.reserve(expected_out_len);

    std::size_t pos = 0;
    while (pos < src_len) {
        const std::uint8_t token = src[pos++];
        if ((token & 0x80u) == 0u) {
            const std::size_t lit_len = static_cast<std::size_t>(token) + 1u;
            if (pos + lit_len > src_len) {
                throw CompressionError("Corrupt compressed stream: truncated literal run");
            }
            if (out.size() + lit_len > expected_out_len) {
                throw CompressionError("Corrupt compressed stream: literal run exceeds uncompressed size");
            }
            out.insert(out.end(), src + pos, src + pos + lit_len);
            pos += lit_len;
        } else {
            const std::size_t match_len = static_cast<std::size_t>(token & 0x7Fu) + 3u;
            if (pos + 2u > src_len) {
                throw CompressionError("Corrupt compressed stream: truncated match offset");
            }
            const std::size_t offset = static_cast<std::size_t>(decode_u16_le(src + pos));
            pos += 2u;
            if (offset == 0u || offset > out.size()) {
                throw CompressionError("Corrupt compressed stream: invalid back-reference offset");
            }
            if (out.size() + match_len > expected_out_len) {
                throw CompressionError("Corrupt compressed stream: match exceeds uncompressed size");
            }
            // Byte-by-byte copy handles overlapping RLE-style matches cleanly
            const std::size_t start = out.size() - offset;
            for (std::size_t i = 0; i < match_len; ++i) {
                out.push_back(out[start + i]);
            }
        }
    }

    if (out.size() != expected_out_len) {
        throw CompressionError("Corrupt compressed stream: decompressed size mismatch");
    }
    return out;
}

// ----------------------------------------------------------------------------
// 5.7 Intrusive Archive Support (`t.serialize(ar)`)
// ----------------------------------------------------------------------------

class WriteArchive {
public:
    explicit WriteArchive(ByteWriter& w) noexcept : w_(w) {}

    template <typename... Args>
    void operator()(const Args&... args) {
        (Serializer<std::decay_t<Args>>::write(w_, args), ...);
    }

private:
    ByteWriter& w_;
};

class ReadArchive {
public:
    explicit ReadArchive(ByteReader& r) noexcept : r_(r) {}

    template <typename... Args>
    void operator()(Args&... args) {
        ((args = Serializer<std::decay_t<Args>>::read(r_)), ...);
    }

private:
    ByteReader& r_;
};

class TypeHashArchive {
public:
    explicit TypeHashArchive(std::uint64_t& h) noexcept : h_(h) {}

    template <typename... Args>
    void operator()(const Args&...) {
        ((h_ = fnv1a_u64(h_, TypeTag<std::decay_t<Args>>::hash()),
          h_ = fnv1a_update(h_, ',')), ...);
    }

private:
    std::uint64_t& h_;
};

template <typename T, typename = void>
struct has_intrusive_serialize : std::false_type {};

template <typename T>
struct has_intrusive_serialize<
    T,
    std::void_t<decltype(std::declval<T&>().serialize(std::declval<ReadArchive&>())),
                decltype(std::declval<T&>().serialize(std::declval<WriteArchive&>()))>>
    : std::true_type {};

template <typename T>
inline constexpr bool has_intrusive_serialize_v = has_intrusive_serialize<T>::value;

// ----------------------------------------------------------------------------
// 5.8 Race-Free Atomic TempFileGuard
// ----------------------------------------------------------------------------

inline std::uint64_t current_pid() noexcept {
#if defined(_WIN32)
    return static_cast<std::uint64_t>(_getpid());
#else
    return static_cast<std::uint64_t>(::getpid());
#endif
}

inline std::filesystem::path make_unique_tmp_path(const std::filesystem::path& dest) {
    static std::atomic<std::uint64_t> counter{0};
    const std::uint64_t seq = counter.fetch_add(1u, std::memory_order_relaxed);
    std::ostringstream suffix;
    suffix << ".tmp." << current_pid() << "." << seq;
    std::filesystem::path tmp = dest;
    tmp += suffix.str();
    return tmp;
}

class TempFileGuard {
public:
    explicit TempFileGuard(const std::filesystem::path& dest_path)
        : dest_path_(dest_path)
        , tmp_path_(make_unique_tmp_path(dest_path))
        , committed_(false)
    {
        stream_.open(tmp_path_, std::ios::binary | std::ios::trunc);
        if (!stream_) {
            throw FileError("Cannot open temporary file for writing: " + tmp_path_.string());
        }
    }

    TempFileGuard(const TempFileGuard&) = delete;
    TempFileGuard& operator=(const TempFileGuard&) = delete;

    ~TempFileGuard() noexcept {
        if (!committed_) {
            if (stream_.is_open()) stream_.close();
            std::error_code ec;
            std::filesystem::remove(tmp_path_, ec);
        }
    }

    void write_all(const std::uint8_t* data, std::size_t size) {
        if (size == 0) return;
        stream_.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
        if (!stream_) {
            throw FileError("Write failure while writing temporary file: " + tmp_path_.string());
        }
    }

    void commit() {
        stream_.flush();
        if (!stream_) {
            throw FileError("Flush failure on temporary file: " + tmp_path_.string());
        }
        stream_.close();

        std::error_code ec;
        std::filesystem::rename(tmp_path_, dest_path_, ec);
        if (ec) {
            std::error_code ignore;
            std::filesystem::remove(tmp_path_, ignore);
            throw FileError("Atomic rename failed (" + tmp_path_.string() + " -> " +
                            dest_path_.string() + "): " + ec.message());
        }
        committed_ = true;
    }

private:
    std::filesystem::path dest_path_;
    std::filesystem::path tmp_path_;
    std::ofstream stream_;
    bool committed_;
};

} // namespace detail

// ============================================================================
// 6. Portable RTTI-Free TypeTag<T> Specializations
// ============================================================================

template <typename T, typename Enable>
struct TypeTag {
    static std::uint64_t hash() noexcept {
        if constexpr (detail::has_intrusive_serialize_v<T>) {
            std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "intrusive{");
            T dummy{};
            detail::TypeHashArchive ar(h);
            dummy.serialize(ar);
            h = detail::fnv1a_update(h, '}');
            return h;
        } else {
            static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>,
                          "Cask: no TypeTag<T> defined for this type. "
                          "Use CASK_STRUCT(T, ...), define serialize(Archive&), "
                          "or specialize cask::TypeTag<T>.");
            return detail::FNV1A64_OFFSET;
        }
    }
};

// Arithmetic & Enum TypeTags (canonical size/signedness names — compiler independent!)
template <> struct TypeTag<bool> {
    static constexpr std::uint64_t hash() noexcept {
        return detail::fnv1a_str(detail::FNV1A64_OFFSET, "bool");
    }
};

template <typename T>
struct TypeTag<T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>>> {
    static constexpr std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET,
                                            std::is_signed_v<T> ? "i" : "u");
        return detail::fnv1a_u64(h, static_cast<std::uint64_t>(sizeof(T)));
    }
};

template <typename T>
struct TypeTag<T, std::enable_if_t<std::is_floating_point_v<T>>> {
    static constexpr std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "f");
        return detail::fnv1a_u64(h, static_cast<std::uint64_t>(sizeof(T)));
    }
};

template <typename T>
struct TypeTag<T, std::enable_if_t<std::is_enum_v<T>>> {
    static constexpr std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "enum:");
        return detail::fnv1a_u64(h, TypeTag<std::underlying_type_t<T>>::hash());
    }
};

template <> struct TypeTag<std::string> {
    static constexpr std::uint64_t hash() noexcept {
        return detail::fnv1a_str(detail::FNV1A64_OFFSET, "str");
    }
};

template <> struct TypeTag<std::filesystem::path> {
    static constexpr std::uint64_t hash() noexcept {
        return detail::fnv1a_str(detail::FNV1A64_OFFSET, "path");
    }
};

template <typename T> struct TypeTag<std::vector<T>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "vec<");
        return detail::fnv1a_u64(h, TypeTag<T>::hash());
    }
};

template <typename T, std::size_t N> struct TypeTag<std::array<T, N>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "arr<");
        h = detail::fnv1a_u64(h, TypeTag<T>::hash());
        return detail::fnv1a_u64(h, static_cast<std::uint64_t>(N));
    }
};

template <typename T> struct TypeTag<std::deque<T>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "deq<");
        return detail::fnv1a_u64(h, TypeTag<T>::hash());
    }
};

template <typename T> struct TypeTag<std::list<T>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "lst<");
        return detail::fnv1a_u64(h, TypeTag<T>::hash());
    }
};

template <typename K, typename V> struct TypeTag<std::map<K, V>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "map<");
        h = detail::fnv1a_u64(h, TypeTag<K>::hash());
        return detail::fnv1a_u64(h, TypeTag<V>::hash());
    }
};

template <typename K, typename V> struct TypeTag<std::unordered_map<K, V>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "umap<");
        h = detail::fnv1a_u64(h, TypeTag<K>::hash());
        return detail::fnv1a_u64(h, TypeTag<V>::hash());
    }
};

template <typename T> struct TypeTag<std::set<T>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "set<");
        return detail::fnv1a_u64(h, TypeTag<T>::hash());
    }
};

template <typename T> struct TypeTag<std::unordered_set<T>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "uset<");
        return detail::fnv1a_u64(h, TypeTag<T>::hash());
    }
};

template <typename A, typename B> struct TypeTag<std::pair<A, B>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "pair<");
        h = detail::fnv1a_u64(h, TypeTag<A>::hash());
        return detail::fnv1a_u64(h, TypeTag<B>::hash());
    }
};

template <typename... Ts> struct TypeTag<std::tuple<Ts...>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "tuple<");
        ((h = detail::fnv1a_u64(h, TypeTag<Ts>::hash())), ...);
        return h;
    }
};

template <typename T> struct TypeTag<std::optional<T>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "opt<");
        return detail::fnv1a_u64(h, TypeTag<T>::hash());
    }
};

template <typename... Ts> struct TypeTag<std::variant<Ts...>> {
    static std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "var<");
        ((h = detail::fnv1a_u64(h, TypeTag<Ts>::hash())), ...);
        return h;
    }
};

template <typename Rep, typename Period>
struct TypeTag<std::chrono::duration<Rep, Period>> {
    static constexpr std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "dur<");
        h = detail::fnv1a_u64(h, TypeTag<Rep>::hash());
        h = detail::fnv1a_u64(h, static_cast<std::uint64_t>(Period::num));
        return detail::fnv1a_u64(h, static_cast<std::uint64_t>(Period::den));
    }
};

template <typename Clock, typename Duration>
struct TypeTag<std::chrono::time_point<Clock, Duration>> {
    static constexpr std::uint64_t hash() noexcept {
        std::uint64_t h = detail::fnv1a_str(detail::FNV1A64_OFFSET, "tp<");
        return detail::fnv1a_u64(h, TypeTag<Duration>::hash());
    }
};

// ============================================================================
// 7. Serializer<T> Specializations (Scalars, Enums, STL & Intrusive Types)
// ============================================================================

// Primary template: supports intrusive `serialize(Archive&)`, otherwise fails cleanly
template <typename T, typename Enable>
struct Serializer {
    static_assert(
        detail::has_intrusive_serialize_v<T>,
        "Cask: no serializer defined for this type (pointers and raw unannotated structs "
        "are intentionally rejected to prevent UB/padding leaks). "
        "Use CASK_STRUCT(MyType, field1, field2), add a `serialize(Archive&)` method, "
        "or specialize `cask::Serializer<MyType>`.");

    static void write(detail::ByteWriter& w, const T& value) {
        detail::ScopeGuard guard(w);
        detail::WriteArchive ar(w);
        const_cast<T&>(value).serialize(ar);
    }

    static T read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        T value{};
        detail::ReadArchive ar(r);
        value.serialize(ar);
        return value;
    }
};

// bool (always 1 byte: 0x00 or 0x01; rejects corrupt values > 1)
template <>
struct Serializer<bool> {
    static void write(detail::ByteWriter& w, bool v) {
        w.write_u8(v ? 1u : 0u);
    }
    static bool read(detail::ByteReader& r) {
        const std::uint8_t b = r.read_u8();
        if (b > 1u) {
            throw DataError("Corrupt data: invalid boolean byte value");
        }
        return b == 1u;
    }
};

// Fixed-width & built-in integers (explicit Little-Endian)
template <typename T>
struct Serializer<T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>>> {
    using Unsigned = std::make_unsigned_t<T>;

    static void write(detail::ByteWriter& w, T value) {
        const auto u = static_cast<Unsigned>(value);
        if constexpr (sizeof(T) == 1u) {
            w.write_u8(static_cast<std::uint8_t>(u));
        } else if constexpr (sizeof(T) == 2u) {
            w.write_u16(static_cast<std::uint16_t>(u));
        } else if constexpr (sizeof(T) == 4u) {
            w.write_u32(static_cast<std::uint32_t>(u));
        } else if constexpr (sizeof(T) == 8u) {
            w.write_u64(static_cast<std::uint64_t>(u));
        } else {
            static_assert(sizeof(T) <= 8u, "Cask: unsupported integer width");
        }
    }

    static T read(detail::ByteReader& r) {
        if constexpr (sizeof(T) == 1u) {
            return static_cast<T>(r.read_u8());
        } else if constexpr (sizeof(T) == 2u) {
            return static_cast<T>(r.read_u16());
        } else if constexpr (sizeof(T) == 4u) {
            return static_cast<T>(r.read_u32());
        } else if constexpr (sizeof(T) == 8u) {
            return static_cast<T>(r.read_u64());
        } else {
            static_assert(sizeof(T) <= 8u, "Cask: unsupported integer width");
        }
    }
};

// IEEE-754 float (32-bit) & double (64-bit), Little-Endian bit representation
template <>
struct Serializer<float> {
    static_assert(sizeof(float) == 4u && std::numeric_limits<float>::is_iec559,
                  "Cask requires IEEE-754 32-bit float");
    static void write(detail::ByteWriter& w, float v) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, 4u);
        w.write_u32(bits);
    }
    static float read(detail::ByteReader& r) {
        const std::uint32_t bits = r.read_u32();
        float v = 0.0f;
        std::memcpy(&v, &bits, 4u);
        return v;
    }
};

template <>
struct Serializer<double> {
    static_assert(sizeof(double) == 8u && std::numeric_limits<double>::is_iec559,
                  "Cask requires IEEE-754 64-bit double");
    static void write(detail::ByteWriter& w, double v) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &v, 8u);
        w.write_u64(bits);
    }
    static double read(detail::ByteReader& r) {
        const std::uint64_t bits = r.read_u64();
        double v = 0.0;
        std::memcpy(&v, &bits, 8u);
        return v;
    }
};

// Enums & enum classes
template <typename T>
struct Serializer<T, std::enable_if_t<std::is_enum_v<T>>> {
    using Underlying = std::underlying_type_t<T>;
    static void write(detail::ByteWriter& w, T v) {
        Serializer<Underlying>::write(w, static_cast<Underlying>(v));
    }
    static T read(detail::ByteReader& r) {
        return static_cast<T>(Serializer<Underlying>::read(r));
    }
};

// std::string
template <>
struct Serializer<std::string> {
    static void write(detail::ByteWriter& w, const std::string& s) {
        w.write_u64(static_cast<std::uint64_t>(s.size()));
        if (!s.empty()) w.write_bytes(s.data(), s.size());
    }
    static std::string read(detail::ByteReader& r) {
        const std::size_t len = r.read_string_length();
        if (len == 0) return {};
        std::string s(len, '\0');
        r.read_bytes(s.data(), len);
        return s;
    }
};

// std::filesystem::path (portable UTF-8 string, C++17 & C++20 safe)
template <>
struct Serializer<std::filesystem::path> {
    static void write(detail::ByteWriter& w, const std::filesystem::path& p) {
#if defined(__cpp_char8_t)
        const auto u8 = p.u8string();
        std::string s(reinterpret_cast<const char*>(u8.data()), u8.size());
        Serializer<std::string>::write(w, s);
#else
        Serializer<std::string>::write(w, p.u8string());
#endif
    }
    static std::filesystem::path read(detail::ByteReader& r) {
        const std::string s = Serializer<std::string>::read(r);
#if defined(__cpp_char8_t)
        return std::filesystem::path(
            std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
#else
        return std::filesystem::u8path(s);
#endif
    }
};

// std::vector<T> (with safe LE bulk fast-path for arithmetic scalars)
template <typename T>
struct Serializer<std::vector<T>> {
    static constexpr bool kBulkFastPath =
        std::is_arithmetic_v<T> && !std::is_same_v<T, bool> && (sizeof(T) <= 8u);

    static void write(detail::ByteWriter& w, const std::vector<T>& vec) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(vec.size()));
        if constexpr (kBulkFastPath) {
            if (detail::is_host_little_endian()) {
                if (!vec.empty()) w.write_bytes(vec.data(), vec.size() * sizeof(T));
                return;
            }
        }
        for (std::size_t i = 0; i < vec.size(); ++i) {
            Serializer<T>::write(w, static_cast<T>(vec[i]));
        }
    }

    static std::vector<T> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        constexpr std::size_t min_elem = kBulkFastPath ? sizeof(T) : 1u;
        const std::size_t n = r.read_count("std::vector", min_elem);
        std::vector<T> vec;
        if constexpr (kBulkFastPath) {
            vec.resize(n);
            if (detail::is_host_little_endian()) {
                if (n > 0) r.read_bytes(vec.data(), n * sizeof(T));
                return vec;
            }
            for (std::size_t i = 0; i < n; ++i) {
                vec[i] = Serializer<T>::read(r);
            }
        } else {
            vec.reserve(n);
            for (std::size_t i = 0; i < n; ++i) {
                vec.push_back(Serializer<T>::read(r));
            }
        }
        return vec;
    }
};

// std::array<T, N>
template <typename T, std::size_t N>
struct Serializer<std::array<T, N>> {
    static void write(detail::ByteWriter& w, const std::array<T, N>& arr) {
        detail::ScopeGuard guard(w);
        for (std::size_t i = 0; i < N; ++i) {
            Serializer<T>::write(w, arr[i]);
        }
    }
    static std::array<T, N> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        std::array<T, N> arr{};
        for (std::size_t i = 0; i < N; ++i) {
            arr[i] = Serializer<T>::read(r);
        }
        return arr;
    }
};

// std::deque<T>
template <typename T>
struct Serializer<std::deque<T>> {
    static void write(detail::ByteWriter& w, const std::deque<T>& d) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(d.size()));
        for (const auto& elem : d) Serializer<T>::write(w, elem);
    }
    static std::deque<T> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t n = r.read_count("std::deque", 1u);
        std::deque<T> d;
        for (std::size_t i = 0; i < n; ++i) d.push_back(Serializer<T>::read(r));
        return d;
    }
};

// std::list<T>
template <typename T>
struct Serializer<std::list<T>> {
    static void write(detail::ByteWriter& w, const std::list<T>& lst) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(lst.size()));
        for (const auto& elem : lst) Serializer<T>::write(w, elem);
    }
    static std::list<T> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t n = r.read_count("std::list", 1u);
        std::list<T> lst;
        for (std::size_t i = 0; i < n; ++i) lst.push_back(Serializer<T>::read(r));
        return lst;
    }
};

// std::map<K, V>
template <typename K, typename V>
struct Serializer<std::map<K, V>> {
    static void write(detail::ByteWriter& w, const std::map<K, V>& m) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(m.size()));
        for (const auto& [k, v] : m) {
            Serializer<K>::write(w, k);
            Serializer<V>::write(w, v);
        }
    }
    static std::map<K, V> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t n = r.read_count("std::map", 2u);
        std::map<K, V> m;
        for (std::size_t i = 0; i < n; ++i) {
            K k = Serializer<K>::read(r);
            V v = Serializer<V>::read(r);
            m.emplace(std::move(k), std::move(v));
        }
        return m;
    }
};

// std::unordered_map<K, V>
template <typename K, typename V>
struct Serializer<std::unordered_map<K, V>> {
    static void write(detail::ByteWriter& w, const std::unordered_map<K, V>& m) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(m.size()));
        for (const auto& [k, v] : m) {
            Serializer<K>::write(w, k);
            Serializer<V>::write(w, v);
        }
    }
    static std::unordered_map<K, V> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t n = r.read_count("std::unordered_map", 2u);
        std::unordered_map<K, V> m;
        m.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            K k = Serializer<K>::read(r);
            V v = Serializer<V>::read(r);
            m.emplace(std::move(k), std::move(v));
        }
        return m;
    }
};

// std::set<T>
template <typename T>
struct Serializer<std::set<T>> {
    static void write(detail::ByteWriter& w, const std::set<T>& s) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(s.size()));
        for (const auto& elem : s) Serializer<T>::write(w, elem);
    }
    static std::set<T> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t n = r.read_count("std::set", 1u);
        std::set<T> s;
        for (std::size_t i = 0; i < n; ++i) s.insert(Serializer<T>::read(r));
        return s;
    }
};

// std::unordered_set<T>
template <typename T>
struct Serializer<std::unordered_set<T>> {
    static void write(detail::ByteWriter& w, const std::unordered_set<T>& s) {
        detail::ScopeGuard guard(w);
        w.write_u64(static_cast<std::uint64_t>(s.size()));
        for (const auto& elem : s) Serializer<T>::write(w, elem);
    }
    static std::unordered_set<T> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t n = r.read_count("std::unordered_set", 1u);
        std::unordered_set<T> s;
        s.reserve(n);
        for (std::size_t i = 0; i < n; ++i) s.insert(Serializer<T>::read(r));
        return s;
    }
};

// std::pair<A, B>
template <typename A, typename B>
struct Serializer<std::pair<A, B>> {
    static void write(detail::ByteWriter& w, const std::pair<A, B>& p) {
        detail::ScopeGuard guard(w);
        Serializer<A>::write(w, p.first);
        Serializer<B>::write(w, p.second);
    }
    static std::pair<A, B> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        A first = Serializer<A>::read(r);
        B second = Serializer<B>::read(r);
        return {std::move(first), std::move(second)};
    }
};

// std::tuple<Ts...>
template <typename... Ts>
struct Serializer<std::tuple<Ts...>> {
    static void write(detail::ByteWriter& w, const std::tuple<Ts...>& t) {
        detail::ScopeGuard guard(w);
        write_impl(w, t, std::index_sequence_for<Ts...>{});
    }
    static std::tuple<Ts...> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        std::tuple<Ts...> t{};
        read_impl(r, t, std::index_sequence_for<Ts...>{});
        return t;
    }

private:
    template <std::size_t... Is>
    static void write_impl(detail::ByteWriter& w, const std::tuple<Ts...>& t,
                           std::index_sequence<Is...>) {
        (Serializer<std::tuple_element_t<Is, std::tuple<Ts...>>>::write(w, std::get<Is>(t)), ...);
    }

    template <std::size_t... Is>
    static void read_impl(detail::ByteReader& r, std::tuple<Ts...>& t,
                          std::index_sequence<Is...>) {
        ((std::get<Is>(t) =
              Serializer<std::tuple_element_t<Is, std::tuple<Ts...>>>::read(r)), ...);
    }
};

// std::optional<T>
template <typename T>
struct Serializer<std::optional<T>> {
    static void write(detail::ByteWriter& w, const std::optional<T>& opt) {
        detail::ScopeGuard guard(w);
        Serializer<bool>::write(w, opt.has_value());
        if (opt.has_value()) Serializer<T>::write(w, *opt);
    }
    static std::optional<T> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        if (!Serializer<bool>::read(r)) return std::nullopt;
        return Serializer<T>::read(r);
    }
};

// std::variant<Ts...>
template <typename... Ts>
struct Serializer<std::variant<Ts...>> {
    static void write(detail::ByteWriter& w, const std::variant<Ts...>& v) {
        detail::ScopeGuard guard(w);
        if (v.valueless_by_exception()) {
            throw DataError("Cannot serialize valueless std::variant");
        }
        w.write_u32(static_cast<std::uint32_t>(v.index()));
        std::visit([&w](const auto& alt) {
            Serializer<std::decay_t<decltype(alt)>>::write(w, alt);
        }, v);
    }

    static std::variant<Ts...> read(detail::ByteReader& r) {
        detail::ScopeGuard guard(r);
        const std::size_t idx = static_cast<std::size_t>(r.read_u32());
        if (idx >= sizeof...(Ts)) {
            throw DataError("Corrupt data: std::variant index out of range");
        }
        return read_by_index<0u>(r, idx);
    }

private:
    template <std::size_t I>
    static std::variant<Ts...> read_by_index(detail::ByteReader& r, std::size_t idx) {
        if constexpr (I < sizeof...(Ts)) {
            if (idx == I) {
                using Alt = std::variant_alternative_t<I, std::variant<Ts...>>;
                return std::variant<Ts...>(std::in_place_index<I>, Serializer<Alt>::read(r));
            }
            return read_by_index<I + 1u>(r, idx);
        } else {
            throw DataError("Corrupt data: std::variant index out of range");
        }
    }
};

// std::chrono::duration<Rep, Period>
template <typename Rep, typename Period>
struct Serializer<std::chrono::duration<Rep, Period>> {
    static void write(detail::ByteWriter& w, const std::chrono::duration<Rep, Period>& d) {
        Serializer<Rep>::write(w, d.count());
    }
    static std::chrono::duration<Rep, Period> read(detail::ByteReader& r) {
        return std::chrono::duration<Rep, Period>(Serializer<Rep>::read(r));
    }
};

// std::chrono::time_point<Clock, Duration>
template <typename Clock, typename Duration>
struct Serializer<std::chrono::time_point<Clock, Duration>> {
    static void write(detail::ByteWriter& w,
                      const std::chrono::time_point<Clock, Duration>& tp) {
        Serializer<Duration>::write(w, tp.time_since_epoch());
    }
    static std::chrono::time_point<Clock, Duration> read(detail::ByteReader& r) {
        return std::chrono::time_point<Clock, Duration>(Serializer<Duration>::read(r));
    }
};

// ============================================================================
// 8. Framing, Header Parsing & Core Public API
// ============================================================================

namespace detail {

inline FileInfo parse_header_bytes(const std::uint8_t* data, std::size_t total_len) {
    if (total_len < HEADER_SIZE) {
        // Check if it's a tiny file with legacy SimpleDat magic
        if (total_len >= 4u &&
            (std::memcmp(data, LEGACY_SDAT_LE.data(), 4u) == 0 ||
             std::memcmp(data, LEGACY_SDAT_BE.data(), 4u) == 0)) {
            throw VersionError(
                "Legacy SimpleDat ('SDAT') file detected. Cask v1 uses a new portable format; "
                "re-save the data with Cask to migrate.");
        }
        throw DataError("File or buffer is smaller than the 28-byte Cask header");
    }

    if (std::memcmp(data, MAGIC.data(), 4u) != 0) {
        if (std::memcmp(data, LEGACY_SDAT_LE.data(), 4u) == 0 ||
            std::memcmp(data, LEGACY_SDAT_BE.data(), 4u) == 0) {
            throw VersionError(
                "Legacy SimpleDat ('SDAT') file detected. Cask v1 uses a new portable format; "
                "re-save the data with Cask to migrate.");
        }
        throw VersionError("Invalid magic bytes: not a Cask file");
    }

    FileInfo info;
    info.format_version = decode_u16_le(data + 4u);
    if (info.format_version != FORMAT_VERSION) {
        std::ostringstream oss;
        oss << "Unsupported Cask format version 0x" << std::hex << info.format_version
            << " (expected 0x" << FORMAT_VERSION << ")";
        throw VersionError(oss.str());
    }

    info.flags = decode_u16_le(data + 6u);
    if ((info.flags & ~FLAGS_KNOWN_MASK) != 0u) {
        std::ostringstream oss;
        oss << "Unsupported Cask header flags 0x" << std::hex << info.flags;
        throw VersionError(oss.str());
    }

    info.compressed = (info.flags & FLAG_COMPRESSED) != 0u;
    info.type_checked = (info.flags & FLAG_NO_TYPE_CHECK) == 0u;
    info.type_fingerprint = decode_u64_le(data + 8u);
    info.stored_payload_size = decode_u32_le(data + 16u);
    info.uncompressed_payload_size = decode_u32_le(data + 20u);
    info.checksum = decode_u32_le(data + 24u);

    if (static_cast<std::size_t>(info.stored_payload_size) > MAX_FILE_BYTES ||
        HEADER_SIZE + static_cast<std::size_t>(info.stored_payload_size) > MAX_FILE_BYTES) {
        throw SizeError("Header stored payload size exceeds MAX_FILE_BYTES");
    }
    if (static_cast<std::size_t>(info.uncompressed_payload_size) > MAX_FILE_BYTES) {
        throw SizeError("Header uncompressed payload size exceeds MAX_FILE_BYTES");
    }
    if (!info.compressed && info.stored_payload_size != info.uncompressed_payload_size) {
        throw DataError("Corrupt header: uncompressed payload size mismatch");
    }
    if (HEADER_SIZE + static_cast<std::size_t>(info.stored_payload_size) != total_len) {
        throw DataError("Payload size mismatch: file is truncated or has trailing garbage");
    }

    const std::uint32_t computed = crc32(data + HEADER_SIZE, info.stored_payload_size);
    info.checksum_valid = (computed == info.checksum);
    return info;
}

inline std::vector<std::uint8_t> read_file_bytes(const std::filesystem::path& path) {
    std::error_code ec;
    const auto fsize = std::filesystem::file_size(path, ec);
    if (ec) {
        throw FileError("Cannot access file \"" + path.string() + "\": " + ec.message());
    }
    if (fsize > static_cast<std::uintmax_t>(MAX_FILE_BYTES)) {
        std::ostringstream oss;
        oss << "File \"" << path.string() << "\" is " << fsize
            << " bytes, exceeding MAX_FILE_BYTES (" << MAX_FILE_BYTES << " bytes)";
        throw SizeError(oss.str());
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        throw FileError("Cannot open file for reading: " + path.string());
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(fsize));
    if (fsize > 0) {
        ifs.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(fsize));
        if (ifs.gcount() != static_cast<std::streamsize>(fsize)) {
            throw FileError("Short read while reading file: " + path.string());
        }
    }
    return bytes;
}

} // namespace detail

/**
 * @brief Serialize `data` into a framed Cask byte buffer (header + payload).
 */
template <typename T>
std::vector<std::uint8_t> serialize(const T& data, SaveOptions opts = {}) {
    detail::ByteWriter writer;
    Serializer<T>::write(writer, data);
    const std::vector<std::uint8_t> raw_payload = writer.take_buffer();

    if (raw_payload.size() > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()) ||
        raw_payload.size() > MAX_FILE_BYTES) {
        std::ostringstream oss;
        oss << "Serialized payload (" << raw_payload.size()
            << " bytes) exceeds MAX_FILE_BYTES (" << MAX_FILE_BYTES << " bytes)";
        throw SizeError(oss.str());
    }

    std::uint16_t flags = detail::FLAG_NONE;
    if (opts.skip_type_check) flags |= detail::FLAG_NO_TYPE_CHECK;

    std::vector<std::uint8_t> compressed_buf;
    const std::vector<std::uint8_t>* stored_payload = &raw_payload;

    if (opts.compress && !raw_payload.empty()) {
        compressed_buf = detail::lz_compress(raw_payload.data(), raw_payload.size());
        if (compressed_buf.size() < raw_payload.size()) {
            flags |= detail::FLAG_COMPRESSED;
            stored_payload = &compressed_buf;
        }
    }

    const std::size_t total_size = detail::HEADER_SIZE + stored_payload->size();
    if (total_size > MAX_FILE_BYTES) {
        std::ostringstream oss;
        oss << "Total Cask output (" << total_size
            << " bytes) exceeds MAX_FILE_BYTES (" << MAX_FILE_BYTES << " bytes)";
        throw SizeError(oss.str());
    }

    std::vector<std::uint8_t> frame(total_size);
    std::memcpy(frame.data(), detail::MAGIC.data(), 4u);
    detail::encode_u16_le(frame.data() + 4u, FORMAT_VERSION);
    detail::encode_u16_le(frame.data() + 6u, flags);
    detail::encode_u64_le(frame.data() + 8u,
                          opts.skip_type_check ? 0ull : TypeTag<T>::hash());
    detail::encode_u32_le(frame.data() + 16u, static_cast<std::uint32_t>(stored_payload->size()));
    detail::encode_u32_le(frame.data() + 20u, static_cast<std::uint32_t>(raw_payload.size()));
    const std::uint32_t checksum = detail::crc32(stored_payload->data(), stored_payload->size());
    detail::encode_u32_le(frame.data() + 24u, checksum);

    if (!stored_payload->empty()) {
        std::memcpy(frame.data() + detail::HEADER_SIZE,
                    stored_payload->data(),
                    stored_payload->size());
    }
    return frame;
}

/**
 * @brief Deserialize a value of type `T` from a framed Cask byte buffer.
 */
template <typename T>
T deserialize(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr && size > 0) {
        throw DataError("Null buffer pointer passed to cask::deserialize");
    }
    if (size > MAX_FILE_BYTES) {
        throw SizeError("Input buffer exceeds MAX_FILE_BYTES");
    }

    const FileInfo info = detail::parse_header_bytes(data, size);

    if (info.type_checked) {
        const std::uint64_t expected_fp = TypeTag<T>::hash();
        if (info.type_fingerprint != expected_fp) {
            std::ostringstream oss;
            oss << "Type mismatch: stored fingerprint 0x" << std::hex << info.type_fingerprint
                << " != expected 0x" << expected_fp;
            throw TypeMismatchError(oss.str());
        }
    }

    if (!info.checksum_valid) {
        std::ostringstream oss;
        oss << "CRC-32 checksum mismatch (stored 0x" << std::hex << info.checksum
            << "): data is corrupted";
        throw ChecksumError(oss.str());
    }

    const std::uint8_t* payload_ptr = data + detail::HEADER_SIZE;
    std::size_t payload_len = info.stored_payload_size;
    std::vector<std::uint8_t> decompressed;

    if (info.compressed) {
        decompressed = detail::lz_decompress(payload_ptr, payload_len,
                                             info.uncompressed_payload_size);
        payload_ptr = decompressed.data();
        payload_len = decompressed.size();
    }

    detail::ByteReader reader(payload_ptr, payload_len);
    T result = Serializer<T>::read(reader);
    if (reader.remaining() != 0u) {
        throw DataError("Corrupt data: unconsumed trailing bytes after deserializing value");
    }
    return result;
}

template <typename T>
T deserialize(const std::vector<std::uint8_t>& bytes) {
    return deserialize<T>(bytes.data(), bytes.size());
}

/**
 * @brief Atomically serialize `data` and write it to `path`.
 */
template <typename T>
void save(const std::filesystem::path& path, const T& data, SaveOptions opts = {}) {
    const std::vector<std::uint8_t> frame = serialize(data, opts);
    detail::TempFileGuard guard(path);
    guard.write_all(frame.data(), frame.size());
    guard.commit();
}

/**
 * @brief Load and deserialize a value of type `T` from `path`.
 */
template <typename T>
T load(const std::filesystem::path& path) {
    const std::vector<std::uint8_t> bytes = detail::read_file_bytes(path);
    return deserialize<T>(bytes.data(), bytes.size());
}

/**
 * @brief Inspect header metadata and CRC-32 validity of a Cask buffer without knowing `T`.
 */
inline FileInfo inspect(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr && size > 0) {
        throw DataError("Null buffer pointer passed to cask::inspect");
    }
    if (size > MAX_FILE_BYTES) {
        throw SizeError("Input buffer exceeds MAX_FILE_BYTES");
    }
    return detail::parse_header_bytes(data, size);
}

inline FileInfo inspect(const std::vector<std::uint8_t>& bytes) {
    return inspect(bytes.data(), bytes.size());
}

inline FileInfo inspect(const std::filesystem::path& path) {
    const std::vector<std::uint8_t> bytes = detail::read_file_bytes(path);
    return inspect(bytes.data(), bytes.size());
}

// ============================================================================
// 9. Non-Throwing `try_*` API (Result<T>)
// ============================================================================

template <typename T>
Result<std::vector<std::uint8_t>> try_serialize(const T& data, SaveOptions opts = {}) noexcept {
    try {
        return Result<std::vector<std::uint8_t>>::success(serialize(data, opts));
    } catch (const Error& e) {
        return Result<std::vector<std::uint8_t>>::failure(e.code(), e.what());
    } catch (const std::exception& e) {
        return Result<std::vector<std::uint8_t>>::failure(ErrorCode::DataCorrupt, e.what());
    }
}

template <typename T>
Result<T> try_deserialize(const std::uint8_t* data, std::size_t size) noexcept {
    try {
        return Result<T>::success(deserialize<T>(data, size));
    } catch (const Error& e) {
        return Result<T>::failure(e.code(), e.what());
    } catch (const std::exception& e) {
        return Result<T>::failure(ErrorCode::DataCorrupt, e.what());
    }
}

template <typename T>
Result<T> try_deserialize(const std::vector<std::uint8_t>& bytes) noexcept {
    return try_deserialize<T>(bytes.data(), bytes.size());
}

template <typename T>
Result<void> try_save(const std::filesystem::path& path,
                      const T& data,
                      SaveOptions opts = {}) noexcept {
    try {
        save(path, data, opts);
        return Result<void>::success();
    } catch (const Error& e) {
        return Result<void>::failure(e.code(), e.what());
    } catch (const std::exception& e) {
        return Result<void>::failure(ErrorCode::FileIO, e.what());
    }
}

template <typename T>
Result<T> try_load(const std::filesystem::path& path) noexcept {
    try {
        return Result<T>::success(load<T>(path));
    } catch (const Error& e) {
        return Result<T>::failure(e.code(), e.what());
    } catch (const std::exception& e) {
        return Result<T>::failure(ErrorCode::DataCorrupt, e.what());
    }
}

inline Result<FileInfo> try_inspect(const std::filesystem::path& path) noexcept {
    try {
        return Result<FileInfo>::success(inspect(path));
    } catch (const Error& e) {
        return Result<FileInfo>::failure(e.code(), e.what());
    } catch (const std::exception& e) {
        return Result<FileInfo>::failure(ErrorCode::DataCorrupt, e.what());
    }
}

} // namespace cask

// ============================================================================
// 10. Single-Declaration Reflective Struct Macro: CASK_STRUCT(Type, f1, f2...)
//
// List each field ONCE — automatically generates `cask::TypeTag<Type>` and
// `cask::Serializer<Type>` for up to 40 fields.
//
// Example:
//   struct Vec3 { float x, y, z; };
//   CASK_STRUCT(Vec3, x, y, z)
// ============================================================================

#define CASK_DETAIL_EXPAND(x) x

#define CASK_DETAIL_FE_1(M, x)       M(x)
#define CASK_DETAIL_FE_2(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_1(M, __VA_ARGS__))
#define CASK_DETAIL_FE_3(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_2(M, __VA_ARGS__))
#define CASK_DETAIL_FE_4(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_3(M, __VA_ARGS__))
#define CASK_DETAIL_FE_5(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_4(M, __VA_ARGS__))
#define CASK_DETAIL_FE_6(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_5(M, __VA_ARGS__))
#define CASK_DETAIL_FE_7(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_6(M, __VA_ARGS__))
#define CASK_DETAIL_FE_8(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_7(M, __VA_ARGS__))
#define CASK_DETAIL_FE_9(M, x, ...)  M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_8(M, __VA_ARGS__))
#define CASK_DETAIL_FE_10(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_9(M, __VA_ARGS__))
#define CASK_DETAIL_FE_11(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_10(M, __VA_ARGS__))
#define CASK_DETAIL_FE_12(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_11(M, __VA_ARGS__))
#define CASK_DETAIL_FE_13(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_12(M, __VA_ARGS__))
#define CASK_DETAIL_FE_14(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_13(M, __VA_ARGS__))
#define CASK_DETAIL_FE_15(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_14(M, __VA_ARGS__))
#define CASK_DETAIL_FE_16(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_15(M, __VA_ARGS__))
#define CASK_DETAIL_FE_17(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_16(M, __VA_ARGS__))
#define CASK_DETAIL_FE_18(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_17(M, __VA_ARGS__))
#define CASK_DETAIL_FE_19(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_18(M, __VA_ARGS__))
#define CASK_DETAIL_FE_20(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_19(M, __VA_ARGS__))
#define CASK_DETAIL_FE_21(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_20(M, __VA_ARGS__))
#define CASK_DETAIL_FE_22(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_21(M, __VA_ARGS__))
#define CASK_DETAIL_FE_23(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_22(M, __VA_ARGS__))
#define CASK_DETAIL_FE_24(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_23(M, __VA_ARGS__))
#define CASK_DETAIL_FE_25(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_24(M, __VA_ARGS__))
#define CASK_DETAIL_FE_26(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_25(M, __VA_ARGS__))
#define CASK_DETAIL_FE_27(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_26(M, __VA_ARGS__))
#define CASK_DETAIL_FE_28(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_27(M, __VA_ARGS__))
#define CASK_DETAIL_FE_29(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_28(M, __VA_ARGS__))
#define CASK_DETAIL_FE_30(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_29(M, __VA_ARGS__))
#define CASK_DETAIL_FE_31(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_30(M, __VA_ARGS__))
#define CASK_DETAIL_FE_32(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_31(M, __VA_ARGS__))
#define CASK_DETAIL_FE_33(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_32(M, __VA_ARGS__))
#define CASK_DETAIL_FE_34(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_33(M, __VA_ARGS__))
#define CASK_DETAIL_FE_35(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_34(M, __VA_ARGS__))
#define CASK_DETAIL_FE_36(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_35(M, __VA_ARGS__))
#define CASK_DETAIL_FE_37(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_36(M, __VA_ARGS__))
#define CASK_DETAIL_FE_38(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_37(M, __VA_ARGS__))
#define CASK_DETAIL_FE_39(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_38(M, __VA_ARGS__))
#define CASK_DETAIL_FE_40(M, x, ...) M(x) CASK_DETAIL_EXPAND(CASK_DETAIL_FE_39(M, __VA_ARGS__))

#define CASK_DETAIL_GET_MACRO( \
    _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, \
    _17, _18, _19, _20, _21, _22, _23, _24, _25, _26, _27, _28, _29, _30, _31, _32, \
    _33, _34, _35, _36, _37, _38, _39, _40, \
    NAME, ...) NAME

#define CASK_DETAIL_FOR_EACH(M, ...) \
    CASK_DETAIL_EXPAND(CASK_DETAIL_GET_MACRO( \
        __VA_ARGS__, \
        CASK_DETAIL_FE_40, CASK_DETAIL_FE_39, CASK_DETAIL_FE_38, CASK_DETAIL_FE_37, \
        CASK_DETAIL_FE_36, CASK_DETAIL_FE_35, CASK_DETAIL_FE_34, CASK_DETAIL_FE_33, \
        CASK_DETAIL_FE_32, CASK_DETAIL_FE_31, CASK_DETAIL_FE_30, CASK_DETAIL_FE_29, \
        CASK_DETAIL_FE_28, CASK_DETAIL_FE_27, CASK_DETAIL_FE_26, CASK_DETAIL_FE_25, \
        CASK_DETAIL_FE_24, CASK_DETAIL_FE_23, CASK_DETAIL_FE_22, CASK_DETAIL_FE_21, \
        CASK_DETAIL_FE_20, CASK_DETAIL_FE_19, CASK_DETAIL_FE_18, CASK_DETAIL_FE_17, \
        CASK_DETAIL_FE_16, CASK_DETAIL_FE_15, CASK_DETAIL_FE_14, CASK_DETAIL_FE_13, \
        CASK_DETAIL_FE_12, CASK_DETAIL_FE_11, CASK_DETAIL_FE_10, CASK_DETAIL_FE_9, \
        CASK_DETAIL_FE_8,  CASK_DETAIL_FE_7,  CASK_DETAIL_FE_6,  CASK_DETAIL_FE_5, \
        CASK_DETAIL_FE_4,  CASK_DETAIL_FE_3,  CASK_DETAIL_FE_2,  CASK_DETAIL_FE_1 \
    )(M, __VA_ARGS__))

#define CASK_DETAIL_HASH_FIELD(FIELD) \
    h = ::cask::detail::fnv1a_str(h, #FIELD ":"); \
    h = ::cask::detail::fnv1a_u64(h, ::cask::TypeTag<std::decay_t<decltype(std::declval<const _cask_type&>().FIELD)>>::hash()); \
    h = ::cask::detail::fnv1a_update(h, ';');

#define CASK_DETAIL_WRITE_FIELD(FIELD) \
    ::cask::Serializer<std::decay_t<decltype(_cask_v.FIELD)>>::write(_cask_w, _cask_v.FIELD);

#define CASK_DETAIL_READ_FIELD(FIELD) \
    _cask_r.FIELD = ::cask::Serializer<std::decay_t<decltype(_cask_r.FIELD)>>::read(_cask_in);

#define CASK_STRUCT(TYPE, ...) \
    namespace cask { \
    template <> \
    struct TypeTag<TYPE> { \
        using _cask_type = TYPE; \
        static std::uint64_t hash() noexcept { \
            std::uint64_t h = ::cask::detail::fnv1a_str(::cask::detail::FNV1A64_OFFSET, "struct:" #TYPE "{"); \
            CASK_DETAIL_FOR_EACH(CASK_DETAIL_HASH_FIELD, __VA_ARGS__) \
            return ::cask::detail::fnv1a_update(h, '}'); \
        } \
    }; \
    template <> \
    struct Serializer<TYPE> { \
        static void write(::cask::detail::ByteWriter& _cask_w, const TYPE& _cask_v) { \
            ::cask::detail::ScopeGuard _cask_guard(_cask_w); \
            CASK_DETAIL_FOR_EACH(CASK_DETAIL_WRITE_FIELD, __VA_ARGS__) \
        } \
        static TYPE read(::cask::detail::ByteReader& _cask_in) { \
            ::cask::detail::ScopeGuard _cask_guard(_cask_in); \
            TYPE _cask_r{}; \
            CASK_DETAIL_FOR_EACH(CASK_DETAIL_READ_FIELD, __VA_ARGS__) \
            return _cask_r; \
        } \
    }; \
    }
#endif // CASK_HPP_INCLUDED
