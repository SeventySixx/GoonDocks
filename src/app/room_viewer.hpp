#pragma once

#include "assets/asset_pack.hpp"
#include "core/input_frame.hpp"
#include "render/room_image.hpp"

#include <cstddef>

namespace gd {

// Browses the imported rooms: Left/Right change screen, Up/Down change area.
class RoomViewer {
public:
    // The pack must be valid and outlive the viewer.
    explicit RoomViewer(const assets::AssetPack &pack);

    // False, leaving the current room, if there is no such screen.
    [[nodiscard]] bool select(int layer, int area, int screen);
    void step(InputFrame input);

    [[nodiscard]] const IndexedImage &image() const { return image_; }

private:
    void redraw();

    const assets::AssetPack &pack_;
    std::size_t area_ = 0;
    std::size_t screen_ = 0;
    InputFrame previous_;
    IndexedImage image_;
};

} // namespace gd
