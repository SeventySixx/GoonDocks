#include "core/colors.hpp"

#include <doctest/doctest.h>

using namespace gd;

TEST_CASE("the palettes worked out from the signal have their colours where the NES has them") {
    const auto red = [](std::uint32_t rgb) { return static_cast<int>(rgb >> 16); };
    const auto green = [](std::uint32_t rgb) { return static_cast<int>((rgb >> 8) & 0xFF); };
    const auto blue = [](std::uint32_t rgb) { return static_cast<int>(rgb & 0xFF); };
    CHECK(palette_of(ColorSet::Standard) == kNesPalette);
    for (const ColorSet set : {ColorSet::Composite, ColorSet::Vivid, ColorSet::Soft}) {
        const Palette64 palette = palette_of(set);
        CHECK(palette[0x0F] == 0x000000);
        CHECK(palette[0x0D] == 0x000000);
        CHECK(red(palette[0x10]) == blue(palette[0x10])); // Greys have no tint.
        CHECK(red(palette[0x10]) == green(palette[0x10]));
        CHECK(red(palette[0x30]) > 240);
        CHECK(blue(palette[0x12]) > red(palette[0x12]));
        CHECK(blue(palette[0x12]) > green(palette[0x12]));
        CHECK(red(palette[0x16]) > green(palette[0x16]));
        CHECK(red(palette[0x16]) > blue(palette[0x16]));
        CHECK(green(palette[0x1A]) > red(palette[0x1A]));
        CHECK(green(palette[0x1A]) > blue(palette[0x1A]));
    }
}

TEST_CASE("the made-up palettes keep what is brighter brighter") {
    const auto light = [](std::uint32_t rgb) {
        return 299 * (rgb >> 16) + 587 * ((rgb >> 8) & 0xFF) + 114 * (rgb & 0xFF);
    };
    for (const ColorSet set :
         {ColorSet::Pirate, ColorSet::Pocket, ColorSet::Noir, ColorSet::Neon}) {
        const Palette64 palette = palette_of(set);
        for (const std::size_t i : {0x00U, 0x10U, 0x20U}) {
            CHECK(light(palette[0x0F]) < light(palette[i]));
        }
        CHECK(light(palette[0x00]) < light(palette[0x10]));
        CHECK(light(palette[0x10]) < light(palette[0x30]));
    }
}

TEST_CASE("a palette goes by its name") {
    for (int i = 0; i < kColorSets; ++i) {
        const auto set = static_cast<ColorSet>(i);
        CHECK(color_set(name_of(set)) == set);
    }
    CHECK(color_set("sepia") == ColorSet::Standard);
}
