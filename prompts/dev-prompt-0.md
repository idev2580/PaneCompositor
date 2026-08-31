# Development Prompt 0: Basic wlroots compositor

## User request

Implement PaneCompositor, beginning with the most basic usable compositor described by `Readme.md`. Use C++ for the compositor implementation, wlroots and related C libraries through their C APIs, and CMake where practical. The architecture should anticipate exposing compositor operations to external shell processes over D-Bus.

## What to implement

- A minimal native Wayland compositor executable written in C++ and built on
  the wlroots C API.
- CMake-based configuration and build files.
- Backend and renderer initialization suitable for nested and direct sessions.
- Output discovery, frame rendering, and output cleanup.
- Basic pointer and keyboard input through a wlroots seat.
- XDG shell support for mapping, displaying, focusing, moving, and resizing ordinary application windows.
- A modular source layout with compositor concerns split into readable components.
- Each compositor object must have a clear responsibility and be split into its own
  header/source pair. In particular, the server, output, view, cursor, and keyboard
  objects must not be collapsed into one implementation file.
- All compositor-specific build files, headers, and sources must live under the
  `compositor/` directory. There must be no root-level `src/` directory and no
  root-level `CMakeLists.txt`; `compositor/CMakeLists.txt` is the standalone
  CMake entry point.
- Use C++ ownership and RAII for compositor objects and Wayland listeners where
  appropriate; do not merely rename C source files to `.cpp`.
- A documented build/run workflow.
- An architectural seam for a future D-Bus service; the first milestone need not implement every D-Bus method listed in the README.

## Implementation plan

1. Use the installed openSUSE packages and target the installed wlroots 0.20 API;
   do not build wlroots from source.
2. Define C++ classes for the server, outputs, input/seat, and XDG views under
   `compositor/`, including a standalone CMake project in that directory.
3. Add CMake configuration that discovers dependencies with `pkg-config` and generates any required Wayland protocol code.
4. Implement compositor lifecycle and signal-safe startup/shutdown.
5. Implement outputs and basic scene-based rendering.
6. Implement keyboard/pointer input, focus, and interactive move/resize behavior.
7. Implement XDG toplevel creation, mapping, unmapping, and destruction.
8. Add concise build and nested-run instructions.
9. Configure, build, and run available static/smoke checks.

## Constraints and decisions pending approval

- Per `AGENTS.md`, no files outside `prompts/` will be changed until the user approves the proposed implementation changes.
- The user approved implementation changes outside `prompts/` and explicitly
  requested clear separation of each object.
- The user subsequently corrected the implementation requirements: replace the
  initial C implementation with C++, keep only library calls as C APIs, remove
  the root `src/` tree, and place the implementation under `compositor/`.
- The user further clarified that the root `CMakeLists.txt` must also be removed;
  all compositor build configuration belongs inside `compositor/`.
- Prefer wlroots' scene graph and xdg-shell helpers rather than reimplementing rendering or protocol machinery.
- Evaluate established D-Bus libraries for the later control surface and ask the user before adding one.
