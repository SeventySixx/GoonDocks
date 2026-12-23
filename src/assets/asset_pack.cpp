#include "assets/asset_pack.hpp"

#include <algorithm>
#include <string_view>

namespace gd::assets {
namespace {

constexpr std::string_view kMagic = "GDAP";
constexpr std::string_view kGraphicsTag = "GFXS";
constexpr std::string_view kPaletteTag = "PALS";
constexpr std::string_view kThemeTag = "THEM";
constexpr std::string_view kAreaTag = "AREA";
constexpr std::string_view kSpriteTag = "SPRT";
constexpr std::string_view kRoomTag = "ROOM";
constexpr std::string_view kPictureTag = "PICT";
constexpr std::string_view kPauseTag = "PAUS";
constexpr std::string_view kStoryTag = "STRY";
constexpr std::string_view kSoundTag = "SOUN";
constexpr std::string_view kCeilingTag = "CEIL";
constexpr std::string_view kDemoTag = "DEMO";

using Bytes = std::vector<std::uint8_t>;

void put(Bytes &out, std::uint32_t value, int size) {
    for (int i = 0; i < size; ++i) {
        out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
}

void put_text(Bytes &out, std::string_view text) {
    out.insert(out.end(), text.begin(), text.end());
}

// Bounds-checked reader. After the first overrun every read yields zero and ok() is false.
class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) : data_(data) {}

    std::span<const std::uint8_t> bytes(std::size_t count) {
        if (!ok_ || count > data_.size() - position_) {
            ok_ = false;
            return {};
        }
        const auto result = data_.subspan(position_, count);
        position_ += count;
        return result;
    }

    std::uint32_t number(int size) {
        std::uint32_t value = 0;
        int shift = 0;
        for (const std::uint8_t byte : bytes(static_cast<std::size_t>(size))) {
            value |= static_cast<std::uint32_t>(byte) << shift;
            shift += 8;
        }
        return value;
    }

    std::uint16_t u16() { return static_cast<std::uint16_t>(number(2)); }
    std::uint8_t u8() { return static_cast<std::uint8_t>(number(1)); }

    bool text_is(std::string_view expected) {
        const auto actual = bytes(expected.size());
        return std::equal(actual.begin(), actual.end(), expected.begin(), expected.end(),
                          [](std::uint8_t a, char b) { return a == static_cast<std::uint8_t>(b); });
    }

    [[nodiscard]] bool ok() const { return ok_; }
    [[nodiscard]] bool finished() const { return ok_ && position_ == data_.size(); }

private:
    std::span<const std::uint8_t> data_;
    std::size_t position_ = 0;
    bool ok_ = true;
};

Bytes write_graphics(const std::vector<GraphicsSet> &sets) {
    Bytes out;
    put(out, static_cast<std::uint32_t>(sets.size()), 2);
    for (const GraphicsSet &set : sets) {
        put(out, static_cast<std::uint32_t>(set.patches.size()), 2);
        for (const TilePatch &patch : set.patches) {
            put(out, patch.first_tile, 2);
            put(out, static_cast<std::uint32_t>(patch.tiles.size()), 2);
            for (const Tile &tile : patch.tiles) {
                out.insert(out.end(), tile.begin(), tile.end());
            }
        }
    }
    return out;
}

Bytes write_palettes(const std::vector<Palette> &palettes) {
    Bytes out;
    put(out, static_cast<std::uint32_t>(palettes.size()), 2);
    for (const Palette &palette : palettes) {
        put(out, palette.id, 1);
        put(out, static_cast<std::uint32_t>(palette.colors.size()), 1);
        out.insert(out.end(), palette.colors.begin(), palette.colors.end());
    }
    return out;
}

Bytes write_themes(const std::vector<Theme> &themes) {
    Bytes out;
    put(out, static_cast<std::uint32_t>(themes.size()), 2);
    for (const Theme &theme : themes) {
        put(out, theme.graphics_set, 1);
        out.insert(out.end(), theme.palette_ids.begin(), theme.palette_ids.end());
        out.insert(out.end(), theme.collision_limits.begin(), theme.collision_limits.end());
        put(out, static_cast<std::uint32_t>(theme.blocks.size()), 2);
        for (const Block &block : theme.blocks) {
            put(out, block.attribute, 1);
            out.insert(out.end(), block.tiles.begin(), block.tiles.end());
        }
    }
    return out;
}

void write_enemies(Bytes &out, const std::vector<EnemySpawn> &enemies) {
    put(out, static_cast<std::uint32_t>(enemies.size()), 1);
    for (const EnemySpawn &enemy : enemies) {
        put(out, enemy.x, 2);
        put(out, enemy.y, 1);
        put(out, enemy.type, 1);
        put(out, enemy.slot, 1);
        put(out, enemy.parameter, 1);
    }
}

Bytes write_areas(const std::vector<Area> &areas) {
    Bytes out;
    put(out, static_cast<std::uint32_t>(areas.size()), 2);
    for (const Area &area : areas) {
        put(out, area.layer, 1);
        put(out, area.index, 1);
        put(out, area.first_screen, 1);
        put(out, static_cast<std::uint32_t>(area.screens.size()), 2);
        for (const Screen &screen : area.screens) {
            put(out, screen.theme, 1);
            out.insert(out.end(), screen.blocks.begin(), screen.blocks.end());
        }
        put(out, static_cast<std::uint32_t>(area.platforms.size()), 1);
        for (const PlatformSpawn &platform : area.platforms) {
            put(out, platform.x, 2);
            put(out, platform.y, 1);
            put(out, platform.type, 1);
        }
        write_enemies(out, area.dwellers);
        write_enemies(out, area.intruders);
        put(out, static_cast<std::uint32_t>(area.restarts.size()), 1);
        for (const Restart &restart : area.restarts) {
            put(out, restart.page, 1);
            put(out, restart.column, 2);
            put(out, restart.row, 1);
        }
    }
    return out;
}

Bytes write_sprites(const std::vector<Sprite> &sprites, const std::vector<Animation> &animations,
                    const AssetPack &pack) {
    Bytes out;
    put(out, static_cast<std::uint32_t>(sprites.size()), 2);
    for (const Sprite &sprite : sprites) {
        put(out, sprite.id, 1);
        put(out, static_cast<std::uint32_t>(sprite.pieces.size()), 1);
        for (const SpritePiece &piece : sprite.pieces) {
            put(out, static_cast<std::uint8_t>(piece.x), 1);
            put(out, static_cast<std::uint8_t>(piece.y), 1);
            put(out, piece.tile, 2);
            put(out, piece.attributes, 1);
        }
    }
    put(out, static_cast<std::uint32_t>(animations.size()), 2);
    for (const Animation &animation : animations) {
        put(out, animation.id, 1);
        put(out, animation.duration, 1);
        put(out, animation.holds ? 1 : 0, 1);
        put(out, static_cast<std::uint32_t>(animation.sprites.size()), 1);
        out.insert(out.end(), animation.sprites.begin(), animation.sprites.end());
    }
    put(out, static_cast<std::uint32_t>(pack.enemies.size()), 1);
    for (const EnemyKind &kind : pack.enemies) {
        put(out, static_cast<std::uint32_t>(kind.animations.size()), 1);
        out.insert(out.end(), kind.animations.begin(), kind.animations.end());
        put(out, kind.flags, 1);
        put(out, kind.damage, 1);
        put(out, kind.hit_points, 1);
        put(out, kind.fire_damage, 1);
        put(out, kind.bomb_damage, 1);
        put(out, kind.box.x, 1);
        put(out, kind.box.y, 1);
        put(out, kind.reach.x, 1);
        put(out, kind.reach.y, 1);
        put(out, kind.speed, 2);
    }
    for (const HitBox &box : {pack.player_box, pack.crouch_box, pack.yoyo_box}) {
        put(out, box.x, 1);
        put(out, box.y, 1);
    }
    for (const HitBox &box : pack.weapon_boxes) {
        put(out, box.x, 1);
        put(out, box.y, 1);
    }
    for (const auto &path : pack.yoyo_paths) {
        for (const Offset &offset : path) {
            put(out, offset.x, 1);
            put(out, offset.y, 1);
        }
    }
    for (const std::int16_t speed : pack.dive_speeds) {
        put(out, static_cast<std::uint16_t>(speed), 2);
    }
    return out;
}

template <class T> std::uint32_t count_of(const std::vector<T> &values) {
    return static_cast<std::uint32_t>(values.size());
}

Bytes write_pictures(const std::vector<Picture> &pictures) {
    Bytes out;
    put(out, count_of(pictures), 2);
    for (const Picture &picture : pictures) {
        put(out, picture.id, 1);
        put(out, count_of(picture.sets), 1);
        out.insert(out.end(), picture.sets.begin(), picture.sets.end());
        out.insert(out.end(), picture.colors.begin(), picture.colors.end());
        out.insert(out.end(), picture.screen.begin(), picture.screen.end());
        put(out, picture.drop, 1);
    }
    return out;
}

Bytes write_interiors(const Interiors &interiors) {
    Bytes out;
    put(out, count_of(interiors.screen), 2);
    out.insert(out.end(), interiors.screen.begin(), interiors.screen.end());
    put(out, count_of(interiors.blocks), 2);
    for (const Block &block : interiors.blocks) {
        put(out, block.attribute, 1);
        out.insert(out.end(), block.tiles.begin(), block.tiles.end());
    }
    put(out, count_of(interiors.views), 2);
    for (const RoomView &view : interiors.views) {
        put(out, view.character, 1);
        put(out, view.dark ? 1 : 0, 1);
        put(out, view.has_item ? 1 : 0, 1);
        put(out, view.item, 1);
        put(out, view.item_sprite, 1);
        put(out, view.occupant_sprite, 1);
        put(out, view.greeting, 1);
        put(out, view.farewell, 1);
        for (const std::uint8_t value : {view.flags, view.target_x, view.target_y, view.ladder,
                                         view.unlocked_item, view.unlock_message}) {
            put(out, value, 1);
        }
        out.insert(out.end(), view.blocks.begin(), view.blocks.end());
        put(out, count_of(view.exits), 1);
        for (const Exit &exit : view.exits) {
            put(out, static_cast<std::uint32_t>(exit.direction), 1);
            put(out, exit.inner ? 1 : 0, 1);
            put(out, exit.target, 1);
            put(out, exit.area, 1);
            put(out, exit.column, 1);
            put(out, exit.row, 1);
            put(out, static_cast<std::uint32_t>(exit.opening), 1);
        }
    }
    put(out, count_of(interiors.rooms), 2);
    for (const Room &room : interiors.rooms) {
        put(out, room.graphics_set, 1);
        put(out, room.palette_id, 1);
        put(out, room.character, 1);
        put(out, room.faces_viewer ? 1 : 0, 1);
    }
    put(out, count_of(interiors.doors), 2);
    for (const Door &door : interiors.doors) {
        put(out, door.layer, 1);
        put(out, door.area, 1);
        put(out, door.x, 2);
        put(out, door.y, 1);
        put(out, door.room, 1);
        put(out, door.lock, 1);
        put(out, door.flag, 1);
    }
    put(out, count_of(interiors.messages), 2);
    for (const auto &message : interiors.messages) {
        put(out, count_of(message), 2);
        out.insert(out.end(), message.begin(), message.end());
    }
    for (const Room &room : interiors.rooms) {
        put(out, room.hint, 1);
    }
    put(out, count_of(interiors.patches), 1);
    for (const auto &patch : interiors.patches) {
        out.insert(out.end(), patch.begin(), patch.end());
    }
    put(out, count_of(interiors.labels), 1);
    for (const Label &label : interiors.labels) {
        put(out, label.column, 1);
        put(out, label.row, 1);
        put(out, count_of(label.tiles), 1);
        out.insert(out.end(), label.tiles.begin(), label.tiles.end());
    }
    put(out, count_of(interiors.digits), 1);
    out.insert(out.end(), interiors.digits.begin(), interiors.digits.end());
    return out;
}

bool read_sprites(Reader reader, std::vector<Sprite> &sprites, std::vector<Animation> &animations,
                  AssetPack &pack) {
    const int sprite_count = reader.u16();
    for (int i = 0; i < sprite_count && reader.ok(); ++i) {
        Sprite sprite;
        sprite.id = reader.u8();
        const int pieces = reader.u8();
        for (int p = 0; p < pieces && reader.ok(); ++p) {
            SpritePiece piece;
            piece.x = static_cast<std::int8_t>(reader.u8());
            piece.y = static_cast<std::int8_t>(reader.u8());
            piece.tile = reader.u16();
            piece.attributes = reader.u8();
            if (piece.tile + 1 >= kTileCount) {
                return false;
            }
            sprite.pieces.push_back(piece);
        }
        sprites.push_back(std::move(sprite));
    }
    const int animation_count = reader.u16();
    for (int i = 0; i < animation_count && reader.ok(); ++i) {
        Animation animation;
        animation.id = reader.u8();
        animation.duration = reader.u8();
        animation.holds = reader.u8() != 0;
        const auto ids = reader.bytes(reader.u8());
        animation.sprites.assign(ids.begin(), ids.end());
        if (animation.sprites.empty()) {
            return false;
        }
        animations.push_back(std::move(animation));
    }
    const int types = reader.u8();
    for (int i = 0; i < types && reader.ok(); ++i) {
        EnemyKind kind;
        const int listed = reader.u8();
        for (int a = 0; a < listed && reader.ok(); ++a) {
            kind.animations.push_back(reader.u8());
        }
        kind.flags = reader.u8();
        kind.damage = reader.u8();
        kind.hit_points = reader.u8();
        kind.fire_damage = reader.u8();
        kind.bomb_damage = reader.u8();
        kind.box.x = reader.u8();
        kind.box.y = reader.u8();
        kind.reach.x = reader.u8();
        kind.reach.y = reader.u8();
        kind.speed = reader.u16();
        pack.enemies.push_back(kind);
    }
    for (HitBox *box : {&pack.player_box, &pack.crouch_box, &pack.yoyo_box}) {
        box->x = reader.u8();
        box->y = reader.u8();
    }
    for (HitBox &box : pack.weapon_boxes) {
        box.x = reader.u8();
        box.y = reader.u8();
    }
    for (auto &path : pack.yoyo_paths) {
        for (Offset &offset : path) {
            offset.x = reader.u8();
            offset.y = reader.u8();
        }
    }
    for (std::int16_t &speed : pack.dive_speeds) {
        speed = static_cast<std::int16_t>(reader.u16());
    }
    return reader.finished();
}

template <std::size_t N> void read_array(Reader &reader, std::array<std::uint8_t, N> &out) {
    const auto source = reader.bytes(N);
    std::copy(source.begin(), source.end(), out.begin());
}

bool read_themes(Reader reader, std::vector<Theme> &themes) {
    const int count = reader.u16();
    for (int i = 0; i < count && reader.ok(); ++i) {
        Theme theme;
        theme.graphics_set = reader.u8();
        read_array(reader, theme.palette_ids);
        read_array(reader, theme.collision_limits);
        const int blocks = reader.u16();
        for (int b = 0; b < blocks && reader.ok(); ++b) {
            Block block;
            block.attribute = reader.u8();
            read_array(reader, block.tiles);
            theme.blocks.push_back(block);
        }
        themes.push_back(std::move(theme));
    }
    return reader.finished();
}

bool read_enemies(Reader &reader, std::vector<EnemySpawn> &enemies) {
    const int count = reader.u8();
    for (int i = 0; i < count && reader.ok(); ++i) {
        EnemySpawn enemy;
        enemy.x = reader.u16();
        enemy.y = reader.u8();
        enemy.type = reader.u8();
        enemy.slot = reader.u8();
        enemy.parameter = reader.u8();
        if (enemy.type > kLastEnemyType || enemy.slot >= kEnemySlots) {
            return false;
        }
        enemies.push_back(enemy);
    }
    return true;
}

bool read_areas(Reader reader, std::vector<Area> &areas) {
    const int count = reader.u16();
    for (int i = 0; i < count && reader.ok(); ++i) {
        Area area;
        area.layer = reader.u8();
        area.index = reader.u8();
        area.first_screen = reader.u8();
        const int screens = reader.u16();
        for (int s = 0; s < screens && reader.ok(); ++s) {
            Screen screen;
            screen.theme = reader.u8();
            read_array(reader, screen.blocks);
            area.screens.push_back(screen);
        }
        const int platforms = reader.u8();
        for (int p = 0; p < platforms && reader.ok(); ++p) {
            PlatformSpawn platform;
            platform.x = reader.u16();
            platform.y = reader.u8();
            platform.type = reader.u8();
            if (platform.type < kFirstPlatformType || platform.type > kLastPlatformType) {
                return false;
            }
            area.platforms.push_back(platform);
        }
        if (!read_enemies(reader, area.dwellers) || !read_enemies(reader, area.intruders)) {
            return false;
        }
        const int restarts = reader.u8();
        for (int r = 0; r < restarts && reader.ok(); ++r) {
            Restart restart;
            restart.page = reader.u8();
            restart.column = reader.u16();
            restart.row = reader.u8();
            area.restarts.push_back(restart);
        }
        if (area.layer >= kLayers || area.screens.empty()) {
            return false;
        }
        areas.push_back(std::move(area));
    }
    return reader.finished();
}

bool read_pictures(Reader reader, const AssetPack &pack, std::vector<Picture> &pictures) {
    const int count = reader.u16();
    for (int i = 0; i < count && reader.ok(); ++i) {
        Picture picture;
        picture.id = reader.u8();
        const int sets = reader.u8();
        for (int s = 0; s < sets && reader.ok(); ++s) {
            picture.sets.push_back(reader.u8());
        }
        const auto colors = reader.bytes(kPictureColors);
        picture.colors.assign(colors.begin(), colors.end());
        const auto screen = reader.bytes(kStaticScreenBytes);
        picture.screen.assign(screen.begin(), screen.end());
        picture.drop = reader.u8();
        const bool known = std::all_of(picture.sets.begin(), picture.sets.end(), [&pack](auto id) {
            return id < pack.graphics_sets.size();
        });
        const bool valid_colors = std::all_of(picture.colors.begin(), picture.colors.end(),
                                              [](auto c) { return c < kMasterColors; });
        if (!known || !valid_colors) {
            return false;
        }
        pictures.push_back(std::move(picture));
    }
    return reader.finished();
}

void put_stamp(Bytes &out, const Stamp &stamp) {
    put(out, count_of(stamp), 2);
    for (const Cell &cell : stamp) {
        put(out, cell.offset, 2);
        put(out, cell.value, 1);
    }
}

bool read_stamp(Reader &reader, Stamp &stamp) {
    stamp.resize(reader.u16());
    for (Cell &cell : stamp) {
        cell.offset = reader.u16();
        cell.value = reader.u8();
        if (cell.offset >= kStaticScreenBytes) {
            return false;
        }
    }
    return reader.ok();
}

Bytes write_pause(const PauseScreen &pause) {
    Bytes out;
    put(out, count_of(pause.stamps), 1);
    for (const Stamp &stamp : pause.stamps) {
        put_stamp(out, stamp);
    }
    put(out, count_of(pause.spots), 1);
    for (const std::uint16_t spot : pause.spots) {
        put(out, spot, 2);
    }
    put(out, count_of(pause.cursors), 1);
    for (const auto &cursor : pause.cursors) {
        out.insert(out.end(), cursor.begin(), cursor.end());
    }
    return out;
}

bool read_pause(Reader reader, PauseScreen &pause) {
    const int stamps = reader.u8();
    for (int i = 0; i < stamps && reader.ok(); ++i) {
        Stamp stamp;
        if (!read_stamp(reader, stamp)) {
            return false;
        }
        pause.stamps.push_back(std::move(stamp));
    }
    const int spots = reader.u8();
    for (int i = 0; i < spots && reader.ok(); ++i) {
        pause.spots.push_back(reader.u16());
    }
    const int cursors = reader.u8();
    for (int i = 0; i < cursors && reader.ok(); ++i) {
        std::array<std::uint8_t, 2> cursor{};
        read_array(reader, cursor);
        pause.cursors.push_back(cursor);
    }
    const bool sized = (pause.stamps.empty() || pause.stamps.size() == kPauseStamps) &&
                       (pause.cursors.empty() || pause.cursors.size() == kPauseCursors);
    return sized && reader.finished();
}

constexpr std::uint8_t kLineIsPassword = 0x01;
constexpr std::uint8_t kLineClears = 0x02;

Bytes write_story(const Story &story) {
    Bytes out;
    for (const auto &row : story.password_marks) {
        out.insert(out.end(), row.begin(), row.end());
    }
    put(out, count_of(story.pages), 1);
    for (const Page &page : story.pages) {
        put_stamp(out, page.clear);
        put(out, count_of(page.lines), 1);
        for (const PageLine &line : page.lines) {
            put(out, line.cell, 2);
            put(out, (line.password ? kLineIsPassword : 0) | (line.clears ? kLineClears : 0), 1);
            put(out, count_of(line.text), 1);
            out.insert(out.end(), line.text.begin(), line.text.end());
        }
    }
    for (const auto *talk : {&story.fratelli_talk, &story.narrator_talk}) {
        put(out, count_of(*talk), 1);
        for (const Stamp &stamp : *talk) {
            put_stamp(out, stamp);
        }
    }
    put(out, count_of(story.finale.doors), 1);
    for (const auto &pair : story.finale.doors) {
        out.insert(out.end(), pair.begin(), pair.end());
    }
    put(out, count_of(story.finale.twinkles), 1);
    for (const Twinkle &twinkle : story.finale.twinkles) {
        put(out, twinkle.delay, 1);
        for (const TwinkleSprite &sprite : twinkle.sprites) {
            put(out, sprite.id, 1);
            put(out, sprite.x, 1);
            put(out, sprite.y, 1);
        }
    }
    return out;
}

bool read_story(Reader reader, Story &story) {
    for (auto &row : story.password_marks) {
        read_array(reader, row);
    }
    const int pages = reader.u8();
    for (int i = 0; i < pages && reader.ok(); ++i) {
        Page page;
        if (!read_stamp(reader, page.clear)) {
            return false;
        }
        const int lines = reader.u8();
        for (int n = 0; n < lines && reader.ok(); ++n) {
            PageLine line;
            line.cell = reader.u16();
            const std::uint8_t flags = reader.u8();
            line.password = (flags & kLineIsPassword) != 0;
            line.clears = (flags & kLineClears) != 0;
            const auto text = reader.bytes(reader.u8());
            line.text.assign(text.begin(), text.end());
            // A password line is as long as the password as laid out.
            const std::size_t length = line.password ? kPasswordPlaces : line.text.size();
            if (line.cell + length > kStaticScreenBytes) {
                return false;
            }
            page.lines.push_back(std::move(line));
        }
        story.pages.push_back(std::move(page));
    }
    for (auto *talk : {&story.fratelli_talk, &story.narrator_talk}) {
        const int stamps = reader.u8();
        for (int i = 0; i < stamps && reader.ok(); ++i) {
            Stamp stamp;
            if (!read_stamp(reader, stamp)) {
                return false;
            }
            talk->push_back(std::move(stamp));
        }
        if (!talk->empty() && talk->size() != kTalkStamps) {
            return false;
        }
    }
    const int doors = reader.u8();
    for (int i = 0; i < doors && reader.ok(); ++i) {
        std::array<std::uint8_t, 2> pair{};
        read_array(reader, pair);
        story.finale.doors.push_back(pair);
    }
    const int twinkles = reader.u8();
    for (int i = 0; i < twinkles && reader.ok(); ++i) {
        Twinkle twinkle;
        twinkle.delay = reader.u8();
        for (TwinkleSprite &sprite : twinkle.sprites) {
            sprite.id = reader.u8();
            sprite.x = reader.u8();
            sprite.y = reader.u8();
        }
        story.finale.twinkles.push_back(twinkle);
    }
    const bool doored = story.finale.doors.empty() || story.finale.doors.size() == kDoorSteps;
    return doored && (story.pages.empty() || story.pages.size() == kPages) && reader.finished();
}

Bytes write_sound(const SoundData &sound) {
    Bytes out;
    put(out, sound.base, 2);
    put(out, count_of(sound.bytes), 2);
    out.insert(out.end(), sound.bytes.begin(), sound.bytes.end());
    for (const std::uint16_t period : sound.periods) {
        put(out, period, 2);
    }
    for (const auto *list : {&sound.theme_music, &sound.second_tune_views, &sound.hit_sounds}) {
        put(out, count_of(*list), 1);
        out.insert(out.end(), list->begin(), list->end());
    }
    return out;
}

bool read_sound(Reader reader, SoundData &sound) {
    sound.base = reader.u16();
    const auto bytes = reader.bytes(reader.u16());
    sound.bytes.assign(bytes.begin(), bytes.end());
    for (std::uint16_t &period : sound.periods) {
        period = reader.u16();
    }
    for (auto *list : {&sound.theme_music, &sound.second_tune_views, &sound.hit_sounds}) {
        const auto entries = reader.bytes(reader.u8());
        list->assign(entries.begin(), entries.end());
    }
    return reader.finished();
}

Bytes write_ceiling(const CeilingFall &ceiling) {
    Bytes out;
    put(out, count_of(ceiling.blocks), 1);
    for (const FallBlock &block : ceiling.blocks) {
        out.insert(out.end(), block.tiles.begin(), block.tiles.end());
        put(out, block.attribute, 1);
    }
    put(out, count_of(ceiling.steps), 1);
    for (const FallStep &step : ceiling.steps) {
        put(out, step.block, 1);
        put(out, step.row, 1);
    }
    return out;
}

bool read_ceiling(Reader reader, CeilingFall &ceiling) {
    ceiling.blocks.resize(reader.u8());
    for (FallBlock &block : ceiling.blocks) {
        const auto tiles = reader.bytes(block.tiles.size());
        std::copy(tiles.begin(), tiles.end(), block.tiles.begin());
        block.attribute = reader.u8();
    }
    ceiling.steps.resize(reader.u8());
    bool valid = true;
    for (FallStep &step : ceiling.steps) {
        step.block = reader.u8();
        step.row = reader.u8();
        valid = valid && step.block < ceiling.blocks.size();
    }
    return valid && reader.finished();
}

Bytes write_demos(const std::vector<Demo> &demos) {
    Bytes out;
    put(out, count_of(demos), 1);
    for (const Demo &demo : demos) {
        out.insert(out.end(), demo.setup.begin(), demo.setup.end());
        put(out, count_of(demo.presses), 2);
        for (const DemoPress &press : demo.presses) {
            put(out, press.buttons, 1);
            put(out, press.frames, 1);
        }
    }
    return out;
}

bool read_demos(Reader reader, std::vector<Demo> &demos) {
    demos.resize(reader.u8());
    for (Demo &demo : demos) {
        const auto setup = reader.bytes(demo.setup.size());
        std::copy(setup.begin(), setup.end(), demo.setup.begin());
        demo.presses.resize(reader.u16());
        for (DemoPress &press : demo.presses) {
            press.buttons = reader.u8();
            press.frames = reader.u8();
        }
    }
    return reader.finished();
}

bool read_interiors(Reader reader, Interiors &interiors) {
    const auto screen = reader.bytes(reader.u16());
    if (!screen.empty() && screen.size() != kStaticScreenBytes) {
        return false;
    }
    interiors.screen.assign(screen.begin(), screen.end());
    const int blocks = reader.u16();
    for (int i = 0; i < blocks && reader.ok(); ++i) {
        Block block;
        block.attribute = reader.u8();
        read_array(reader, block.tiles);
        interiors.blocks.push_back(block);
    }
    const int views = reader.u16();
    for (int i = 0; i < views && reader.ok(); ++i) {
        RoomView view;
        view.character = reader.u8();
        view.dark = reader.u8() != 0;
        view.has_item = reader.u8() != 0;
        view.item = reader.u8();
        view.item_sprite = reader.u8();
        view.occupant_sprite = reader.u8();
        view.greeting = reader.u8();
        view.farewell = reader.u8();
        for (std::uint8_t *value : {&view.flags, &view.target_x, &view.target_y, &view.ladder,
                                    &view.unlocked_item, &view.unlock_message}) {
            *value = reader.u8();
        }
        read_array(reader, view.blocks);
        const int exits = reader.u8();
        for (int e = 0; e < exits && reader.ok(); ++e) {
            Exit exit;
            const std::uint8_t direction = reader.u8();
            if (direction >= kDirections) {
                return false;
            }
            exit.direction = static_cast<Direction>(direction);
            exit.inner = reader.u8() != 0;
            exit.target = reader.u8();
            exit.area = reader.u8();
            exit.column = reader.u8();
            exit.row = reader.u8();
            const std::uint8_t opening = reader.u8();
            if (opening > static_cast<std::uint8_t>(Opening::Pool)) {
                return false;
            }
            exit.opening = static_cast<Opening>(opening);
            view.exits.push_back(exit);
        }
        interiors.views.push_back(std::move(view));
    }
    const int rooms = reader.u16();
    for (int i = 0; i < rooms && reader.ok(); ++i) {
        Room room;
        room.graphics_set = reader.u8();
        room.palette_id = reader.u8();
        room.character = reader.u8();
        room.faces_viewer = reader.u8() != 0;
        interiors.rooms.push_back(room);
    }
    const int doors = reader.u16();
    for (int i = 0; i < doors && reader.ok(); ++i) {
        Door door;
        door.layer = reader.u8();
        door.area = reader.u8();
        door.x = reader.u16();
        door.y = reader.u8();
        door.room = reader.u8();
        door.lock = reader.u8();
        door.flag = reader.u8();
        interiors.doors.push_back(door);
    }
    const int messages = reader.u16();
    for (int i = 0; i < messages && reader.ok(); ++i) {
        std::vector<std::uint8_t> message(reader.u16());
        for (std::uint8_t &byte : message) {
            byte = reader.u8();
        }
        interiors.messages.push_back(std::move(message));
    }
    for (Room &room : interiors.rooms) {
        room.hint = reader.u8();
    }
    const int patches = reader.u8();
    for (int i = 0; i < patches && reader.ok(); ++i) {
        std::array<std::uint8_t, 2> patch{};
        read_array(reader, patch);
        interiors.patches.push_back(patch);
    }
    const int labels = reader.u8();
    for (int i = 0; i < labels && reader.ok(); ++i) {
        Label label;
        label.column = reader.u8();
        label.row = reader.u8();
        label.tiles.resize(reader.u8());
        for (std::uint8_t &tile : label.tiles) {
            tile = reader.u8();
        }
        interiors.labels.push_back(std::move(label));
    }
    interiors.digits.resize(reader.u8());
    for (std::uint8_t &tile : interiors.digits) {
        tile = reader.u8();
    }
    return reader.finished();
}

bool interiors_are_valid(const AssetPack &pack) {
    const Interiors &interiors = pack.interiors;
    const auto has_view = [&interiors](std::uint8_t character) {
        return std::any_of(interiors.views.begin(), interiors.views.end(),
                           [character](const RoomView &v) { return v.character == character; });
    };
    for (const auto &patch : interiors.patches) {
        if (patch[0] >= interiors.blocks.size() || patch[1] >= interiors.blocks.size()) {
            return false;
        }
    }
    for (const auto &pair : pack.story.finale.doors) {
        if (pair[0] >= interiors.blocks.size() || pair[1] >= interiors.blocks.size()) {
            return false;
        }
    }
    for (const RoomView &view : interiors.views) {
        for (const std::uint8_t id : view.blocks) {
            if (id >= interiors.blocks.size()) {
                return false;
            }
        }
        for (const Exit &exit : view.exits) {
            const bool known =
                exit.inner
                    ? has_view(exit.target)
                    : std::any_of(pack.areas.begin(), pack.areas.end(), [&exit](const Area &a) {
                          return a.layer == exit.target && a.index == exit.area;
                      });
            if (!known) {
                return false;
            }
        }
    }
    for (const Room &room : interiors.rooms) {
        const bool palette =
            std::any_of(pack.palettes.begin(), pack.palettes.end(),
                        [&room](const Palette &p) { return p.id == room.palette_id; });
        if (room.graphics_set >= pack.graphics_sets.size() || !palette ||
            !has_view(room.character)) {
            return false;
        }
    }
    return std::all_of(interiors.doors.begin(), interiors.doors.end(),
                       [&interiors](const Door &d) { return d.room < interiors.rooms.size() && d.flag < kDoorFlags;
                       });
}

// Every reference between sections must resolve, so that users of a pack need no further checks.
bool references_are_valid(const AssetPack &pack) {
    const auto palette_exists = [&pack](std::uint8_t id) {
        return std::any_of(pack.palettes.begin(), pack.palettes.end(),
                           [id](const Palette &palette) { return palette.id == id; });
    };
    for (const Theme &theme : pack.themes) {
        if (theme.graphics_set >= pack.graphics_sets.size() ||
            !std::all_of(theme.palette_ids.begin(), theme.palette_ids.end(), palette_exists)) {
            return false;
        }
    }
    for (const Animation &animation : pack.animations) {
        for (const std::uint8_t id : animation.sprites) {
            if (std::none_of(pack.sprites.begin(), pack.sprites.end(),
                             [id](const Sprite &sprite) { return sprite.id == id; })) {
                return false;
            }
        }
    }
    for (const Area &area : pack.areas) {
        for (const Screen &screen : area.screens) {
            if (screen.theme >= pack.themes.size()) {
                return false;
            }
            const std::size_t blocks = pack.themes[screen.theme].blocks.size();
            if (!std::all_of(screen.blocks.begin(), screen.blocks.end(),
                             [blocks](std::uint8_t id) { return id < blocks; })) {
                return false;
            }
        }
    }
    return true;
}

bool read_graphics(Reader reader, std::vector<GraphicsSet> &sets) {
    const int set_count = reader.u16();
    for (int s = 0; s < set_count && reader.ok(); ++s) {
        GraphicsSet set;
        const int patch_count = reader.u16();
        for (int p = 0; p < patch_count && reader.ok(); ++p) {
            TilePatch patch;
            patch.first_tile = reader.u16();
            const int tile_count = reader.u16();
            if (patch.first_tile + tile_count > kTileCount) {
                return false;
            }
            for (int t = 0; t < tile_count && reader.ok(); ++t) {
                const auto pixels = reader.bytes(kTilePixels);
                if (!std::all_of(pixels.begin(), pixels.end(),
                                 [](std::uint8_t v) { return v < kColorValues; })) {
                    return false;
                }
                Tile tile{};
                std::copy(pixels.begin(), pixels.end(), tile.begin());
                patch.tiles.push_back(tile);
            }
            set.patches.push_back(std::move(patch));
        }
        sets.push_back(std::move(set));
    }
    return reader.finished();
}

bool read_palettes(Reader reader, std::vector<Palette> &palettes) {
    const int count = reader.u16();
    for (int i = 0; i < count && reader.ok(); ++i) {
        Palette palette;
        palette.id = reader.u8();
        const int size = reader.u8();
        const auto colors = reader.bytes(static_cast<std::size_t>(size));
        if ((size != 16 && size != 32) ||
            !std::all_of(colors.begin(), colors.end(),
                         [](std::uint8_t c) { return c < kMasterColors; })) {
            return false;
        }
        palette.colors.assign(colors.begin(), colors.end());
        palettes.push_back(std::move(palette));
    }
    return reader.finished();
}

LoadResult reject(std::string message) {
    return {std::nullopt, std::move(message)};
}

} // namespace

std::vector<std::uint8_t> serialize(const AssetPack &pack) {
    const std::array<std::pair<std::string_view, Bytes>, 12> sections{{
        {kGraphicsTag, write_graphics(pack.graphics_sets)},
        {kPaletteTag, write_palettes(pack.palettes)},
        {kThemeTag, write_themes(pack.themes)},
        {kAreaTag, write_areas(pack.areas)},
        {kSpriteTag, write_sprites(pack.sprites, pack.animations, pack)},
        {kRoomTag, write_interiors(pack.interiors)},
        {kPictureTag, write_pictures(pack.pictures)},
        {kPauseTag, write_pause(pack.pause)},
        {kStoryTag, write_story(pack.story)},
        {kSoundTag, write_sound(pack.sound)},
        {kCeilingTag, write_ceiling(pack.ceiling)},
        {kDemoTag, write_demos(pack.demos)},
    }};
    Bytes out;
    put_text(out, kMagic);
    put(out, kFormatVersion, 4);
    out.insert(out.end(), pack.source_hash.begin(), pack.source_hash.end());
    put(out, static_cast<std::uint32_t>(sections.size()), 4);
    std::size_t offset = out.size() + sections.size() * 12;
    for (const auto &[tag, body] : sections) {
        put_text(out, tag);
        put(out, static_cast<std::uint32_t>(offset), 4);
        put(out, static_cast<std::uint32_t>(body.size()), 4);
        offset += body.size();
    }
    for (const auto &section : sections) {
        out.insert(out.end(), section.second.begin(), section.second.end());
    }
    return out;
}

LoadResult deserialize(std::span<const std::uint8_t> data) {
    Reader header(data);
    if (!header.text_is(kMagic)) {
        return reject("not a GoonDocks asset pack");
    }
    if (header.number(4) != kFormatVersion) {
        return reject("unsupported asset pack version: run the importer again");
    }
    AssetPack pack;
    const auto hash = header.bytes(pack.source_hash.size());
    std::copy(hash.begin(), hash.end(), pack.source_hash.begin());

    bool has_graphics = false;
    bool has_palettes = false;
    bool has_themes = false;
    bool has_areas = false;
    bool has_sprites = false;
    bool has_interiors = false;
    bool has_pictures = false;
    bool has_pause = false;
    bool has_story = false;
    bool has_sound = false;
    bool has_ceiling = false;
    bool has_demos = false;
    std::optional<Reader> picture_body;
    const std::uint32_t section_count = header.number(4);
    for (std::uint32_t i = 0; i < section_count && header.ok(); ++i) {
        const auto tag = header.bytes(4);
        const std::size_t offset = header.number(4);
        const std::size_t size = header.number(4);
        if (!header.ok() || offset > data.size() || size > data.size() - offset) {
            return reject("corrupted asset pack");
        }
        const std::string_view name(reinterpret_cast<const char *>(tag.data()), tag.size());
        const Reader body(data.subspan(offset, size));
        if (name == kGraphicsTag && !has_graphics) {
            has_graphics = read_graphics(body, pack.graphics_sets);
        } else if (name == kPaletteTag && !has_palettes) {
            has_palettes = read_palettes(body, pack.palettes);
        } else if (name == kThemeTag && !has_themes) {
            has_themes = read_themes(body, pack.themes);
        } else if (name == kAreaTag && !has_areas) {
            has_areas = read_areas(body, pack.areas);
        } else if (name == kSpriteTag && !has_sprites) {
            has_sprites = read_sprites(body, pack.sprites, pack.animations, pack);
        } else if (name == kRoomTag && !has_interiors) {
            has_interiors = read_interiors(body, pack.interiors);
        } else if (name == kPictureTag && !picture_body) {
            picture_body = body; // After the graphics sets it refers to are known.
        } else if (name == kPauseTag && !has_pause) {
            has_pause = read_pause(body, pack.pause);
        } else if (name == kStoryTag && !has_story) {
            has_story = read_story(body, pack.story);
        } else if (name == kDemoTag && !has_demos) {
            has_demos = read_demos(body, pack.demos);
        } else if (name == kCeilingTag && !has_ceiling) {
            has_ceiling = read_ceiling(body, pack.ceiling);
        } else if (name == kSoundTag && !has_sound) {
            has_sound = read_sound(body, pack.sound);
        }
    }
    has_pictures = has_graphics && picture_body && read_pictures(*picture_body, pack, pack.pictures);
    if (!header.ok() || !has_pictures || !has_graphics || !has_palettes || !has_themes || !has_areas ||
        !has_sprites || !has_interiors || !has_pause || !has_story || !has_sound || !has_ceiling || !has_demos || !references_are_valid(pack) ||
        !interiors_are_valid(pack)) {
        return reject("corrupted asset pack");
    }
    return {std::move(pack), {}};
}

} // namespace gd::assets
