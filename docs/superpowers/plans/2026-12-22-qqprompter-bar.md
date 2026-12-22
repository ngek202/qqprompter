# QQprompter Bar Button Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make a native Omarchy bar button open and hide the working standalone reader without creating duplicate windows.

**Architecture:** A marketplace-shaped QML widget invokes the installed `teleprompter --toggle` binary through Omarchy's scoped bar API. The app routes `show` or `toggle` to one per-user reader through a local socket. The running reader retains the editor and playback position while hidden.

**Tech Stack:** C++17, Qt 6 / Qt Quick, QLocalServer, QLockFile, LayerShellQt, Omarchy's Qt 6.12 shell runtime.

**Spec:** [QQprompter bar-button design](../specs/2026-12-22-qqprompter-bar-design.md).

## Global Constraints

- Keep the existing `teleprompter` app/storage ID and desktop executable path. Change user-visible branding to `QQprompter`.
- One plugin in the repo root; ID `io.github.ngek202.qqprompter`. Use one existing QuickShell process, no polling, network, or desktop configuration edits outside normal Omarchy commands and a dedicated plugin folder.
- Hide pauses; show does not resume. Preserve unsaved editor text and scroll position. Never change the installed user's actual draft during verification.
- No Windows/Android implementation, public visibility change, or marketplace submission in this plan.

## Review Focus

- Two processes starting together must serialize election and both deliver their requests (Task 1 concurrent process test).
- A stale socket from a crash must not block reopening (Task 1 crash recovery test).
- A hide must not restart the reader or reload the editor (Task 1 QML test and Task 3 live check).
- The visible bar entry should work on vertical and horizontal bars without using private shell APIs (Task 2 validation and render).
- If a reader covers its own bar button, Close remains usable (Task 3 live check).

### Task 1: Single-instance reader and visible branding

**Files:** `src/main.cpp`, `src/instance.{h,cpp}`, `src/Main.qml`, `src/backend.{h,cpp}`, `src/i18n/*.json`, `share/teleprompter.desktop`, `CMakeLists.txt`, `tests/teleprompter_tests.cpp`, `tests/instance_test.cmake` or an equivalent bounded Qt process test.

**Interface:** `teleprompter` requests show; `teleprompter --toggle` requests toggle. Either launches a visible reader if none exists; subsequent commands exit after acknowledgment. `Backend::pause()` changes only playback. The Qt application display name and window title are `QQprompter`.

- [ ] Add RED QML coverage: start scrolling, hide, confirm no movement, show and confirm the saved position and paused state; edit text, hide/show, and confirm the unsaved buffer survives.
- [ ] Add RED isolated process coverage: concurrent no-argument invocations leave exactly one process; secondary `--toggle` exits successfully; after killing the primary, another invocation can start. Give the test its own `XDG_RUNTIME_DIR` and `XDG_DATA_HOME` and clean up its child processes.
- [ ] Implement `Backend::pause()` and pause on reading-window hide without triggering close/edit handlers. Keep the same QML window alive on hide. Wire `show` to `show()` and `toggle` to `setVisible(!isVisible())`. Preserve explicit Close and the screenshot harness.
- [ ] Implement local socket routing with a filesystem endpoint in the per-user runtime directory, user-only socket access, and a separate lifetime lock. Only the elected owner removes stale sockets. A contender waits briefly for startup; send one of two fixed commands and require an acknowledgment, without resending after delivery. A failed contender exits rather than launching another window.
- [ ] Rename user-facing strings, not the data or desktop file ID. Run `bin/test` and `desktop-file-validate share/teleprompter.desktop`; commit the app change after both pass.

### Task 2: Omarchy widget and install instructions

**Files:** root `manifest.json`, `BarWidget.qml`, `i18n/en.json`, `preview.png`, and `README.md`.

**Consumes:** `teleprompter --toggle` from Task 1 and Omarchy's `BarWidget`, `BarIconButton`, `PluginBarApi.run`.

- [ ] Create a `bar-widget` manifest with right-side default placement and no duplicate widgets. Use one Omarchy-style icon and translated tooltip; handle left clicks only and dispatch a fixed `teleprompter --toggle` command through the scoped `bar.run`. Reuse `BarIconButton` sizing, colors and orientation behavior.
- [ ] Document the updated installed app dependency, the private/local widget install using only plugin assets, placement, behavior, and removal. Add a root preview using synthetic text; never record a real draft. Do not add an installer that downloads or executes remote code.
- [ ] Run `omarchy plugin validate .` and Qt 6.12 QML lint against the installed shell imports; render the widget with `omarchy agent look plugin` and inspect the capture. Record runtime warnings separately from tooling import warnings.

### Task 3: Verify on the live bar

- [ ] Install the tested binary locally. Install the widget in its own plugin directory and add it with the normal Omarchy bar command, leaving all other widgets in place.
- [ ] Verify widget discovery and live shell logs. Click the native button to show, start scrolling, switch apps, then click to hide and show again at the same reading position, paused. Repeat with unfinished editor text and verify the launcher leaves one instance. Use a disposable test draft.
- [ ] Verify dragging the strip over the bar, Close, and the existing screenshots. Refresh `preview.png` with a safe sample if needed; rerun tests and manifest validation, check the diff, and commit the plugin and docs.
