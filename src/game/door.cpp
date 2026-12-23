#include "game/door.hpp"

#include <array>

namespace gd::game {
namespace {

// Frames from the start of the movement, and the block of the theme shown from then on (7:E72A and
// 7:E734; the list for coming out ends with a 0 where the original shows the closed door too).
struct Step {
    int frame;
    int block;
};
constexpr std::array<Step, 4> kGoingIn{{{2, 2}, {6, 3}, {30, 2}, {34, 1}}};
constexpr std::array<Step, 4> kComingOut{{{2, 2}, {6, 3}, {30, 2}, {34, 1}}};

// Going in: the player is gone as the door swings back; the screen goes dark once the sound has
// ended, and the room is there a few frames later. Coming out: the area is loaded in the dark
// first, and the player is back when the door has closed. Measured on the original.
constexpr int kHiddenFrom = 30;
constexpr int kDarkFrom = 72;
constexpr int kRoomShown = 81;
constexpr int kAreaShown = 25;
constexpr int kAreaPlayed = 68;

} // namespace

DoorView door_view(const DoorScene &scene) {
    DoorView view;
    const int moving = scene.out ? scene.frame - kAreaShown : scene.frame;
    for (const Step &step : scene.out ? kComingOut : kGoingIn) {
        if (moving >= step.frame) {
            view.block = step.block;
        }
    }
    view.sound = moving == 0;
    view.blank = scene.out ? scene.frame < kAreaShown : scene.frame >= kDarkFrom;
    view.player = !scene.out && scene.frame < kHiddenFrom;
    view.done = scene.frame >= (scene.out ? kAreaPlayed : kRoomShown);
    return view;
}

} // namespace gd::game
