# rewindfx

The parts of a "hold to rewind" that know nothing of a game, in a folder of its own. MIT licence.
C++20, no dependencies.

| Part | File | What it does |
|---|---|---|
| History | `include/rewindfx/history.hpp` (header only) | Keeps the last N states of a game and gives them back, several frames at a step. |
| Tape | `include/rewindfx/tape.hpp`, `src/tape.cpp` | Keeps the last N frames of sound and plays them backwards, faster, wavering, over hiss. |
| Picture | retrofx's `vhs` effect (`../retrofx/shaders/vhs_rewind.hlsl`) | The picture of a video tape wound back. Needs SDL 3.4; see below. |

## Using it
    add_subdirectory(rewindfx)
    target_link_libraries(game PRIVATE rewindfx)

    // Ten seconds at 60 frames a second, gone back at twice the speed. Same figures for both.
    rewindfx::History<GameState> history{600, 2};
    rewindfx::Tape tape{600, 2};

    // Each frame:
    if (rewind_held && in_play) {
        if (auto earlier = history.back()) {
            state = std::move(*earlier);
        }                                    // With size() now 0 the oldest is reached: go on by
                                             // playing, or hold still, as the game likes.
        queue_audio(tape.rewind());          // Instead of the game's sound.
    } else {
        step(state);
        history.record(state);
        tape.record(samples_of_this_frame);  // Mono float.
        queue_audio(samples_of_this_frame);
    }

    // Each frame drawn, while rewinding, after any screen filters (retrofx::Filters):
    const float parameters[]{seconds_since_it_began, 1.0F /* strength */, 240.0F /* lines */};
    picture = filters.apply_effect("vhs", picture, shown_width, shown_height, parameters);

## What the game has to see to
- **The state must be whole and copyable**: everything a frame depends on, random numbers and
  timers included, with no pointers into things that change. This is the real work; a game with
  quick saves has it already.
- Do not record paused or loading frames, to the history or the tape.
- When the rewind ends, start the sound engine again from the state reached (music included): it
  is not part of the history. Keep the tape, or a second rewind has no sound.
- Clear both on loading a save, starting a new game or returning to a title.
- Memory: a few kilobytes of state and about 3 KB of sound (at 48 kHz) a frame.
- Without SDL's GPU renderer the picture has no effect; sound and history work the same.
- The tape's loudness, hiss and wavering are in `rewindfx::Tape::Sound`.

## In GoonDocks
A worked example: `src/app/rewind.cpp` (what is recorded), `src/app/audio_output.cpp` (the tape),
`src/render/renderer.cpp` (the picture), `src/app/main.cpp` (the key, held).
