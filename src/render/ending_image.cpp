#include "render/ending_image.hpp"

#include "render/picture_image.hpp"

#include <array>

namespace gd {
namespace {

// Sprites that are never seen, ahead of the one who walks and behind the picture: they cut it
// where the van's door is, and at the right edge where it comes from (7:D140).
constexpr std::uint16_t kMaskTile = 0x44;
constexpr std::uint8_t kMaskAttributes = 0x23;
constexpr int kNearEdge = 0xD0;
struct Place {
    int x;
    int y;
};
constexpr std::array<Place, 4> kDoorMask{{{0x80, 0x60}, {0x80, 0x50}, {0x88, 0x60}, {0x88, 0x50}}};
constexpr std::array<Place, 4> kEdgeMask{{{0xF0, 0x6C}, {0xF0, 0x5C}, {0xF8, 0x6C}, {0xF8, 0x5C}}};

} // namespace

IndexedImage draw_ending(const assets::AssetPack &pack, const game::Ending &ending) {
    if (ending.stage != game::Ending::Stage::Told) {
        return draw_written(pack, assets::kLastPicture, {});
    }
    IndexedImage image = draw_written(pack, assets::kEndingPicture, ending.typing.cells);
    const assets::Picture *picture = find_picture(pack, assets::kEndingPicture);
    if (!ending.walking || picture == nullptr) {
        return image;
    }
    const IndexedImage behind = image;
    for (const assets::Sprite &sprite : pack.sprites) {
        if (sprite.id == ending.walk.sprite) {
            draw_picture_sprite(pack, *picture, sprite, ending.x, ending.y + 1, image);
        }
    }
    // What the mask covers shows the picture again.
    IndexedImage mask = behind;
    assets::Sprite cut;
    cut.pieces.push_back({.x = 0, .y = 0, .tile = kMaskTile, .attributes = kMaskAttributes});
    for (const Place &place : ending.x >= kNearEdge ? kEdgeMask : kDoorMask) {
        draw_picture_sprite(pack, *picture, cut, place.x, place.y + 1, mask);
    }
    for (std::size_t i = 0; i < image.size(); ++i) {
        if (mask[i] != behind[i]) {
            image[i] = behind[i];
        }
    }
    return image;
}

} // namespace gd
