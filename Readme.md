# PaneCompositor

A simple, lightweight, configuratble and automatable compositor + shell project based on GTK + wlroots.

## Responsibility split for each project

- Shell: Interaction UI
- Compositor: Executor
- Settings-application: Policy changing tool
- Settings-daemon: Policy provider
- (DELAYED)Extension manager: DBus API proxy for external app/extensions. Must check permissions via settings daemon

## Core feature of compositor

For shell and scripting, the compositor should contain below features and expose these features to DBus.

- Screen rotation
- Window control
    - Minimize / Restore
    - Maximize
    - Move
    - Size control
    - Window Snap
    - Focus
- Window space control
    - Minimize / Restore
- Workspace control
    - Swap to other workspace

### Window space?

Kind of generalized concept of "App pair" in iPadOS.

By grouping some windows as one app, minimize/restore them at once.


