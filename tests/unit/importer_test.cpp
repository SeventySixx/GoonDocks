// Synthetic data only: no ROM content may appear in the tests.
#include "convert.hpp"
#include "rom.hpp"
#include "sha1.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string_view>

using namespace gd::import;

namespace {

std::vector<std::uint8_t> blank_cartridge() {
    std::vector<std::uint8_t> file(kHeaderSize + kPrgSize, 0);
    const std::array<std::uint8_t, 7> header{'N', 'E', 'S', 0x1A, 8, 0, 0x21};
    std::copy(header.begin(), header.end(), file.begin());
    return file;
}

} // namespace

TEST_CASE("sha1 matches the published test vectors") {
    const std::string_view text = "abc";
    const std::vector<std::uint8_t> data(text.begin(), text.end());
    const auto digest = sha1(data);
    CHECK(digest[0] == 0xA9);
    CHECK(digest[1] == 0x99);
    CHECK(digest[19] == 0x9D);
    CHECK(sha1({})[0] == 0xDA);
}

TEST_CASE("iNES validation") {
    std::vector<std::uint8_t> file = blank_cartridge();
    CHECK(parse_ines(file).rom);
    CHECK_FALSE(identify_rom(file).rom); // right layout, wrong program

    file.pop_back();
    CHECK(parse_ines(file).error.find("truncated") != std::string::npos);

    file = blank_cartridge();
    file[6] = 0x10; // another mapper
    CHECK_FALSE(parse_ines(file).rom);

    CHECK_FALSE(parse_ines(std::vector<std::uint8_t>{1, 2, 3}).rom);
}

TEST_CASE("graphics stream decompression") {
    const std::vector<std::uint8_t> stream{0x1F, 0xF0, 0x03, 0xAA, 0x82, 0x01, 0x02, 0xFF};
    const auto upload = decode_stream(stream, 0);
    REQUIRE(upload);
    CHECK(upload->destination == 0x1FF0);
    CHECK(upload->data == std::vector<std::uint8_t>{0xAA, 0xAA, 0xAA, 0x01, 0x02});

    // A stream without terminator must not read past the data.
    for (std::size_t size = 0; size < stream.size(); ++size) {
        const std::vector<std::uint8_t> cut(stream.begin(),
                                            stream.begin() + static_cast<std::ptrdiff_t>(size));
        CHECK_FALSE(decode_stream(cut, 0));
    }
}

TEST_CASE("tile bitplanes become pixel values") {
    std::array<std::uint8_t, 16> planes{};
    planes[0] = 0b1100'0000;
    planes[8] = 0b1010'0000;
    const gd::assets::Tile tile = decode_tile(planes);
    CHECK(tile[0] == 3);
    CHECK(tile[1] == 1);
    CHECK(tile[2] == 2);
    CHECK(tile[3] == 0);
}

TEST_CASE("conversion rejects data that does not have the expected structure") {
    Rom rom;
    rom.prg.assign(kPrgSize, 0);
    CHECK_FALSE(convert(rom).pack);
}
