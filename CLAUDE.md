# CLAUDE.md

## Project Overview

QJoysticks is a small Qt 6 library (C++17, MIT) that reads joysticks and gamepads and reports
them as axes, buttons and POVs, to C++ and to QML. Real devices are read through SDL3, which is
embedded statically. Other projects consume it two ways: as a prebuilt shared SDK built by the
tag workflow, and as a static library inside a host build (`add_subdirectory` / `FetchContent`).
Serial Studio is one such host.

```
src/QJoysticks.h/.cpp               the public class: device list, blacklist, QML getters
src/QJoysticks/JoysticksCommon.h    the device and event structs, the export macro
src/QJoysticks/JoystickBackend.*    the backend interface and the conversions every backend shares
src/QJoysticks/SDL_Joysticks.*      the SDL3 backend (the only library file that includes SDL)
src/QJoysticks/ScriptedJoysticks.*  a backend driven from code, for tests here and in hosts
src/QJoysticks/VirtualJoystick.*    optional keyboard joystick (needs Qt Gui)
tests/tst_qjoysticks.cpp            Qt Test suite on the scripted backend, run by ctest
tests/tst_sdl_joysticks.cpp         Qt Test suite on the SDL backend and SDL's virtual joysticks
examples/JoystickList/              QML example
REUSE.toml, LICENSES/               licensing of every file (REUSE), checked in CI
.claude/settings.json, hooks/       permission rules and hooks that back the rules below
```

## Behavioral Rules

- **Read before writing.** Never edit a file you haven't read this session. The whole library
  is under 1,500 lines: read the class you are changing in full.
- **Never build.** Do not invoke `cmake`, `ninja`, `make` or a compiler; the maintainer builds.
  `clang-format` and `reuse lint` are not builds and are yours to run, and so is `ctest`
  against a build directory that already exists. Say plainly when a change has not been
  compiled. Enforced: the deny rules in `.claude/settings.json`.
- **Never touch, revert or restore a file outside your own edits.** A working-tree file you
  did not edit this session is the maintainer's work in progress: no `git checkout`,
  `restore`, `reset`, `stash` or `clean`, and no "cleaning it up". In the way? Quote the path
  in chat and ask. Enforced: hook `protect-dirty-files.py`, which asks before the first edit
  of a file that was already modified when the session began.
- **Edit, don't rewrite.** Targeted edits; a full rewrite only when asked.
- **Commit only when asked in that message**, on `master`, no branches and no worktrees.
  One commit per change, code and tests together, `git add` only the paths you changed, never
  `-a`. Never push unasked.
- **Stay in your lane.** Name an adjacent fix in chat instead of slipping it into the diff.
- **Close with the outcome.** When you stop, say what changed, which invariant below the diff
  most risks breaking and the evidence that it holds, and what was not verified. No replay of
  the steps.
- **Plain register.** No praise, no softened findings; mark a claim checked or unchecked.
- **No new documentation files** unless asked.

## Invariants — What Breaks Silently

- **The public API is consumed by projects that are not in this repository.** Do not rename or
  remove a public signal, slot, struct field or `Q_INVOKABLE`. Adding is fine. `getInstance()`
  stays, with its 1.x behaviour (shared object, blacklist in `QSettings`).
- **SDL stays behind one file.** In the library, only `SDL_Joysticks.cpp` includes SDL. No
  public header may include an SDL header: hosts and the shared SDK compile without SDL on the
  include path. The one file outside the library that includes SDL is
  `tests/tst_sdl_joysticks.cpp`, which plugs in SDL's virtual joysticks.
- **Start joysticks only.** `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` and the matching
  `SDL_QuitSubSystem`. Never `SDL_Init` with audio or video, and never `SDL_Quit`: hosts build
  SDL without those subsystems and may use SDL themselves.
- **A failed start is not fatal.** The backend reports `available() == false`; the library
  never ends or aborts the host application.
- **A device pointer is valid until `countChanged()` for its removal.** A backend removes the
  device from its map, emits `countChanged()`, then deletes it. `QJoysticks` compares event
  pointers against its list before using them and never dereferences an unknown one.
- **IDs are list positions and move; instance IDs do not.** Anything that must follow a device
  across a hot-plug uses the instance ID or the GUID.
- **Every index from outside is checked.** A device can report an axis, button or POV number
  it did not declare. Getters and event handlers return a neutral value; nothing asserts.
- **A centered POV is -1.** 0 is "up".
- **No `QSettings` unless the host asks** (`setBlacklistPersistent(true)`); a host owns its
  own settings.
- **One thread.** Everything runs on the thread that owns the `QJoysticks` object. No mutexes,
  no worker threads.

## Code Style

`.clang-format` is the contract (pinned to clang-format 23.1.0, checked in CI); run it on the
files you touch. The hook `format-on-save.py` reports a file it would change right after the
edit; it never rewrites one.

- 100 columns, 2-space indent, LF, pointer and reference bind to the type (`int* p`).
- No braces on single-statement bodies; a blank line after a brace-free body. Guard clauses
  over nesting; functions under 80 lines.
- Headers: `#pragma once`, then `Q_OBJECT` → `Q_PROPERTY` → `signals:` → constructors →
  `public:` → `public slots:` → `private slots:` → `private:` helpers → `private:` members,
  shortest line first within a group of declarations. `[[nodiscard]]` on every non-void return.
  Never `Q_INVOKABLE void` (use a slot). No in-header member initialisers in a `QObject`
  class: the constructor's init list only. Plain structs may initialise in place.
- `Q_EMIT`, lowercase `signals:` / `slots:`, pointer-to-member `connect`. Never `SIGNAL()` /
  `SLOT()`.
- Comments: one `/** @brief ... */` per function that says why, not what. No comments inside a
  function body, no end-of-line narration. `//---` banners go between functions.
- Naming: `CamelCase` types, `camelCase` functions, `m_` members, `k` constants. A file-local
  function or constant is `static`; a file-local type goes in an anonymous namespace.
- CMake: 2-space indent, 100 columns, the closing parenthesis of a multi-line call on its own
  line. Comments live in the `#---` banner above a block, under a short label naming the
  variable or branch they explain; nothing is commented inside an `if`, a `foreach` or an
  argument list. Check with `grep -nE '^[[:space:]]+#' CMakeLists.txt`.

## Licensing

The repository is REUSE-compliant and CI runs `reuse lint`.

- Every C++, QML, CMake and script file starts with the copyright line and the SPDX license
  tag for MIT, as the existing files do.
- A file that cannot carry a header (an image, JSON, a dotfile) is listed in `REUSE.toml`.
  A new file of that kind needs a new entry or the lint fails.
- Nothing third-party is vendored. SDL3 is fetched by the build. Code copied in from anywhere
  else needs its own license text under `LICENSES/` and an entry in `REUSE.toml`, and is
  named in chat before it lands.

## Tests

Two suites run under `ctest`, and neither needs hardware.

- `tests/tst_qjoysticks.cpp` drives `QJoysticks` through `ScriptedJoysticks`. One case starts
  the real SDL backend with nothing attached and skips itself where SDL cannot start.
- `tests/tst_sdl_joysticks.cpp` drives the SDL backend with SDL's virtual joystick driver:
  hot-plug, the raw and the gamepad layout, rumble. It is built only with `QJOYSTICKS_SDL`,
  from the library's sources next to one SDL3 and not linked to the library, because a shared
  QJoysticks hides its SDL. It skips itself where SDL cannot start.

The rules for both:

- A behaviour change comes with a test in the same commit.
- Test what a host can observe (signals, getters), not private state.
- Nothing in a suite may need a joystick or a display, or touch the user's settings: a case
  that needs `QSettings` points it at a temporary directory first.
- A case that calls `getInstance()` is the last one of its suite: that object lives until the
  process ends, and on SDL it would drain the event queue under the cases after it.
- An SDL case finds its device by instance ID and reads only that device's events: the
  machine that runs the suite may have joysticks of its own.
- Behaviour that only hardware can show (a real controller's mapping and axis order, a
  driver's hot-plug quirks) is named in chat as unverified, with the device it needs.

## Build Options

| Option | Standalone | As a subproject | Meaning |
|--------|-----------|-----------------|---------|
| `QJOYSTICKS_BUILD_SHARED` | ON | OFF | Shared or static library |
| `QJOYSTICKS_SDL` | ON | ON | Build the SDL3 backend |
| `QJOYSTICKS_FETCH_SDL` | ON | ON | Fetch SDL3 at `QJOYSTICKS_SDL_TAG` and embed it; OFF uses `find_package` |
| `QJOYSTICKS_VIRTUAL_JOYSTICK` | ON | OFF | Keyboard joystick; adds Qt Gui |
| `QJOYSTICKS_BUILD_TESTS` | ON | OFF | Build `tst_qjoysticks` and, with SDL, `tst_sdl_joysticks` |
| `QJOYSTICKS_BUILD_EXAMPLES` | OFF | OFF | Build the QML example |

A host that already defines an `SDL3::SDL3` target is given that target and nothing is fetched.
The fetched SDL3 is built without audio, video, GPU, render, camera, sensor, dialog and tray. Bumping
`QJOYSTICKS_SDL_TAG` also means bumping `SDL3_TAG` in the tag workflow.
