#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"
#include "render/room_image.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace gd {

// The player in the world, from a chosen screen. Ladders lead to other areas, and Up at a door to
// a first-person room: there A chooses GO and a direction takes that way out. Start
// returns to the chosen screen, and so does falling out of the screen.
class PlaySession {
public:
    // The pack must be valid and outlive the session.
    explicit PlaySession(const assets::AssetPack &pack);

    // False, changing nothing, if there is no such screen.
    [[nodiscard]] bool select(int layer, int area, int screen);
    void step(InputFrame input);

    [[nodiscard]] const game::Player &player() const { return player_; }
    // The number of the first-person room the player is in, if any.
    [[nodiscard]] std::optional<std::uint8_t> room() const;
    [[nodiscard]] IndexedImage image() const;

private:
    struct Visit {
        std::uint8_t room = 0;
        std::uint8_t character = 0; // Of the view being looked at.
        bool choosing_way = false;
        int frames = 0; // Spent in the room.
    };

    void respawn();
    void settle();
    void step_visit(InputFrame pressed);

    const assets::AssetPack &pack_;
    std::size_t start_area_ = 0;
    std::size_t area_ = 0;
    std::size_t screen_ = 0;
    game::Player player_;
    game::Objects objects_;
    game::Clock clock_;
    InputFrame previous_;
    bool up_used_ = false;
    std::optional<Visit> visit_;
};

// Where to put a player entering a screen: standing near its middle, low rather than high. Not
// the original's entry points, which are not decoded yet.
[[nodiscard]] game::Player spawn_player(const assets::AssetPack &pack, const assets::Area &area,
                                        std::size_t screen);

} // namespace gd
