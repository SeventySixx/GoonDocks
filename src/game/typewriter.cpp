#include "game/typewriter.hpp"

#include <algorithm>

namespace gd::game {
namespace {

constexpr int kFramesPerCharacter = 9;
constexpr int kMouthCloses = 7; // Frames of silence before the mouth shuts and the eyes move.
constexpr std::size_t kMouthOpen = 0;
constexpr std::size_t kMouthShut = 1;
constexpr std::size_t kEyes = 2; // Four of them.

void write(Typewriter &typing, assets::Cell cell) {
    const auto found =
        std::find_if(typing.cells.begin(), typing.cells.end(),
                     [cell](const assets::Cell &old) { return old.offset == cell.offset; });
    if (found != typing.cells.end()) {
        found->value = cell.value;
    } else {
        typing.cells.push_back(cell);
    }
}

void write(Typewriter &typing, const assets::Stamp &stamp) {
    for (const assets::Cell &cell : stamp) {
        write(typing, cell);
    }
}

// Whether a character that is not a space was typed.
bool type(Typewriter &typing, const assets::Page &page, std::span<const std::uint8_t> password) {
    if (typing.line >= page.lines.size()) {
        typing.done = true;
        typing.silence = 0;
        return false;
    }
    const assets::PageLine &line = page.lines[typing.line];
    const std::span<const std::uint8_t> text = line.password ? password : std::span(line.text);
    if (typing.column < text.size()) {
        const std::uint8_t character = text[typing.column];
        write(typing, {static_cast<std::uint16_t>(line.cell + typing.column), character});
        ++typing.column;
        return character != 0;
    }
    if (line.clears) {
        write(typing, page.clear);
    }
    ++typing.line;
    typing.column = 0;
    return false;
}

} // namespace

void start_page(Typewriter &typing, std::size_t page) {
    typing.page = page;
    typing.line = 0;
    typing.column = 0;
    typing.wait = 0;
    typing.silence = 0;
    typing.done = false;
}

void step_typing(Typewriter &typing, const assets::Story &story,
                 std::span<const assets::Stamp> talk, std::span<const std::uint8_t> password) {
    bool spoke = false;
    typing.struck = false;
    if (!typing.done) {
        if (typing.page >= story.pages.size()) {
            typing.done = true;
        } else if (++typing.wait >= kFramesPerCharacter) {
            typing.wait = 0;
            spoke = type(typing, story.pages[typing.page], password);
            typing.struck = spoke;
        }
    }
    if (talk.size() < assets::kTalkStamps) {
        return;
    }
    if (spoke) {
        typing.silence = 0;
        write(typing, talk[kMouthOpen]);
    } else if (++typing.silence == kMouthCloses) {
        write(typing, talk[kMouthShut]);
        write(typing, talk[kEyes + typing.column % 4]);
    }
}

} // namespace gd::game
