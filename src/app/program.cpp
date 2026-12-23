#include "app/program.hpp"

#include "render/picture_image.hpp"

namespace gd {
namespace {

constexpr int kTitleWait = 0x78;    // Frames of the title after Start (7:CD4F).
// A title left alone (mode 0 of the original): frames of the title and of the copyright page.
constexpr int kTitleIdle = 376;
constexpr int kCopyrightIdle = 261;
constexpr int kStoryHold = 1;    // After the story is told.
constexpr int kStartBlink = 0x50;   // Frames START blinks before the game (7:CEB4).
// The game then loads, dark, while the jingle ends: measured from Start to the game's silence.
constexpr int kStartFrames = 163;
constexpr int kBlinkBit = 8;        // START is blank while this bit of the countdown is set.
constexpr int kPointerX = 0x58;     // Sprite coordinates of the pointer (7:CE7D).
constexpr int kStartY = 0x60;
constexpr int kContinueY = 0x80;
constexpr int kSpriteTopOffset = 1; // A sprite shows one line below its y.
// The password screen (6:8D02, 6:8CB6): where the pointer and each symbol are.
constexpr std::array<std::uint8_t, game::kPasswordLength + 1> kCursorX{
    0x38, 0x40, 0x48, 0x58, 0x60, 0x68, 0x70, 0x80, 0x88, 0x90, 0xA0, 0xA8, 0xB0, 0xB8, 0x70};
constexpr int kCursorY = 0x60;
constexpr int kEndCursorY = 0x90;
constexpr std::uint16_t kSymbolRow = 0x100; // Of the name table.
constexpr std::array<std::uint8_t, game::kPasswordLength> kSymbolCells{
    0xE7, 0xE8, 0xE9, 0xEB, 0xEC, 0xED, 0xEE, 0xF0, 0xF1, 0xF2, 0xF4, 0xF5, 0xF6, 0xF7};

} // namespace

Program::Program(const assets::AssetPack &pack, int layer, int area, int screen)
    : pack_(pack), layer_(layer), area_(area), screen_(screen) {}

bool Program::start_game() {
    session_.emplace(pack_);
    if (!session_->select(layer_, area_, screen_)) {
        session_.reset();
        return false;
    }
    mode_ = Mode::Playing;
    return true;
}

void Program::read_password() {
    const auto inventory = game::decode_password(entry_.symbols, pack_.story.password_marks);
    if (inventory && start_game()) {
        session_->resume(*inventory);
        return;
    }
    sounds_.play(game::Sound::Silence);
    sounds_.play(game::Sound::CannotUse);
    mode_ = Mode::Menu; // A wrong one goes back to the menu.
    continuing_ = false;
    frames_ = 0;
}

bool Program::play_now() {
    return start_game();
}

void Program::step_story() {
    const bool told = story_.done;
    game::step_typing(story_, pack_.story, pack_.story.fratelli_talk, {});
    if (story_.struck) {
        sounds_.play(game::Sound::Typing);
    }
    if (story_.done && !told) {
        frames_ = 0;
    } else if (story_.done && frames_ >= kStoryHold) {
        mode_ = Mode::Title;
        frames_ = 0;
    }
}

void Program::step(InputFrame input) {
    const InputFrame pressed = input.without(previous_);
    const bool start = pressed.held(Button::Start);
    const bool select = pressed.held(Button::Select);
    previous_ = input;
    ++frames_;
    sounds_.requests.clear();
    switch (mode_) {
    case Mode::Title:
    case Mode::IdleCopyright:
    case Mode::Story:
        // Start or Select cuts the idle screens short.
        if (start || select) {
            if (mode_ == Mode::Story) {
                sounds_.play(game::Sound::Silence);
            }
            mode_ = Mode::TitleWait;
            frames_ = 0;
        } else if (mode_ == Mode::Title && frames_ >= kTitleIdle) {
            mode_ = Mode::IdleCopyright;
            frames_ = 0;
        } else if (mode_ == Mode::IdleCopyright && frames_ >= kCopyrightIdle) {
            mode_ = Mode::Story;
            frames_ = 0;
            story_ = {.page = assets::kIntroPage};
            sounds_.play(game::Sound::Silence);
            sounds_.play(game::Sound::TitleStory);
        } else if (mode_ == Mode::Story) {
            step_story();
        }
        break;
    case Mode::TitleWait:
        if (frames_ >= kTitleWait) {
            mode_ = Mode::Copyright;
            frames_ = 0;
        }
        break;
    case Mode::Copyright:
        if (start) {
            mode_ = Mode::Menu;
            continuing_ = false;
            frames_ = 0;
        }
        break;
    case Mode::Menu:
        if (select) {
            continuing_ = !continuing_;
            sounds_.play(game::Sound::MenuMove);
        } else if (start && continuing_) {
            mode_ = Mode::Password;
            entry_ = {};
            frames_ = 0;
            sounds_.play(game::Sound::PasswordScreen);
        } else if (start) {
            mode_ = Mode::Starting;
            frames_ = 0;
            sounds_.play(game::Sound::Start);
        }
        break;
    case Mode::Password: {
        const int cursor = entry_.cursor;
        const bool done = game::step_password_entry(entry_, input, pressed);
        if (entry_.cursor != cursor) {
            sounds_.play(game::Sound::Cursor);
        }
        if (done) {
            read_password();
        }
        break;
    }
    case Mode::Starting:
        if (frames_ >= kStartFrames) {
            (void)start_game();
        }
        break;
    case Mode::Playing:
        session_->step(input);
        sounds_ = session_->sounds();
        if (session_->left()) {
            session_.reset();
            mode_ = Mode::Title;
            frames_ = 0;
        }
        break;
    }
}

IndexedImage Program::password_image() const {
    std::array<assets::Cell, game::kPasswordLength> cells{};
    for (std::size_t i = 0; i < cells.size(); ++i) {
        cells[i] = {static_cast<std::uint16_t>(kSymbolRow + kSymbolCells[i]), entry_.symbols[i]};
    }
    IndexedImage image = draw_written(pack_, assets::kPasswordPicture, cells);
    if (const assets::Picture *picture = find_picture(pack_, assets::kPasswordPicture)) {
        const auto cursor = static_cast<std::size_t>(entry_.cursor);
        const int y = cursor == game::kPasswordLength ? kEndCursorY : kCursorY;
        draw_menu_pointer(pack_, *picture, kCursorX[cursor], y + kSpriteTopOffset, image);
    }
    return image;
}

IndexedImage Program::image() const {
    if (mode_ == Mode::Playing) {
        return session_->image();
    }
    if (mode_ == Mode::Password) {
        return password_image();
    }
    if (mode_ == Mode::Starting && frames_ >= kStartBlink) {
        return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, 0x0F);
    }
    if (mode_ == Mode::Story) {
        return draw_written(pack_, assets::kGameOverPicture, story_.cells);
    }
    std::uint8_t id = assets::kTitlePicture;
    if (mode_ == Mode::Copyright || mode_ == Mode::IdleCopyright) {
        id = assets::kCopyrightPicture;
    } else if (mode_ == Mode::Menu || mode_ == Mode::Starting) {
        const int countdown = kStartBlink - frames_;
        const bool blank = mode_ == Mode::Starting && (countdown & kBlinkBit) != 0;
        id = blank ? assets::kMenuBlinkPicture : assets::kMenuPicture;
    }
    const assets::Picture *picture = find_picture(pack_, id);
    if (picture == nullptr) {
        return IndexedImage(static_cast<std::size_t>(kScreenWidth) * kScreenHeight, 0x0F);
    }
    IndexedImage image = draw_picture(pack_, *picture);
    if (mode_ == Mode::Menu || mode_ == Mode::Starting) {
        draw_menu_pointer(pack_, *picture, kPointerX,
                          (continuing_ ? kContinueY : kStartY) + kSpriteTopOffset, image);
    }
    return image;
}

} // namespace gd
