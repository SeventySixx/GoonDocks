#pragma once

#include <cstdint>
#include <vector>

// What the game asks the sound driver for, by the original's numbers.
namespace gd::game {

enum class Sound : std::uint8_t {
    Typing = 0x03,
    MenuMove = 0x04,
    Cursor = 0x05,
    CannotUse = 0x06,
    Swing = 0x07,       // Of HIT,
    HammerSwing = 0x08, // and with the hammer.
    Struck = 0x0A,      // Somebody is hit.
    ToolUsed = 0x0B,
    Found = 0x0C,
    Cheer = 0x0D,
    Healed = 0x0E,
    Unlocked = 0x0F,
    ExtraLife = 0x12,
    Annie = 0x15,
    Jump = 0x16, // And a swimming stroke.
    Yoyo = 0x17,
    Slingshot = 0x19,
    Spear = 0x1A,
    Boomerang = 0x1C, // Again and again while it flies.
    Shot = 0x1D,      // Of an enemy,
    Bullet = 0x1E,
    Hurt = 0x1F,
    Stolen = 0x22,
    KnockedDown = 0x23,
    Bounced = 0x24, // Off the helmet.
    Column = 0x25,  // One of the falling ceilings.
    Drip = 0x26,
    Burst = 0x27,
    Tongue = 0x28,
    Explosion = 0x29, // Of an enemy's bomb.
    DoorIn = 0x2C,
    DoorOut = 0x2B,
    Taken = 0x2D,
    Keys = 0x2F,
    Energy = 0x30,
    Fire = 0x31,
    Flame = 0x32,
    Bomb = 0x33,
    Dive = 0x35,
    LowEnergy = 0x36,
    Death = 0x37,
    TitleStory = 0x3A,
    Start = 0x3B,
    PasswordScreen = 0x44,
    Intro = 0x53,
    GameOver = 0x59,
    Finale = 0x5C,
    Pause = 0x5F,
    Silence = 0x60,
};

struct Request {
    std::uint8_t id = 0;
    // Held back until the effects have ended, as the original waits for a door to be heard.
    bool later = false;

    friend bool operator==(const Request &, const Request &) = default;
};

// The requests of a frame, in order.
struct Sounds {
    std::vector<Request> requests{};

    void play(std::uint8_t id) { requests.push_back({id, false}); }
    void play(Sound sound) { play(static_cast<std::uint8_t>(sound)); }
    void play_later(std::uint8_t id) { requests.push_back({id, true}); }
    void play_later(Sound sound) { play_later(static_cast<std::uint8_t>(sound)); }
    void take(Sounds &other) {
        requests.insert(requests.end(), other.requests.begin(), other.requests.end());
        other.requests.clear();
    }

    friend bool operator==(const Sounds &, const Sounds &) = default;
};

} // namespace gd::game
