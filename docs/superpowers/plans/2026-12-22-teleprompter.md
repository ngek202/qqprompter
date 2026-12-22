# Teleprompter Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Read scrolling text near the webcam in a draggable strip that can cover Omarchy's QuickShell bar.

**Architecture:** A single Qt Quick window switches between editing and reading. A C++ backend owns playback and a local draft; an independent layer-window controller owns Wayland placement, drag, and keyboard mode.

**Tech Stack:** C++, Qt 6 Quick and Qt Test, CMake, LayerShellQt, Wayland/Hyprland.

**Spec:** [Teleprompter design](../specs/2026-12-22-teleprompter-design.md)

## Global Constraints

- Use an overlay layer, exclusive zone `-1`, and top/left anchoring. Start at the primary output's top center, clamp to that output, and expose no input area outside the actual card.
- Use no keyboard interactivity in reading mode and on-demand interactivity in editing mode. Never reserve desktop space or change the bar or user shell configuration.
- One plain-text local draft and speed. No microphone, network, global shortcuts, capture exclusion, cross-output dragging, or upstream packaging.
- Do not treat offscreen checks as proof of compositor behavior.

## Review Focus

- At 1.25× scale, a moving Wayland surface changes the pointer's local coordinates: Task 1 verifies a continuous grab across the bar and back.
- Expanded editor at the bottom/right must remain on-screen: Task 1 tests geometric clamping; Task 3 checks both window sizes live.
- Whitespace and an empty layout must not start playback: Task 2 tests each.
- A draft can be unreadable or a save can fail: Task 2 verifies fallback parsing and visible error reporting without destroying a valid previous draft.
- Reformatting or editing must not move a paused playhead unexpectedly: Tasks 2–3 test position retention for unchanged text and reset only for changed text.

---

### Task 1: Prove the standalone layer surface

**Files:** `CMakeLists.txt`, `src/main.cpp`, new `src/overlaywindow.h` and `src/overlaywindow.cpp`, `src/Main.qml`, `tests/teleprompter_tests.cpp`, scaffold files, design document.

**Interfaces:** `QPoint clampOrigin(QPoint origin, QSize window, QSize output)` uses output-local logical pixels. `OverlayWindow::attach(QQuickWindow *)`, `setEditing(bool)`, `beginDrag(QPointF localPointer)`, `dragTo(QPointF localPointer)`, `endDrag()` expose geometry and interaction to the window.

- [ ] Run the Omarchy app scaffold as `scaffold teleprompter Teleprompter --no-build` in a temporary empty directory; merge starter files including `.git` into the project without replacing `docs/`. Run `bin/test` and establish the baseline before changing the starter. Commit the approved spec and clean starter.
- [ ] Add `clampsOverlayOrigin` asserting an 800×300 window within a 1536×864 output clamps `(-20,-9)` to `(0,0)`, `(900,800)` to `(736,564)`, and preserves `(40,50)`. Run `bin/test` and confirm red for the missing behavior.
- [ ] Link `LayerShellQt::Interface`. Implement placement controller and test, configure the Wayland surface before mapping and use offscreen fallback only in test/screenshot modes. Add a bare compact window with a dedicated drag handle and close control for the live check. Ensure drag coordinates compensate for compositor movement instead of accumulating deltas from moving window-local coordinates. Run `bin/test` and verify green.
- [ ] Record `hyprctl layers -j` and `hyprctl monitors -j` before, during and after the run. On the live output, drag onto and back off the bar; confirm the prompt is above it in screenshots, the 24 px reservation never changes, and clicks outside still reach the desktop. Confirm the handle tracks without jumping at 1.25×. If live interaction cannot be verified, say what was and was not tested; if direct margin drag fails, report before switching approaches. Commit the working layer foundation.

### Task 2: Playback and local draft state

**Files:** `src/backend.h`, `src/backend.cpp`, `tests/teleprompter_tests.cpp`, `src/main.cpp`.

**Interfaces:** `Backend(QString draftPath, QObject *parent = nullptr)`; properties `script`, `speed`, `position`, `playing`, `editing`, `canPlay`, `saveError`; actions `edit()`, `finishEdit(const QString &)`, `setSpeed(double)`, `setEndPosition(double)`, `togglePlayback()`, `restart()`, `advance(double seconds)`. `speed` is logical pixels per second; default 40, range 10–160.

- [ ] Replace counter tests with tests for reopening a saved draft paused at zero, blank and whitespace inhibition, advancing 20 px over 0.5 s at speed 40, uninterrupted position when changing speed, stopping at end, restart pausing and rewinding, edit pausing, unchanged edit preserving position, changed edit resetting it, and a corrupt file or unwritable destination. Run `bin/test` and confirm red for the new contract.
- [ ] Implement the backend with deterministic elapsed-time advancement, bounded scroll position, and atomic JSON persistence (`QSaveFile`, no direct-write fallback) of script and speed in `QStandardPaths::AppDataLocation`. Surface save failure and keep the in-memory draft available. Run `bin/test`, fix warnings and failures, and commit the state layer.

### Task 3: Wire up, verify and install the app

**Files:** `src/Main.qml`, `src/main.cpp`, `src/i18n/en.json`, `src/i18n/da.json`, `tests/teleprompter_tests.cpp`, `share/teleprompter.desktop`, `share/teleprompter.svg`, `README.md`.

**Interfaces:** Use the Task 1 controller and Task 2 backend. The view reports its measured end position; a `FrameAnimation` feeds `advance()` only during playback. The reading view binds to `position`, independent of window focus.

- [ ] Replace the counter Qt Quick window tests with checks that a new empty draft shows the editor, entered multiline text appears in reading mode, playback can be started/paused, controls alter speed, and toggling edit preserves or resets the playhead as specified. Run `bin/test` and confirm red before replacing the view.
- [ ] Create the single responsive window with a compact control strip and opaque, clipped, wrapped reading area; use the alternate expanded layout for plain-text editing. Apply keyboard mode and clamped size on transitions. Update launcher metadata, native vector icon and translation catalogs. Run `qmllint` per the Omarchy app guide and `bin/test`; fix regressions and inspect offscreen screenshots for both modes.
- [ ] Repeat the live checks from Task 1 with the finished interface. Additionally confirm clicking reading controls doesn't steal another app's keyboard focus, editing accepts keyboard input, scrolling continues while another app is active, the editor fits near the bottom/right, close reveals the bar, and reopening restores the saved text and speed paused.
- [ ] Document use and display-capture behavior, install with `cmake --install build --prefix ~/.local`, and verify the executable and desktop entry and one launcher-style run. Commit the finished app; report any live checks that could not be completed.
