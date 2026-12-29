# Porting Zalos to macOS, Windows, and Android

Zalos is built with C++20, Qt 6.8+, SQLite, OpenSSL, `miniaudio`, Opus, and lazy-loaded FFmpeg (9.1 in
the release packages, 6.1 or newer when building against system libraries).
All Linux-specific code (D-Bus, XDG Portals, Wayland/X11, V4L2, PipeWire, PulseAudio/ALSA) is isolated behind
platform interfaces so a fork can target another operating system without rewriting the core or QML UI.

## CMake build switches

| Option | Values | Default | Purpose |
| :--- | :--- | :--- | :--- |
| `-DZALOS_PLATFORM_BACKEND=` | `auto`, `linux`, `stub` | `linux` on Linux, `stub` elsewhere | Selects `linux/` vs `stub/` platform implementations. `Qt6::DBus` is only found and linked for `linux`. |
| `-DZCALL_AUDIO_BACKEND=` | `auto`, `linux`, `miniaudio` | `linux` on Linux, `miniaudio` elsewhere | Selects the call audio I/O backend in `engines/zcall-cpp/audio/`. `miniaudio` uses CoreAudio (macOS), WASAPI (Windows), and AAudio/OpenSL ES (Android). |

### Verifying a non-Linux build on Linux

```bash
cmake -S . -B build-stub -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF \
  -DZALOS_QML_AOT=OFF \
  -DZALOS_PLATFORM_BACKEND=stub \
  -DZCALL_AUDIO_BACKEND=miniaudio
cmake --build build-stub -j
```

The resulting `zalos`, `zalos-call`, and `zalos-call-audio` binaries compile and link with zero `Qt6DBus`,
V4L2, PipeWire, or `libpulse` dependencies.

## Directory layout

```text
src/core/base/dynlib.{h,cpp}            Cross-platform RAII dynamic library loader (dlopen / LoadLibraryW)
src/core/platform/                      Shared headers, pure helpers, and Qt-only utilities
src/core/platform/linux/                Linux backend (D-Bus, XDG Portals, SNI, MPRIS, Secret Service)
src/core/platform/stub/                 Minimal non-Linux backend (zero OS/DBus headers)
src/core/call/platform_camera.h         Camera enumeration & capture interface
src/core/call/linux/                    V4L2 camera, Portal screen cast, PipeWire video stream
src/core/call/stub/                     No-op camera and screen-share backend
engines/zcall-cpp/engine/src/           zcall_core static lib + in-process runner (engine_runner.h)
engines/zcall-cpp/audio/src/            zcall_audio_core static lib + linux (Pulse/PipeWire) / miniaudio backend
```

## Backends to implement for a new OS

Copy `src/core/platform/stub/` and `src/core/call/stub/` into a new `platform/<os>/` and `call/<os>/` folder,
then wire it as a new `ZALOS_PLATFORM_BACKEND` value in `CMakeLists.txt`.

| Interface / File | Responsibility | Suggested native API |
| :--- | :--- | :--- |
| `secret_store.h` | Session encryption key storage | macOS Keychain / Windows DPAPI or Credential Manager / Android Keystore |
| `theme_system` (`theme_manager.h`) | System light/dark scheme, accent, fonts | Already uses `QStyleHints::colorScheme()` in `stub/`; optionally add native accent color |
| `system_tray.h` | Tray icon, unread badge, menu | macOS `NSStatusItem` / Windows `Shell_NotifyIconW` (or `QSystemTrayIcon`) |
| `desktop_notifications.h` | Message & call notifications | `UNUserNotificationCenter` / WinRT Toast / Android NotificationCompat |
| `file_picker.h` | Open/save file & folder dialogs | `NSOpenPanel`/`NSSavePanel` / `IFileDialog` / Android Storage Access Framework |
| `file_reveal.h` | Show file in folder | Finder `activateFileViewerSelectingURLs` / `SHOpenFolderAndSelectItems` |
| `media_controls.h` | OS media session (voice playback) | `MPNowPlayingInfoCenter` / SMTC / Android `MediaSession` |
| `print_portal.h` | Print images/documents | AppKit `NSPrintOperation` / Win32 or `QPrinter` |
| `screenshot_service.h` | Desktop region/window capture | ScreenCaptureKit / DXGI or `QScreen::grabWindow` |
| `background_portal.h` | Background start / autostart | `SMAppService` / Registry `Run` key / Android `WorkManager` |
| `browser_session_reader.h` | Import session from browser | Optional (returns unavailable in stub) |
| `system_power_monitor.h` | Sleep/wake & network changes | `NSWorkspace` / `RegisterPowerSettingNotification` / `QNetworkInformation` |
| `os_runtime.h` | Process limits, signals, env | POSIX `sigaction` on macOS/Android; Ctrl handler on Windows |
| `platform_capabilities.h` | Feature flags for UI | Set `hasTray`, `hasDesktopScreenshot`, `hasAutostart`, `hasPrint`, `isMobile` |
| `platform_camera.h` | Camera list & frame capture | AVFoundation / MediaFoundation / Android Camera2 |
| `portal_screen_cast.h` | Screen sharing video stream | ScreenCaptureKit / Windows Graphics Capture / Android MediaProjection |

## Shared cross-platform libraries

- **Audio playback/capture & voice messages:** `miniaudio` (`third_party/miniaudio/`) already auto-selects CoreAudio, WASAPI, and AAudio/OpenSL ES outside Linux.
- **Voice/video decode & AAC record:** `ffmpeg_lazy.cpp` loads FFmpeg (6.1 or newer, the version it was built with first) via `Base::DynLib` with per-OS library names (`.dylib`, `.dll`, `.so`).
- **HTTP downloads:** `curl_runtime.cpp` loads libcurl via `Base::DynLib` (falls back to Qt Network if unavailable).
- **Local database & crypto:** bundled SQLite 3.55.0 (FTS5), OpenSSL 3, zlib, liblzma, zstd, yyjson, mimalloc, Opus 1.6.1.

## Android-specific notes

- **In-process call engine:** Android restricts spawning helper executables (`QProcess`). Both `zcall_core` and `zcall_audio_core` are static libraries; use `runEngineInProcess()` from `engines/zcall-cpp/engine/src/engine_runner.h` on a worker thread instead of launching `zalos-call`.
- **Call audio:** build with `-DZCALL_AUDIO_BACKEND=miniaudio` so `zalos-call-audio` uses AAudio/OpenSL ES directly.
- **UI adaptations:** Zalos already includes compact layouts (`width < 720 dp`) and touch gestures (`InputActivity.touchActive`). An Android port should add safe-area insets for notches/virtual keyboard, handle `Qt.Key_Back`, and run active calls inside an Android Foreground Service.
