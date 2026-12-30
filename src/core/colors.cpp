#include "core/colors.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace gd {
namespace {

constexpr std::array<std::string_view, kColorSets> kNames{
    "standard", "composite", "vivid", "soft", "pirate", "pocket", "noir", "neon"};

// The shades of the made-up sets, from the darkest to the brightest, evenly spaced.
constexpr std::array<std::uint32_t, 4> kPirate{0x140A04, 0x5C3A1E, 0xB08850, 0xF6E6B4};
constexpr std::array<std::uint32_t, 4> kPocket{0x0F2A0F, 0x306230, 0x8BAC0F, 0xD4E86C};
constexpr std::array<std::uint32_t, 4> kNoir{0x000000, 0x4A4A4A, 0xA6A6A6, 0xFFFFFF};
constexpr std::array<std::uint32_t, 4> kNeon{0x05011A, 0x7B1FA2, 0xFF3DAE, 0x9CFFF5};

// The standard table by its brightness alone, in the shades given.
Palette64 shaded(const std::array<std::uint32_t, 4> &shades) {
    Palette64 palette{};
    for (std::size_t i = 0; i < palette.size(); ++i) {
        const std::uint32_t rgb = kNesPalette[i];
        const double light = (0.299 * (rgb >> 16) + 0.587 * ((rgb >> 8) & 0xFF) +
                              0.114 * (rgb & 0xFF)) /
                             255;
        const double at = std::clamp(light, 0.0, 1.0) * static_cast<double>(shades.size() - 1);
        const auto below = std::min(static_cast<std::size_t>(at), shades.size() - 2);
        const double part = at - static_cast<double>(below);
        for (const int shift : {16, 8, 0}) {
            const double from = (shades[below] >> shift) & 0xFF;
            const double to = (shades[below + 1] >> shift) & 0xFF;
            palette[i] |= static_cast<std::uint32_t>(std::lround(from + (to - from) * part))
                          << shift;
        }
    }
    return palette;
}

// What a set does to the decoded picture.
struct Look {
    double saturation = 1.0;
    double gamma = 1.0; // Above 1 the middle tones are darker.
};

// The voltages of the console's video output, low and high for each of the four brightnesses
// (NESdev wiki, "NTSC video"), and those taken as black and white.
constexpr std::array<double, 4> kLow{0.228, 0.312, 0.552, 0.880};
constexpr std::array<double, 4> kHigh{0.616, 0.840, 1.100, 1.100};
constexpr double kBlackLevel = 0.312;
constexpr double kWhiteLevel = 1.100;
constexpr int kPhases = 12; // Of the colour carrier, in which the output can switch.
// Where the first of them is, in degrees from U. By the colour burst, colour 8, it would be 15:
// this is turned as a television's tint control would be, to the hues of the standard table.
constexpr int kFirstPhase = 3;

// One colour as a television takes it from the signal: a square wave whose two levels and phase
// the number of the colour gives.
std::uint32_t decode(int color, const Look &look) {
    const int hue = color & 0x0F;
    const int brightness = hue > 13 ? 1 : color >> 4;
    double low = kLow[static_cast<std::size_t>(brightness)];
    double high = kHigh[static_cast<std::size_t>(brightness)];
    if (hue == 0) {
        low = high;
    } else if (hue > 12) {
        high = low;
    }
    double y = 0;
    double u = 0;
    double v = 0;
    for (int phase = 0; phase < kPhases; ++phase) {
        const bool up = (hue + phase) % kPhases < kPhases / 2;
        const double level = ((up ? high : low) - kBlackLevel) / (kWhiteLevel - kBlackLevel);
        const double angle = (kFirstPhase - 30 * phase) * std::numbers::pi / 180;
        y += level / kPhases;
        u += 2 * level * std::cos(angle) / kPhases;
        v += 2 * level * std::sin(angle) / kPhases;
    }
    u *= look.saturation;
    v *= look.saturation;
    const auto channel = [&look](double value) {
        value = std::pow(std::clamp(value, 0.0, 1.0), look.gamma);
        return static_cast<std::uint32_t>(std::lround(value * 255));
    };
    return channel(y + 1.13983 * v) << 16 | channel(y - 0.39465 * u - 0.58060 * v) << 8 |
           channel(y + 2.03211 * u);
}

} // namespace

Palette64 palette_of(ColorSet set) {
    Look look;
    switch (set) {
    case ColorSet::Standard:
        return kNesPalette;
    case ColorSet::Composite:
        break;
    case ColorSet::Vivid:
        look = {.saturation = 1.35, .gamma = 1.12};
        break;
    case ColorSet::Soft:
        look = {.saturation = 0.78, .gamma = 0.9};
        break;
    case ColorSet::Pirate:
        return shaded(kPirate);
    case ColorSet::Pocket:
        return shaded(kPocket);
    case ColorSet::Noir:
        return shaded(kNoir);
    case ColorSet::Neon:
        return shaded(kNeon);
    }
    Palette64 palette{};
    for (std::size_t i = 0; i < palette.size(); ++i) {
        palette[i] = decode(static_cast<int>(i), look);
    }
    return palette;
}

std::string_view name_of(ColorSet set) {
    return kNames[static_cast<std::size_t>(set)];
}

ColorSet color_set(std::string_view name) {
    const auto found = std::find(kNames.begin(), kNames.end(), name);
    return found == kNames.end() ? ColorSet::Standard
                                 : static_cast<ColorSet>(found - kNames.begin());
}

} // namespace gd
