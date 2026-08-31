# Development Prompt 1: GTK shell and compositor-managed startup

## User request

Implement the PaneCompositor Shell in GTK. Use C++ and declarative UI code as
much as practical. The Shell must provide an always-visible TopBar comparable
to the KDE taskbar, a LauncherPanel on the left, and a ControlPanel on the
right. Buttons in the TopBar toggle the two side panels. PaneCompositor must
start the Shell automatically as soon as the compositor is ready.

## What to implement

- A standalone Shell project under `shell/`, with its own CMake entry point.
- GTK 4 C++ application code with object responsibilities split into separate
  classes and source files.
- Declarative UI resources for the TopBar, LauncherPanel, and ControlPanel.
- An always-visible TopBar anchored to the top edge of every configured shell
  surface.
- A left-edge LauncherPanel and right-edge ControlPanel, initially hidden and
  toggled from TopBar buttons.
- Basic launcher content populated from installed desktop applications.
- Basic control content suitable for later settings-daemon integration.
- Layer Shell protocol support in PaneCompositor so the Shell can request
  anchored desktop-shell surfaces.
- A compositor-owned Shell process that starts after the Wayland socket and
  backend are ready, inherits the compositor's `WAYLAND_DISPLAY`, and is
  stopped/reaped with the compositor.
- Updated build and run documentation.

## Implementation plan

1. Inspect the existing UI prototype and installed GTK-related dependencies.
2. Select established C++ GTK and Wayland layer-shell libraries, subject to
   user approval as required by `AGENTS.md`.
3. Define Shell classes for application lifetime, TopBar, LauncherPanel, and
   ControlPanel, with GtkBuilder or Blueprint resources for declarative layout.
4. Add the compositor's `wlr_layer_shell_v1` protocol global.
5. Add a small C++ Shell process manager to the compositor and launch it only
   after the Wayland environment is ready.
6. Build both projects with strict warnings and exercise available headless or
   static checks.
7. Document dependencies, build order, environment overrides, and runtime
   behavior.

## Constraints and decisions

- The user approved implementation changes after this prompt was created.
- Use the installed `gtkmm4`, `gtk4-layer-shell`, and `blueprint-compiler`
  packages; do not build wlroots or these dependencies from source.
- Do not put Shell sources or build files at the repository root; use `shell/`.
- Keep the compositor and Shell as separate object-oriented C++ projects.

## Implemented result

- Added the standalone CMake-based `shell/` project with separate C++ objects
  and Blueprint/GResource UI files.
- Added a top layer TopBar, overlay LauncherPanel and ControlPanel, application
  search/launch, styling, clock, and mutually exclusive panel toggling.
- Added compositor layer-shell support, ordered scene trees, layer-surface
  focus/lifetime handling, and compositor-managed Shell process startup.
- Verified strict-warning compilation, Blueprint lint, and automatic Shell
  startup/layer-surface creation in a headless wlroots session.
