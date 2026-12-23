#pragma once

#include "app/play_session.hpp"
#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/typewriter.hpp"
#include "render/room_image.hpp"

#include <optional>

namespace gd {

// What the original does around the game: the title, the copyright page and the START/CONTINUE
// menu, the password screen behind CONTINUE, then the game, and the title again if it is given up.
// A title left alone tells the story, then comes back; the original's demo of play is not done.
class Program {
public:
    enum class Mode {
        Title,
        IdleCopyright, // The first two screens of the title left alone.
        Story,
        TitleWait,
        Copyright,
        Menu,
        Password,
        Starting,
        Playing,
    };

    // The pack must be valid and outlive the program. A new game starts at the given place.
    Program(const assets::AssetPack &pack, int layer, int area, int screen);

    // Goes straight into the game, as a development aid does.
    [[nodiscard]] bool play_now();
    void step(InputFrame input);

    [[nodiscard]] Mode mode() const { return mode_; }
    [[nodiscard]] IndexedImage image() const;
    // Of the last step, as in PlaySession.
    [[nodiscard]] const game::Sounds &sounds() const { return sounds_; }
    [[nodiscard]] bool frozen() const { return session_ && session_->frozen(); }
    [[nodiscard]] bool restricts_sounds() const { return session_ && session_->restricts_sounds(); }

private:
    [[nodiscard]] bool start_game();
    void read_password();
    void step_story();
    [[nodiscard]] IndexedImage password_image() const;

    const assets::AssetPack &pack_;
    int layer_;
    int area_;
    int screen_;
    Mode mode_ = Mode::Title;
    InputFrame previous_;
    int frames_ = 0;       // In the current mode.
    bool continuing_ = false; // The menu's pointer is on CONTINUE.
    game::PasswordEntry entry_;
    game::Typewriter story_{.page = assets::kIntroPage};
    std::optional<PlaySession> session_;
    game::Sounds sounds_;
};

} // namespace gd
