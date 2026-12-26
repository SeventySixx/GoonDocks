// Made-up contents only: no ROM content may appear in the tests.
#include "archive.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

using namespace gd::import;

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kLargest = 1024;
const std::string kWanted = "the one looked for";

std::string judge(std::span<const std::uint8_t> data) {
    return std::string(data.begin(), data.end()) == kWanted ? "" : "not it";
}

struct Folder {
    fs::path path = fs::temp_directory_path() / "goondocks_archive_test";
    Folder() {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~Folder() { fs::remove_all(path); }
};

using Files = std::vector<std::pair<std::string, std::string>>;

// Written by libarchive itself.
void pack(const fs::path &path, int format, int filter, const Files &files) {
    archive *writer = archive_write_new();
    REQUIRE(archive_write_set_format(writer, format) == ARCHIVE_OK);
    REQUIRE(archive_write_add_filter(writer, filter) == ARCHIVE_OK);
    REQUIRE(archive_write_open_filename(writer, path.string().c_str()) == ARCHIVE_OK);
    for (const auto &[name, content] : files) {
        archive_entry *entry = archive_entry_new();
        archive_entry_set_pathname(entry, name.c_str());
        archive_entry_set_filetype(entry, AE_IFREG);
        archive_entry_set_perm(entry, 0644);
        archive_entry_set_size(entry, static_cast<la_int64_t>(content.size()));
        REQUIRE(archive_write_header(writer, entry) == ARCHIVE_OK);
        REQUIRE(archive_write_data(writer, content.data(), content.size()) ==
                static_cast<la_ssize_t>(content.size()));
        archive_entry_free(entry);
    }
    REQUIRE(archive_write_free(writer) == ARCHIVE_OK);
}

bool starts_as_archive(const fs::path &path) {
    std::ifstream file(path, std::ios::binary);
    std::vector<std::uint8_t> start(512);
    file.read(reinterpret_cast<char *>(start.data()), 512);
    start.resize(static_cast<std::size_t>(file.gcount()));
    return is_archive(start);
}

// One of libarchive's own samples, out of its uuencoded text.
void unpack_sample(const std::string &name, const fs::path &path) {
    std::ifstream encoded(fs::path(GD_LIBARCHIVE_TESTS) / (name + ".uu"));
    REQUIRE(encoded);
    std::ofstream decoded(path, std::ios::binary);
    std::string line;
    bool inside = false;
    while (std::getline(encoded, line)) {
        if (line.starts_with("begin ")) {
            inside = true;
            continue;
        }
        if (!inside || line.empty() || line.starts_with("end")) {
            continue;
        }
        int left = (line[0] - ' ') & 63; // Bytes on this line.
        for (std::size_t i = 1; left > 0; i += 4) {
            int bits = 0;
            for (std::size_t j = 0; j < 4; ++j) {
                bits = bits << 6 | (i + j < line.size() ? (line[i + j] - ' ') & 63 : 0);
            }
            for (int shift = 16; shift >= 0 && left > 0; shift -= 8, --left) {
                decoded.put(static_cast<char>(bits >> shift & 0xFF));
            }
        }
    }
    decoded.close();
}

} // namespace

TEST_CASE("the file looked for is found in every kind of archive") {
    const Folder folder;
    const Files files{{"readme.txt", "hello"},
                      {"too big.bin", std::string(kLargest + 1, 'x')},
                      {"roms/whatever name", kWanted}};
    const struct {
        const char *name;
        int format;
        int filter;
    } kinds[]{{"a.zip", ARCHIVE_FORMAT_ZIP, ARCHIVE_FILTER_NONE},
              {"a.7z", ARCHIVE_FORMAT_7ZIP, ARCHIVE_FILTER_NONE},
              {"a.tar", ARCHIVE_FORMAT_TAR_PAX_RESTRICTED, ARCHIVE_FILTER_NONE},
              {"a.tar.gz", ARCHIVE_FORMAT_TAR_PAX_RESTRICTED, ARCHIVE_FILTER_GZIP},
              {"a.tar.bz2", ARCHIVE_FORMAT_TAR_PAX_RESTRICTED, ARCHIVE_FILTER_BZIP2},
              {"a.tar.xz", ARCHIVE_FORMAT_TAR_PAX_RESTRICTED, ARCHIVE_FILTER_XZ}};
    for (const auto &kind : kinds) {
        CAPTURE(kind.name);
        const fs::path path = folder.path / kind.name;
        pack(path, kind.format, kind.filter, files);
        CHECK(starts_as_archive(path));
        const Unpacked found = find_in_archive(path, kLargest, judge);
        CHECK(found.error == "");
        REQUIRE(found.file);
        CHECK(std::string(found.file->begin(), found.file->end()) == kWanted);
    }
}

TEST_CASE("a file compressed by itself is read too") {
    const Folder folder;
    for (const auto filter : {ARCHIVE_FILTER_GZIP, ARCHIVE_FILTER_BZIP2, ARCHIVE_FILTER_XZ}) {
        CAPTURE(filter);
        const fs::path path = folder.path / "game.nes.packed";
        pack(path, ARCHIVE_FORMAT_RAW, filter, {{"game.nes", kWanted}});
        CHECK(starts_as_archive(path));
        CHECK(find_in_archive(path, kLargest, judge).file.has_value());
    }
}

TEST_CASE("what is wrong with an archive is said") {
    const Folder folder;
    const fs::path path = folder.path / "a.zip";
    pack(path, ARCHIVE_FORMAT_ZIP, ARCHIVE_FILTER_NONE, {{"other.txt", "hello"}});
    CHECK(find_in_archive(path, kLargest, judge).error ==
          "no ROM of The Goonies II (USA) in the archive");
    pack(path, ARCHIVE_FORMAT_ZIP, ARCHIVE_FILTER_NONE, {{"Other.NES", "another game"}});
    CHECK(find_in_archive(path, kLargest, judge).error == "not it"); // Why its ROM will not do.
    std::ofstream(path, std::ios::binary | std::ios::trunc) << "PK\x03\x04 nonsense";
    CHECK_FALSE(find_in_archive(path, kLargest, judge).file);
    CHECK_FALSE(is_archive(std::vector<std::uint8_t>{'N', 'E', 'S', 0x1A, 0, 0}));
}

// libarchive cannot write rar: its own samples, in uuencoded text, serve.
TEST_CASE("both kinds of rar are read") {
    const Folder folder;
    for (const std::string name :
         {"test_read_format_rar.rar", "test_read_format_rar5_compressed.rar"}) {
        CAPTURE(name);
        const fs::path path = folder.path / name;
        unpack_sample(name, path);
        CHECK(starts_as_archive(path));
        int seen = 0;
        const Unpacked found = find_in_archive(path, 1024 * 1024, [&seen](auto data) {
            seen += data.empty() ? 0 : 1;
            return std::string("not it");
        });
        CHECK(seen > 0); // Unpacked, with no error on the way.
        CHECK(found.error == "no ROM of The Goonies II (USA) in the archive");
    }
}

TEST_CASE("an archive with a password is not opened") {
    const Folder folder;
    const fs::path path = folder.path / "locked.rar";
    unpack_sample("test_read_format_rar5_encrypted.rar", path);
    const Unpacked found = find_in_archive(path, 1024 * 1024, judge);
    CHECK_FALSE(found.file);
    CHECK(found.error.find("password") != std::string::npos);
}
