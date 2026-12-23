#include "game/game_over.hpp"

namespace gd::game {

void step_game_over(GameOver &over, const assets::Story &story, const Inventory &inventory,
                    std::uint8_t seed, InputFrame pressed) {
    using Stage = GameOver::Stage;
    const auto type = [&](Stage next) {
        const auto line = password_line(over.password);
        step_typing(over.typing, story, story.fratelli_talk, line);
        if (over.typing.done) {
            over.stage = next;
        }
    };
    switch (over.stage) {
    case Stage::Question: // The answer is taken while it is still being asked.
        type(Stage::Waiting);
        [[fallthrough]];
    case Stage::Waiting:
        if (pressed.held(Button::Start)) {
            start_page(over.typing, assets::kLuckPage);
            over.stage = Stage::Luck;
        } else if (pressed.held(Button::Select)) {
            over.password = encode_password(inventory, story.password_marks, seed);
            start_page(over.typing, assets::kPasswordPage);
            over.stage = Stage::Telling;
        }
        break;
    case Stage::Luck:
        if (pressed.held(Button::Start)) {
            over.stage = Stage::Continue;
        } else {
            type(Stage::Continue);
        }
        break;
    case Stage::Telling:
        type(Stage::Shown);
        break;
    case Stage::Shown:
        if (pressed.held(Button::Select)) {
            over.stage = Stage::Leave;
        }
        break;
    case Stage::Continue:
    case Stage::Leave:
        break;
    }
}

} // namespace gd::game
