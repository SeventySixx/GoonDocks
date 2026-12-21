# GoonDocks

Native C++20 / SDL3 reimplementation of The Goonies II (NES, USA). The user supplies their own ROM.

## Read first
`docs/STATUS.md` (where we are, next steps), then as needed: `docs/ARCHITECTURE.md`,
`docs/ROADMAP.md`, `docs/DECISIONS.md`, `docs/ROM_NOTES.md` (addresses and formats), `docs/TESTING.md` (tests and emulator tooling).

## Rules
- Talk to the user in Italian. Code, comments and documentation in English.
- Never commit ROMs or anything derived from them: assets, disassembly, traces, screenshots.
  They belong in `local/` (ignored). The ROM is in `../resources/`, outside the repository.
- No static recompilation and no 6502 emulation in the shipped program. Disassembly and emulation
  are development-time analysis only.
- Behaviour lives in C++; data tables are imported from the ROM.
- `game` code must not depend on SDL. Module dependencies are one-way (see ARCHITECTURE).
- Discuss irreversible architectural decisions before taking them, then record them in DECISIONS.
- Verify before calling something done; mark assumptions as unverified.
- Ask before installing tools. Document every tool or trick you create (TESTING.md).
- No features beyond what was asked.
- Never leave `<WORKSPACE>` (read, write, run or install anything outside it):
  ask the user first. An authorization covers only the operation asked about, unless the user
  explicitly makes it permanent. Inside that folder, structure anything needed for the project
  (scratch files in `GoonDocks\local\`). Copying folders or files into it from outside needs the
  user's authorization for each operation. Standing exception, granted by the user:
  `<CLAUDE_HOME>` (Claude Code's own memory and settings).
  Permanent authorization (2026-12-21): to run, not modify or install, the tools already installed
  outside it: `<TOOLS_DIR>` (llvm-mingw, SDL3), Python, WSL (`<WSL_DISTRO>`) and Mesen, and to read
  where they are.
  The user is happy to be asked: when something outside is needed, just ask.

## Commands (Windows; `local` preset lives in the ignored CMakeUserPresets.json)
    cmake --preset local
    cmake --build --preset local
    ctest --preset local
Linux, via WSL: same with `linux-debug`, run inside `wsl -d <WSL_DISTRO>`.
