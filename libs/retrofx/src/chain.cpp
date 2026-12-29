#include "retrofx/chain.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace retrofx {
namespace {

constexpr Parameter kComposite[]{{"bleed", "Color bleed", 0.0F, 3.0F, 0.25F, 1.5F},
                                 {"softness", "Softness", 0.0F, 1.0F, 0.1F, 0.5F},
                                 {"fringes", "Fringes", 0.0F, 1.0F, 0.1F, 0.3F}};
constexpr Parameter kScanlines[]{{"darkness", "Darkness", 0.0F, 1.0F, 0.05F, 0.5F},
                                 {"brightness", "Brightness", 0.8F, 2.0F, 0.05F, 1.25F}};
constexpr Parameter kLcd[]{{"lines", "Line brightness", 1.0F, 32.0F, 1.0F, 16.0F},
                           {"stripes", "Stripe brightness", 1.0F, 12.0F, 0.5F, 4.0F}};
constexpr Parameter kPersistence[]{{"trail", "Trail (ms)", 10.0F, 200.0F, 10.0F, 40.0F}};
constexpr const char *kMaskKinds[]{"Grille", "Slots", "Dots"};
constexpr Parameter kMask[]{{"kind", "Kind", 0.0F, 2.0F, 1.0F, 0.0F, kMaskKinds},
                            {"strength", "Strength", 0.0F, 1.0F, 0.05F, 0.35F},
                            {"size", "Size", 1.0F, 4.0F, 1.0F, 1.0F},
                            {"brightness", "Brightness", 0.8F, 2.0F, 0.05F, 1.25F}};
constexpr Parameter kAberration[]{{"offset", "Offset", 0.0F, 3.0F, 0.25F, 0.75F},
                                  {"edges", "Towards edges", 0.0F, 1.0F, 0.1F, 0.7F}};
constexpr Parameter kCurved[]{{"curve", "Curvature", 0.0F, 0.25F, 0.01F, 0.08F},
                              {"frame", "Frame width", 0.0F, 0.12F, 0.01F, 0.05F},
                              {"reflection", "Reflection", 0.0F, 1.0F, 0.05F, 0.35F}};
// The order is the shader's.
constexpr Parameter kCrt[]{{"curve", "Curvature", 0.0F, 0.125F, 0.005F, 0.03F},
                           {"scan", "Scanline hardness", -20.0F, 0.0F, 1.0F, -8.0F},
                           {"pixel", "Pixel hardness", -20.0F, 0.0F, 1.0F, -3.0F},
                           {"mask", "Shadow mask type", 0.0F, 4.0F, 1.0F, 3.0F},
                           {"dark", "Mask dark", 0.0F, 2.0F, 0.1F, 0.5F},
                           {"light", "Mask light", 0.0F, 2.0F, 0.1F, 1.5F},
                           {"bloom", "Bloom", 0.0F, 1.0F, 0.05F, 0.15F},
                           {"boost", "Brightness", 0.5F, 2.0F, 0.05F, 1.0F}};

constexpr Effect kEffects[]{
    {"scale2x", "Smooth edges (Scale2x)", {}, 2, false, true, "edges"},
    {"xbr", "Smooth edges (xBR-mlv4)", {}, 0, false, true, "edges"},
    {"composite", "Composite video", kComposite, 4, true},
    {"persistence", "Phosphor persistence", kPersistence, 1, false},
    {"sharp", "Sharp bilinear", {}, 0, true},
    {"scanlines", "Scanlines", kScanlines, 0, false},
    {"lcd", "Handheld LCD", kLcd, 0, false},
    {"crt", "CRT (Lottes)", kCrt, 0, false},
    {"mask", "CRT mask", kMask, 0, false},
    {"aberration", "Chromatic aberration", kAberration, 0, true},
    {"curved", "Curved screen", kCurved, 0, true},
};

Item fresh(int effect) {
    Item item;
    item.effect = effect;
    const auto parameters = kEffects[effect].parameters;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        item.values[i] = parameters[i].preset;
    }
    return item;
}

// Takes the text up to the next separator, and leaves what follows it.
std::string_view take(std::string_view &text, char separator) {
    const std::size_t end = text.find(separator);
    const std::string_view part = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    return part;
}

// Whether two entries are alternatives of one another.
bool rivals(const Item &a, const Item &b) {
    const char *first = kEffects[a.effect].group;
    const char *second = kEffects[b.effect].group;
    return a.effect != b.effect && first != nullptr && second != nullptr &&
           std::string_view(first) == second;
}

} // namespace

std::span<const Effect> effects() {
    return kEffects;
}

Chain::Chain() {
    for (int i = 0; i < static_cast<int>(effects().size()); ++i) {
        items_.push_back(fresh(i));
    }
}

bool Chain::active() const {
    return std::any_of(items_.begin(), items_.end(), [](const Item &item) { return item.enabled; });
}

void Chain::toggle(int position) {
    Item &item = items_.at(static_cast<std::size_t>(position));
    item.enabled = !item.enabled;
    for (Item &other : items_) {
        if (item.enabled && rivals(item, other)) {
            other.enabled = false;
        }
    }
}

bool Chain::can_move(int position, int by) const {
    const int target = position + by;
    const int count = static_cast<int>(items_.size());
    if (position < 0 || position >= count || target < 0 || target >= count) {
        return false;
    }
    return !kEffects[items_[static_cast<std::size_t>(position)].effect].fixed &&
           !kEffects[items_[static_cast<std::size_t>(target)].effect].fixed;
}

bool Chain::move(int position, int by) {
    if (!can_move(position, by)) {
        return false;
    }
    std::swap(items_.at(static_cast<std::size_t>(position)),
              items_.at(static_cast<std::size_t>(position + by)));
    return true;
}

bool Chain::adjust(int position, int parameter, int steps) {
    Item &item = items_.at(static_cast<std::size_t>(position));
    const auto parameters = effects()[static_cast<std::size_t>(item.effect)].parameters;
    if (parameter < 0 || parameter >= static_cast<int>(parameters.size())) {
        return false;
    }
    const Parameter &limits = parameters[static_cast<std::size_t>(parameter)];
    float &value = item.values[static_cast<std::size_t>(parameter)];
    // On the grid of the steps, so that going there and back gives the same number.
    const float count = std::round((value - limits.lowest) / limits.step) + static_cast<float>(steps);
    const float next =
        std::clamp(limits.lowest + count * limits.step, limits.lowest, limits.highest);
    const bool changed = std::abs(next - value) > limits.step / 4;
    if (changed) {
        value = next;
    }
    return changed;
}

void Chain::reset(int position) {
    Item &item = items_.at(static_cast<std::size_t>(position));
    const bool enabled = item.enabled;
    item = fresh(item.effect);
    item.enabled = enabled;
}

std::string Chain::write() const {
    std::string text;
    for (const Item &item : items_) {
        const Effect &effect = effects()[static_cast<std::size_t>(item.effect)];
        text += text.empty() ? "" : ";";
        text += effect.id;
        text += item.enabled ? ":1:" : ":0:";
        for (std::size_t i = 0; i < effect.parameters.size(); ++i) {
            char number[32];
            std::snprintf(number, sizeof number, "%g", static_cast<double>(item.values[i]));
            text += i == 0 ? "" : ",";
            text += number;
        }
    }
    return text;
}

Chain Chain::parse(std::string_view text) {
    std::vector<Item> listed;
    const auto known = [&listed](int effect) {
        return std::any_of(listed.begin(), listed.end(),
                           [effect](const Item &item) { return item.effect == effect; });
    };
    while (!text.empty()) {
        std::string_view entry = take(text, ';');
        const std::string_view id = take(entry, ':');
        for (int i = 0; i < static_cast<int>(effects().size()); ++i) {
            if (id != effects()[static_cast<std::size_t>(i)].id || known(i)) {
                continue;
            }
            Item item = fresh(i);
            item.enabled = take(entry, ':') == "1";
            const auto parameters = effects()[static_cast<std::size_t>(i)].parameters;
            for (std::size_t p = 0; p < parameters.size() && !entry.empty(); ++p) {
                const std::string_view part = take(entry, ',');
                float value = 0;
                const auto [end, error] =
                    std::from_chars(part.data(), part.data() + part.size(), value);
                if (error == std::errc{} && end == part.data() + part.size() &&
                    value >= parameters[p].lowest && value <= parameters[p].highest) {
                    item.values[p] = value;
                }
            }
            listed.push_back(item);
        }
    }
    for (int i = 0; i < static_cast<int>(effects().size()); ++i) {
        if (!known(i)) {
            listed.push_back(fresh(i));
        }
    }
    // The fixed ones first, in their own order; the others as the line has them.
    std::stable_sort(listed.begin(), listed.end(), [](const Item &a, const Item &b) {
        const bool first = kEffects[a.effect].fixed;
        const bool second = kEffects[b.effect].fixed;
        return first != second ? first : first && a.effect < b.effect;
    });
    // Of alternatives the line has both on, the first stays.
    for (std::size_t i = 0; i < listed.size(); ++i) {
        for (std::size_t j = i + 1; j < listed.size() && listed[i].enabled; ++j) {
            listed[j].enabled = listed[j].enabled && !rivals(listed[i], listed[j]);
        }
    }
    Chain chain;
    chain.items_ = std::move(listed);
    return chain;
}

} // namespace retrofx
