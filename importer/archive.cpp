#include "archive.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <array>
#include <memory>
#include <string_view>

namespace gd::import {
namespace {

// Limits against archives made to never end.
constexpr std::uintmax_t kLargestArchive = 256ULL * 1024 * 1024;
constexpr std::int64_t kLargestContent = 1024LL * 1024 * 1024;
constexpr int kMostEntries = 10000;
constexpr std::size_t kBlock = 64 * 1024;

bool starts_with(std::span<const std::uint8_t> data, std::string_view magic,
                 std::size_t at = 0) {
    return data.size() >= at + magic.size() &&
           std::equal(magic.begin(), magic.end(), data.begin() + static_cast<std::ptrdiff_t>(at),
                      [](char expected, std::uint8_t found) {
                          return static_cast<std::uint8_t>(expected) == found;
                      });
}

struct Closer {
    void operator()(archive *reader) const { archive_read_free(reader); }
};

std::string why(archive *reader) {
    const char *text = archive_error_string(reader);
    return text != nullptr ? text : "unknown error";
}

bool names_a_rom(const char *name) {
    const std::string_view text = name != nullptr ? name : "";
    if (text.size() < 4) {
        return false;
    }
    std::string end(text.substr(text.size() - 4));
    std::transform(end.begin(), end.end(), end.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return end == ".nes";
}

} // namespace

bool is_archive(std::span<const std::uint8_t> start) {
    using namespace std::string_view_literals;
    return starts_with(start, "PK\x03\x04"sv) || starts_with(start, "Rar!\x1A\x07"sv) ||
           starts_with(start, "7z\xBC\xAF\x27\x1C"sv) || starts_with(start, "\x1F\x8B"sv) ||
           starts_with(start, "BZh"sv) || starts_with(start, "\xFD" "7zXZ\x00"sv) ||
           starts_with(start, "ustar"sv, 257);
}

Unpacked find_in_archive(const std::filesystem::path &path, std::size_t largest,
                         const Judge &judge) {
    const auto none = [](std::string message) { return Unpacked{std::nullopt, std::move(message)}; };
    std::error_code error;
    if (std::filesystem::file_size(path, error) > kLargestArchive || error) {
        return none("the archive cannot be read, or is far too large");
    }
    const std::unique_ptr<archive, Closer> reader(archive_read_new());
    for (const auto support :
         {archive_read_support_format_zip, archive_read_support_format_rar,
          archive_read_support_format_rar5, archive_read_support_format_7zip,
          archive_read_support_format_tar, archive_read_support_format_gnutar,
          // A lone compressed file.
          archive_read_support_format_raw, archive_read_support_filter_gzip,
          archive_read_support_filter_bzip2, archive_read_support_filter_xz}) {
        support(reader.get());
    }
#ifdef _WIN32
    const int opened = archive_read_open_filename_w(reader.get(), path.c_str(), kBlock);
#else
    const int opened = archive_read_open_filename(reader.get(), path.c_str(), kBlock);
#endif
    if (opened != ARCHIVE_OK) {
        return none("cannot open the archive: " + why(reader.get()));
    }

    std::string refused; // Of a file that called itself a ROM.
    std::int64_t content = 0;
    archive_entry *entry = nullptr;
    for (int count = 0; count < kMostEntries; ++count) {
        const int next = archive_read_next_header(reader.get(), &entry);
        if (next == ARCHIVE_EOF) {
            break;
        }
        if (next < ARCHIVE_WARN) {
            return none("the archive is damaged: " + why(reader.get()));
        }
        if (archive_entry_filetype(entry) != AE_IFREG) {
            continue;
        }
        if (archive_entry_is_encrypted(entry) != 0) {
            return none("the archive is protected by a password: unpack it first");
        }
        if (archive_entry_size_is_set(entry) != 0) {
            content += archive_entry_size(entry);
            if (content > kLargestContent) {
                break;
            }
            if (archive_entry_size(entry) > static_cast<std::int64_t>(largest)) {
                continue;
            }
        }
        std::vector<std::uint8_t> data;
        std::array<std::uint8_t, kBlock> block{};
        for (;;) {
            const auto got = archive_read_data(reader.get(), block.data(), block.size());
            if (got < 0) {
                return none("cannot unpack the archive: " + why(reader.get()));
            }
            if (got == 0 || data.size() > largest) {
                break;
            }
            data.insert(data.end(), block.begin(), block.begin() + got);
        }
        if (data.size() > largest) {
            continue;
        }
        const std::string verdict = judge(data);
        if (verdict.empty()) {
            return {std::move(data), {}};
        }
        if (names_a_rom(archive_entry_pathname(entry))) {
            refused = verdict;
        }
    }
    return none(refused.empty() ? "no ROM of The Goonies II (USA) in the archive" : refused);
}

} // namespace gd::import
