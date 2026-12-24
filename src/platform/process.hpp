#pragma once

#include <SDL3/SDL.h>

#ifndef SDL_PLATFORM_WINDOWS
#include <unistd.h>
#endif

#include <string>
#include <vector>

namespace gd {

// Goes on as another of GoonDocks' programs, for a caller that ends at once when this returns
// true. Elsewhere than on Windows the program takes this one's place, and then nothing returns:
// an AppImage stays mounted only as long as the process that began in it.
[[nodiscard]] inline bool continue_as(const std::vector<std::string> &command) {
    std::vector<char *> arguments;
    for (const std::string &argument : command) {
        arguments.push_back(const_cast<char *>(argument.c_str())); // Neither call writes to them.
    }
    arguments.push_back(nullptr);
#ifdef SDL_PLATFORM_WINDOWS
    SDL_Process *process = SDL_CreateProcess(arguments.data(), false);
    SDL_DestroyProcess(process); // It runs on; only our handle goes.
    return process != nullptr;
#else
    execv(arguments.front(), arguments.data());
    SDL_SetError("cannot run %s", arguments.front());
    return false;
#endif
}

} // namespace gd
