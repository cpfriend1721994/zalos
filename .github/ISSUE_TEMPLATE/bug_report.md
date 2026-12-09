---
name: Bug Report
about: Report a problem with Zalos
title: '[BUG] '
labels: bug
assignees: ''
---

**Before you start**
- Search the open and closed issues for the same problem.
- Do not paste your session file, phone number, passwords, or private messages. Zalos keeps its session in `~/.local/share/Zalos/Zalos/session.json`; never attach it.

**Describe the bug**
What went wrong, in one or two sentences.

**Environment**
- Zalos version: run `zalos --version` (or `./Zalos-*-x86_64.AppImage --version`) [e.g. 1.5.0]
- Package type: AppImage / `.deb` / `.rpm` / Snap / Nix / built from source
- OS and version: e.g. Fedora 43, Ubuntu 24.04
- Desktop environment and version: e.g. GNOME 48, KDE Plasma 6.3
- Display server: Wayland or X11 (run `echo $XDG_SESSION_TYPE`)
- Audio server, if the problem involves calls or sounds: e.g. PipeWire with PulseAudio compatibility
- Graphics: GPU vendor and driver, if the problem involves rendering or video
- Display scaling: e.g. 100 %, 150 % fractional

**Steps to reproduce**
1. Go to '...'
2. Click '...'
3. See the error

**Expected behaviour**
What should have happened.

**Actual behaviour**
What happened instead. Include the exact message shown in the app, in Vietnamese or English.

**Logs**
Quit Zalos, then start it from a terminal with `zalos --debug` (or `./Zalos-*-x86_64.AppImage --debug`). Reproduce the problem and paste the last 100 lines of output here. Remove anything private before posting.

**Screenshots or recordings**
Attach them if they help. Hide chat content and contact names first.

**Frequency and scope**
- Does it happen every time, or sometimes?
- Does it affect one-to-one chats, group chats, calls, or all of Zalos?
- Did it start after a specific Zalos version or system update? If so, which one?

**Additional context**
Anything else that may matter, for example a Firejail or sandbox setup, a custom theme, or a second Zalo session on another device.
