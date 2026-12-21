# GoonDocks

Native C++20 / SDL3 reimplementation of The Goonies II (NES, USA). The user supplies their own ROM.

## Read first
`docs/private/STATUS.md` (where we are, next steps), then as needed: `docs/public/ARCHITECTURE.md`,
`docs/public/ROADMAP.md`, `docs/public/DECISIONS.md`, `docs/private/ROM_NOTES.md` (addresses and
formats), `docs/public/TESTING.md` (tests and emulator tooling).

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
- Never leave `<WORKSPACE>` (the folder that contains this repository, its ROM and its tools):
  do not read, write, run or install anything outside it without asking the user first. An
  authorization covers only the operation asked about, unless the user explicitly makes it
  permanent. Inside it, structure anything needed for the project (scratch files in `local/`).
  Copying folders or files into it from outside needs the user's authorization for each operation.
  Standing exception, granted by the user: `<CLAUDE_HOME>` (Claude Code's own memory and settings).
  Permanent authorization (2026-12-21): to run, not modify or install, the tools already installed
  outside it (`<TOOLS_DIR>`: llvm-mingw, SDL3; Python; WSL, distribution `<WSL_DISTRO>`; Mesen)
  and to read where they are. The user is happy to be asked: when something outside is needed,
  just ask.
- Documents: `docs/public/` holds what may be published; `docs/private/` (ignored by git) holds
  everything that must not be: working status, notes derived from the ROM, personal data. A new
  document goes to one of the two. Tracked files, this one included, carry no personal data
  (names, e-mail addresses, absolute paths): use placeholders such as `<WORKSPACE>`.

## Commands (Windows; `local` preset lives in the ignored CMakeUserPresets.json)
    cmake --preset local
    cmake --build --preset local
    ctest --preset local
Linux, via WSL: same with `linux-debug`, run inside `wsl -d <WSL_DISTRO>`.
