// Encodes and decodes the passwords recorded from the original, one per line on standard input:
//   EQUIPMENT TOOLS ITEMS RESCUED LOCATOR KEYS AMMO1 AMMO2 FIRE HOLDERS BOMBS SEED SYMBOL*17
// (the fields are the original's variables, the symbols its buffer), and reports the differences.
// Used by tools/analysis/compare_passwords.py.
//
//   gd_password ASSET_PACK
#include "game/password.hpp"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: gd_password ASSET_PACK\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(file), {});
    const gd::assets::LoadResult loaded = gd::assets::deserialize(data);
    if (!loaded.pack) {
        std::fprintf(stderr, "%s: %s\n", argv[1], loaded.error.c_str());
        return 2;
    }
    const auto &marks = loaded.pack->story.password_marks;
    int compared = 0;
    int different = 0;
    int f[12];
    while (std::cin >> f[0] >> f[1] >> f[2] >> f[3] >> f[4] >> f[5] >> f[6] >> f[7] >> f[8] >>
           f[9] >> f[10] >> f[11]) {
        gd::game::PasswordLine expected{};
        for (std::uint8_t &symbol : expected) {
            int value = 0;
            std::cin >> value;
            symbol = static_cast<std::uint8_t>(value);
        }
        gd::game::Inventory had;
        had.equipment = static_cast<std::uint8_t>(f[0]);
        had.tools = static_cast<std::uint8_t>(f[1]);
        had.has_slingshot = (f[2] & 2) != 0;
        had.has_boomerang = (f[2] & 4) != 0;
        had.rescued = static_cast<std::uint8_t>(f[3]);
        had.locator = static_cast<std::uint8_t>(f[4]);
        had.max_keys = f[5];
        had.max_ammo_1 = f[6];
        had.max_ammo_2 = f[7];
        had.fire_boxes = static_cast<std::uint8_t>(f[8]);
        had.key_holders = static_cast<std::uint8_t>(f[9]);
        had.bomb_boxes = static_cast<std::uint8_t>(f[10]);
        const gd::game::Password password =
            gd::game::encode_password(had, marks, static_cast<std::uint8_t>(f[11]));
        const auto read = gd::game::decode_password(password, marks);
        ++compared;
        const bool same = gd::game::password_line(password) == expected && read &&
                          read->equipment == had.equipment && read->tools == had.tools &&
                          read->rescued == had.rescued && read->locator == had.locator &&
                          read->max_keys == had.max_keys && read->max_ammo_1 == had.max_ammo_1 &&
                          read->max_ammo_2 == had.max_ammo_2 &&
                          read->fire_boxes == had.fire_boxes &&
                          read->key_holders == had.key_holders &&
                          read->bomb_boxes == had.bomb_boxes;
        if (!same) {
            ++different;
            std::printf("case %d differs:", compared);
            for (const std::uint8_t symbol : gd::game::password_line(password)) {
                std::printf(" %02x", symbol);
            }
            std::printf(" instead of");
            for (const std::uint8_t symbol : expected) {
                std::printf(" %02x", symbol);
            }
            std::printf("\n");
        }
    }
    std::printf("%d passwords compared, %d differ\n", compared, different);
    return different == 0 && compared > 0 ? 0 : 1;
}
