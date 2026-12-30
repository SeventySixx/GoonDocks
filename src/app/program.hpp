#pragma once

#include "app/play_session.hpp"
#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/typewriter.hpp"
#include "render/room_image.hpp"

#include <optional>
#include <utility>

namespace gd {

// What the original does around the game: the title, the copyright page and the START/CONTINUE
// menu, the password screen behind CONTINUE, then the game, and the title again if it is given up.
// A title left alone scrolls in, shows the copyright page and tells the story, then comes to rest
// and, after the copyright page, plays a demo of play, and starts over.
class Program {
public:
    enum class Mode {
        Title,
        IdleCopyright, // The first two screens of the title left alone.
        Story,
        RestTitle, // The title at rest, and the copyright page after it: from here
        Copyright, // Start opens the menu, and left alone they lead to the demo.
        Demo,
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
    // How wide the playfield in sight is, for the games to come too.
    void set_view_width(int width) { view_width_ = width; }
    // The game under way, if there is one to keep; and one kept, gone on with from any mode.
    [[nodiscard]] std::optional<save::Snapshot> snapshot() const;
    void restore(const save::Snapshot &snapshot);
    // The same game, to look at; null when there is none.
    [[nodiscard]] const game::GameState *playing_state() const {
        return mode_ == Mode::Playing && session_ ? &std::as_const(*session_).state() : nullptr;
    }

    [[nodiscard]] Mode mode() const { return mode_; }
    [[nodiscard]] IndexedImage image(int width = kScreenWidth) const;
    // Of the last step, as in PlaySession.
    [[nodiscard]] const game::Sounds &sounds() const { return sounds_; }
    [[nodiscard]] bool frozen() const { return session_ && session_->frozen(); }
    [[nodiscard]] bool restricts_sounds() const { return session_ && session_->restricts_sounds(); }

private:
    [[nodiscard]] bool start_game();
    void read_password();
    void step_story();
    void start_demo();
    void change(Mode mode);
    [[nodiscard]] IndexedImage password_image() const;

    const assets::AssetPack &pack_;
    int layer_;
    int area_;
    int screen_;
    Mode mode_ = Mode::Title;
    InputFrame previous_;
    int frames_ = 0;       // In the current mode.
    std::size_t demo_ = 0; // The one to play next.
    bool continuing_ = false; // The menu's pointer is on CONTINUE.
    game::PasswordEntry entry_;
    game::Typewriter story_{.page = assets::kIntroPage};
    std::optional<PlaySession> session_;
    game::Sounds sounds_;
    int view_width_ = kScreenWidth;
};

} // namespace gd
