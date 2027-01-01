# Architecture

Zalos is a native Linux client for Zalo, written in C++20 with Qt 6 and QML. A C++ core talks to Zalo's servers and
keeps local data, and QML draws the interface on top of it. Calls run in two helper processes, `zalos-call` and
`zalos-call-audio`, which start with a call and exit when it ends. This page maps the source tree so a contributor
can find the right place for a change. Build and test steps are in [CONTRIBUTING.md](../CONTRIBUTING.md).

## Source map

| Path | Responsibility |
| :--- | :--- |
| `src/main.cpp` | Start-up: command-line options, QML engine, wiring between the core services and the interface. |
| `src/app/` | Start-up steps (renderer choice, command-line tools, settings migration) and registration of the C++ types that QML uses. |
| `src/core/base/` | Small shared helpers (settings, JSON, text folding, link checks) with no interface or network code. |
| `src/core/network/` | `ZaloClient`, the facade the interface uses. Sign-in, REST and realtime connections, profile data, and persisted settings. |
| `src/core/call/` | Call sessions. Bridges the UI to the call engine process; native Linux V4L2 camera capture, video decoding and screen sharing for calls. |
| `src/core/db/` | Thin wrapper over SQLite used by the local database and backups. |
| `src/core/crypto/` | Cryptographic helpers used by the network and storage layers. |
| `src/core/fs/` | File helpers shared by downloads, uploads and backups. |
| `src/core/media/` | `miniaudio` audio I/O, lazy-loaded FFmpeg 9.1 decode/encode, voice recording and playback, and the software video item. |
| `src/core/models/` | Qt item models exposed to QML (conversations, messages, contacts, search, emoji, My Documents). |
| `src/core/offline/` | Local database and backup/restore of message data. |
| `src/core/sync/` | Synchronisation of read state and history between this computer and the account. |
| `src/core/platform/` | Desktop integration: tray icon (StatusNotifierItem), notifications, XDG portals for file dialogs, screen capture and background mode, theme and font detection, printing, and the media-controls bus. |
| `src/core/paint/` | Interface parts drawn directly in C++: avatars, icons, badges, buttons, switches, list rows and text messages. They only receive values and never call `ZaloClient`. |
| `src/core/views/` | View-model objects that QML binds to, including typed per-row views (`map_views.h`) that read one list row each. |
| `src/qml/` | Interface: `auth`, `call`, `chat`, `sidebar`, `settings`, `modals`, and `common` (shared controls and the `I18n` helper). |
| `engines/zcall-cpp/` | Call engine programs `zalos-call` (signalling and media transport) and `zalos-call-audio` (audio), their tests, and vendored Opus. |
| `packaging/` | Per-format build scripts and images: AppImage, `.deb`, `.rpm`, Arch, Nix, Flatpak and Snap. |
| `scripts/` | Release helpers, package test drivers and the version bump script. |
| `tests/` | Qt Test suites for the app. `engines/zcall-cpp/tests/` holds the call engine tests. |
| `docs/` | The project website, this document and [PORTING.md](PORTING.md). |

## Design decisions

- **Native Qt, no embedded browser.** The interface is Qt Quick. Rendering uses the software backend by default, with
  GPU acceleration as an opt-in setting that falls back to software when it fails.
- **Ahead-of-time QML.** QML is compiled into the binary (`ZALOS_QML_AOT`). The test suite checks how much of the
  interface is compiled this way.
- **Lean runtime stack.** No `QtWebEngine`, `QtQuick.Controls`/`Templates`, `QtQuick.Effects`, or `QtMultimedia`. Audio I/O uses `miniaudio`, voice/video codecs load slim FFmpeg 9.1 lazily via `dlopen`, and call cameras use Linux V4L2 directly.
- **Bundled runtime.** The AppImage, `.deb` and `.rpm` packages ship their own Qt 6 runtime, so they do not depend on
  the system's Qt packages.
- **Downloads through libcurl.** Pictures, files, link previews and update downloads go through libcurl, loaded at
  run time, instead of Qt's HTTPS code, so a server with a broken certificate gives a normal download error instead of
  crashing the app. Requests to Zalo's own API stay on Qt; without libcurl everything falls back to Qt.
- **Freedesktop integration.** Tray, notifications, file dialogs, screen capture and background start use the
  standard D-Bus interfaces and XDG portals, so the app follows the desktop's own look and sandbox rules.
- **Local data only.** Zalos has no servers of its own. The session and the message database stay on the user's
  computer. The app connects to Zalo, to GitHub for update checks, to map providers for location previews, and to
  Google when the user agrees to translate a message.
- **Honest features.** Features that cannot be verified against a live account are labelled as such in the interface
  and in the documentation.
- **Containerised builds.** Builds and tests run inside Docker or Podman containers, so results do not depend on the
  host distribution.
- **Portability.** Linux-specific integrations live under `src/core/platform/linux/` and `src/core/call/linux/`,
  paired with minimal `stub/` backends (`-DZALOS_PLATFORM_BACKEND=stub`). See [PORTING.md](PORTING.md).

## Release flow

A pushed `v*` tag starts the packaging pipeline in `.github/workflows/ci.yml`. It builds the packages for x86_64 and
aarch64, publishes them with `SHA256SUMS` to a GitHub Release, and updates the APT, RPM and Arch repositories and the Snap
store.
