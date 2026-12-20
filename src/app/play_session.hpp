#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/player.hpp"
#include "render/room_image.hpp"

#include <cstddef>

namespace gd {

// One area with the player in it. Start returns to where the player appeared. Exits are not
// implemented yet, so falling or climbing out of the screen does the same.
class PlaySession {
public:
    // The pack must be valid and outlive the session.
    explicit PlaySession(const assets::AssetPack &pack);

    // False, changing nothing, if there is no such screen.
    [[nodiscard]] bool select(int layer, int area, int screen);
    void step(InputFrame input);

    [[nodiscard]] const game::Player &player() const { return player_; }
    [[nodiscard]] IndexedImage image() const;

private:
    void respawn();

    const assets::AssetPack &pack_;
    std::size_t area_ = 0;
    std::size_t screen_ = 0;
    game::Player player_;
    InputFrame previous_;
};

// Where to put a player entering a screen: standing near its middle, low rather than high. Not
// the original's entry points, which are not decoded yet.
[[nodiscard]] game::Player spawn_player(const assets::AssetPack &pack, const assets::Area &area,
                                        std::size_t screen);

} // namespace gd
