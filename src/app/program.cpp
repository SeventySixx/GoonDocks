#include "app/program.hpp"

#include "render/picture_image.hpp"

namespace gd {
namespace {

constexpr int kTitleWait = 0x78;    // Frames of the title after Start (7:CD4F).
constexpr int kStartBlink = 0x50;   // Frames START blinks before the game (7:CEB4).
constexpr int kBlinkBit = 8;        // START is blank while this bit of the countdown is set.
constexpr int kPointerX = 0x58;     // Sprite coordinates of the pointer (7:CE7D).
constexpr int kStartY = 0x60;
constexpr int kContinueY = 0x80;
constexpr int kSpriteTopOffset = 1; // A sprite shows one line below its y.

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

bool Program::play_now() {
    return start_game();
}

void Program::step(InputFrame input) {
    const bool start = input.without(previous_).held(Button::Start);
    const bool select = input.without(previous_).held(Button::Select);
    previous_ = input;
    ++frames_;
    switch (mode_) {
    case Mode::Title:
        if (start) {
            mode_ = Mode::TitleWait;
            frames_ = 0;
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
        } else if (start && !continuing_) {
            mode_ = Mode::Starting;
            frames_ = 0;
        }
        break;
    case Mode::Starting:
        if (frames_ >= kStartBlink) {
            (void)start_game();
        }
        break;
    case Mode::Playing:
        session_->step(input);
        break;
    }
}

IndexedImage Program::image() const {
    if (mode_ == Mode::Playing) {
        return session_->image();
    }
    std::uint8_t id = assets::kTitlePicture;
    if (mode_ == Mode::Copyright) {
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
