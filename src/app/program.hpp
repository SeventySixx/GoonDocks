#pragma once

#include "app/play_session.hpp"
#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "render/room_image.hpp"

#include <optional>

namespace gd {

// What the original does before the game: the title, the copyright page and the START/CONTINUE
// menu, then the game. CONTINUE needs the password screen, which is not made yet: it does nothing.
class Program {
public:
    enum class Mode { Title, TitleWait, Copyright, Menu, Starting, Playing };

    // The pack must be valid and outlive the program. A new game starts at the given place.
    Program(const assets::AssetPack &pack, int layer, int area, int screen);

    // Goes straight into the game, as a development aid does.
    [[nodiscard]] bool play_now();
    void step(InputFrame input);

    [[nodiscard]] Mode mode() const { return mode_; }
    [[nodiscard]] IndexedImage image() const;

private:
    [[nodiscard]] bool start_game();

    const assets::AssetPack &pack_;
    int layer_;
    int area_;
    int screen_;
    Mode mode_ = Mode::Title;
    InputFrame previous_;
    int frames_ = 0;       // In the current mode.
    bool continuing_ = false; // The menu's pointer is on CONTINUE.
    std::optional<PlaySession> session_;
};

} // namespace gd
