<div align="center">

<img src="assets/icons/zalos.svg" width="128" alt="Zalos logo">

# Zalos

**High-performance, ultra-lightweight native Qt 6 client for Zalo on Linux**

[![CI/CD Pipeline](https://github.com/cpfriend1721994/zalos/actions/workflows/ci.yml/badge.svg)](https://github.com/cpfriend1721994/zalos/actions/workflows/ci.yml)
[![AppImageHub](https://img.shields.io/badge/AppImageHub-Zalos-1E88E5?logo=appimage&logoColor=white)](https://appimage.github.io/Zalos/)
[![zalos](https://snapcraft.io/zalos/badge.svg)](https://snapcraft.io/zalos)
[![Latest Release](https://img.shields.io/github/v/release/cpfriend1721994/zalos?color=blue)](https://github.com/cpfriend1721994/zalos/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/cpfriend1721994/zalos/total?color=success)](https://github.com/cpfriend1721994/zalos/releases)
[![GitHub Stars](https://img.shields.io/github/stars/cpfriend1721994/zalos?style=flat&color=yellow)](https://github.com/cpfriend1721994/zalos/stargazers)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Wayland%20%7C%20X11-purple.svg)](#-features)
[![Architecture](https://img.shields.io/badge/Arch-x86__64%20%7C%20aarch64-teal.svg)](#-installation)
[![Packaging](https://img.shields.io/badge/Packaging-deb%20%7C%20RPM%20%7C%20Arch%20%7C%20Snap%20%7C%20AppImage%20%7C%20Nix-orange.svg)](#-installation)

<a href="https://snapcraft.io/zalos"><img src="https://snapcraft.io/en/light/install.svg" alt="Get it from the Snap Store" width="182" height="56" /></a>
<a href="https://unikorn.vn/p/zalos?ref=embed-zalos" target="_blank"><img src="https://unikorn.vn/api/widgets/badge/zalos?theme=light" alt="Zalos on Unikorn.vn" width="224" height="56" /></a>

[English](README.md) | [Tiếng Việt](README.vi.md) | [Website](https://zalos.pages.dev/)

</div>

---

## 📖 Overview

**Zalos** is an open-source native Linux client for Zalo, built with C++20 and Qt 6 QML
with a lean, purpose-built architecture:

- **Self-contained & lightweight:** Compact packages (`~27 MB` `.deb` / `.rpm`, `~32 MB` `.pkg.tar.zst`, `~37 MB` `AppImage`) bundling their own Qt 6.12.1 LTS runtime with QML AOT compilation, so no system Qt is needed on any distribution, plus minimal memory footprint (~40–65 MB RAM, saving over 90% compared to 450–1,800+ MB on Electron wrappers).
- **High performance:** Instant startup (<0.5s), C++ AOT-compiled Qt Quick UI (`-DZALOS_QML_AOT=ON`), full color emojis (bundled Twemoji fallback) & smooth rounded image shaping, software renderer by default with optional GPU acceleration, multi-threaded C++ cryptographic decoding, and built-in slim FFmpeg 9.1 LGPL playback (H.264/AAC/MP3).
- **Linux native:** Wayland & X11 support with system theme synchronization (light/dark), native desktop notifications, and Fcitx5 / IBus Vietnamese input.

### ⚡ Performance & Resource Benchmark

| Metric | Zalos (C++20 / Qt 6 QML) | Zalo PC / Electron Wrapper |
|---|---|---|
| **Runtime Memory (RAM)** | **~40 – 65 MB** (self-managed, >90% lighter) | 450 – 1,800+ MB (multiple Chromium processes) |
| **Package / Binary Size** | **~27 MB (`.deb` / `.rpm`) · ~32 MB (`.pkg.tar.zst`) · ~37 MB (AppImage), incl. Qt 6.12.1** | > 150 – 250 MB (bundled browser runtime) |
| **Cold Startup Time** | **< 0.5s** (instantaneous launch) | 3 – 8s (V8 engine & browser init) |
| **UI Rendering** | **Native Qt Quick (software by default, optional GPU)** | Web DOM / Chromium compositor |
| **Architecture** | **Pure Native C++20 & QML** | Electron / Node.js + Web wrapper |

---

## ✨ Features

- **High performance & QML AOT** — sub-second startup (<0.5s), 60 FPS QML AOT-compiled UI on bundled Qt 6.12.1, built-in color emoji fallback, and minimal RAM usage (~40–65 MB).
- **Wayland & X11** — runs on both, with native window controls on GNOME and KDE. Rendering uses software by default for stability; GPU acceleration can be turned on in Settings (with a choice of OpenGL or Vulkan; when Vulkan cannot be used, Settings tells you why) and falls back to software automatically if the graphics driver fails.
- **Automatic light/dark theme, accent colour, interface scale & font choice** — follows your system colour scheme in real time across GNOME and KDE (every button type, including disabled ones, takes the system palette with guaranteed contrast); lets you pick any accent colour; scales the interface smoothly from `80%` to `150%` in `5%` steps; and uses the built-in Noto Sans by default, or the desktop font or any installed font that displays Vietnamese.
- **Messaging** — one-to-one and group chats, animated Stickers & GIFs, emoji, 54 Zalo reactions, rich formatting (with indent), replies,
  forwards, bank cards, Zalo-style location map previews (with avatar pins), full-width wide images, pinned messages, instant cached labels, conversation filters (All / Groups / Direct / Friends / Strangers), an option to hide strangers from the main list, and full-history search (with `from:`, `in:`, `has:`, `before:` and `after:`);
  dragging over a message copies just part of its text, Ctrl/Shift+click selects up to 100 messages, whole albums can be forwarded or saved at once, a picture can be viewed and drawn on before sending, whole folders can be sent and received, up to 50 of your own messages can be recalled at once, and voice messages can be paused, dragged and turned into text;
  read state syncs with your phone and other devices (see Read state below for what is not synced yet).
- **Message translation** — translate messages, captions and links into 12 languages from the right-click menu; the translation shows only on your screen. The text is sent to Google, and only after you agree.
- **Scheduled send** — stored on this computer and sent while Zalos is open or in the tray.
- **Notification center** — friend requests, missed calls, unseen reactions and reminders of the open chat in one list.
- **Polls like Zalo PC** — poll cards and activity lines in chat, a full vote dialog (single/multiple choice, change or remove votes,
  add options, see who voted), every creation setting (pin, deadline, hide results, hide voters) and closing polls for creators/admins.
- **Phone history sync** — detects empty group histories on sign-in and offers encrypted phone history sync (v1, with automatic v2 fallback); the import brings history into this computer only. Not yet verified against live Zalo accounts.
- **Backup & restore** — export and restore your chats as a Zalos backup (`.zbak`) in the background. Exchanging `.zl.zip` backups with Zalo PC is available but not yet verified against live Zalo accounts.
- **Voice & video calls** — 1-1 voice/video calls with OpenH264 video encoding, in-call screen sharing (X11 & Wayland), floating PiP minimize mode, and in-call device picker with mic volume slider & Auto/Manual gain toggle, optional noise suppression, quick reply when declining, ring-ping keepalive, and automatic P2P/relay network handover. Group calls start as video calls from the chat or Contacts: pick up to 7 members, invite more while hosting, see members in a Grid or Speaker layout with camera and screen-share icons, and share your screen. Receiving a group call is not yet verified against live Zalo accounts. Calls can be recorded (audio only, saved as WAV on this computer; nothing is sent to the other people).
- **My Documents** — the personal storage thread with instant filters for photos, videos, files and links.
- **Desktop utilities** — screenshot studio (`Ctrl+Alt+S` screen region, which can also be made to work from any app, `Ctrl+Shift+S` Zalos window, Zalos window region, chat-area capture, blur redaction, crop, and styled frame), a Kiki assistant launcher that opens Kiki in the browser when Zalo enables it for the account, and live zBusiness tools (read-only profile lookup, server-synced product catalogs, auto-reply rules, and quick messages).
- **Contacts & groups** — 1-click voice call, video call, and chat on every contact row, incoming friend request notifications and badges, pending group invite box, friend recommendations, a "Today" page with birthdays and recent searches, mutual groups in profiles, and Community upgrade for group owners.
- **Touch screens** — on a touch screen: long-press a message for its menu, tap to show its actions, swipe right to reply, swipe chat rows for pin, mute and archive, pinch or double-tap to zoom images, and bottom-sheet menus in narrow windows. Mouse behaviour is unchanged. Checked with synthetic touch events; not yet tested on a physical touch screen.
- **Personal QR codes** — show, copy or save your own QR code from your profile, open other people's personal QR links to find them, and browse Official accounts, Strangers and deleted accounts in separate contacts tabs.
- **Privacy** — app lock with a passcode, anti-peeking (`Ctrl+Shift+H`), chats hidden behind a PIN, options to hide seen and typing status, and a sign-in session encrypted with a key in your desktop keyring (without a keyring, Zalos shows a notice and only your user can read the file).
- **Safety & devices** — Zalo safe link scanning (`scanURL`) warns before opening flagged external links (a slow check never blocks opening for more than 2.5 s), message/profile abuse reporting, and a linked devices viewer in Settings.
- **Reactions** — a desktop notification when someone reacts to your message, and a reaction button above the chat that jumps through messages with unseen reactions, oldest first.
  - Notifications only cover reactions that arrive while Zalos is running and the window is not focused; reactions received while Zalos was closed do not notify, and the notification can be turned off in Settings.
  - Telling the server that you have seen a reaction is best-effort and not yet verified against live Zalo accounts.
- **Read state** — read receipts are sent for one-to-one and group chats, and read points from your phone and other devices are applied per conversation and survive restarts.
  - Not synced yet: read state of Official Accounts and sub-chats, which is skipped.
- **Native file dialogs** — photos, files, avatars, backgrounds and save locations open your desktop's own file chooser through the XDG portal (`zenity`/`kdialog` as fallback).
- **System tray** — unread-count badge, live call badge/tooltip, and in-call tray controls (mute, speaker, camera, screen share, hang up) with automatic minimize fallback on tray-less desktops.
- **Offline history** — your conversations stay available without a connection.
- **In-app update support** — GitHub Releases check with SHA-256 verification (atomic self-update + `gh-releases-zsync` for AppImage; `pkexec`/system installer for `.deb`/`.rpm`).
- **System proxy** — follows the proxy set in your desktop or environment (call audio and video do not go through it).
- **Bilingual interface** — instant switching between Vietnamese and English.

> **Disclaimer:** Zalos is a community open-source project and is **not** affiliated with, endorsed, or
> sponsored by VNG Corporation or Zalo. All trademarks and logos are the property of their respective owners.

---

## 📥 Installation

Current release: **v1.8.4**.

Pick the package for your distribution. Every release is built on the **oldest** release it supports. Before a
release, clean-install checks run locally in containers on the oldest and newest supported release, including
minimal installs without optional packages; CI builds and publishes the packages.

### Install Matrix

| Method | Target Distributions | Arch | Auto-Update | Voice Calls | Video Calls (Camera) |
|---|---|---|---|---|---|
| [**APT Repository**](#ubuntu--debian--apt-repository-recommended) *(recommended)* | Ubuntu 24.04+, Mint 22+, Pop!_OS 24.04+, Zorin OS 18+ | `amd64` / `arm64` | ✅ `apt upgrade` | ✅ Ready | ✅ recommended (`libopenh264-7` / `-8`) |
| [**DNF Repository**](#fedora--dnf-repository-recommended) *(recommended)* | Fedora 43+ | `x86_64` / `aarch64` | ✅ `dnf upgrade` | ✅ Ready | ✅ recommended (`openh264`) |
| [**Pacman Repository**](#arch-linux--pacman-repository-recommended) *(recommended)* | Arch Linux, EndeavourOS, CachyOS, Manjaro | `x86_64` / `aarch64` | ✅ `pacman -Syu` | ✅ Ready | ➕ `sudo pacman -S openh264` |
| [`.deb` (single file)](#ubuntu-2404-deb-single-file) | Ubuntu 24.04+ and derivatives (Mint 22+, Pop!_OS 24.04+, Zorin OS 18+) | `amd64` / `arm64` | 🔄 In-app prompt | ✅ Ready | ✅ recommended (`libopenh264-7` / `-8`) |
| [`.rpm` (single file)](#fedora-43-rpm-single-file) | Fedora 43+ | `x86_64` / `aarch64` | 🔄 In-app prompt | ✅ Ready | ✅ recommended (`openh264`) |
| [`.pkg.tar.zst` (single file)](#arch-linux-pkgtarzst-single-file) | Arch Linux, EndeavourOS, CachyOS, Manjaro | `x86_64` / `aarch64` | 🔄 In-app prompt | ✅ Ready | ➕ `sudo pacman -S openh264` |
| [**Snap**](#snap) | Ubuntu & distros with `snapd` | `amd64` / `arm64` / `armhf` / `riscv64` | ✅ Snap Store | ✅ Ready | ✅ Bundled (`libopenh264-8`); allow camera |
| [**Nix Flake**](#nixos--nix) | NixOS / Nix | `x86_64` / `aarch64` | 🔄 `nix profile upgrade` | ✅ Ready | ✅ Bundled |
| [**AppImage**](#appimage-portable-glibc--235) | Any modern distro (`glibc ≥ 2.35`: Ubuntu 22.04+, Debian 12+, Fedora, Arch, openSUSE Tumbleweed) | `x86_64` / `aarch64` | ✅ `zsync` / in-app | ✅ Ready *(desktop)* | ➕ `libopenh264-6` / `-7` / `-8` or `openh264` |

### Ubuntu / Debian — APT Repository (recommended)
```bash
curl -fsSL https://cpfriend1721994.github.io/zalos/zalos.gpg | sudo gpg --dearmor -o /usr/share/keyrings/zalos.gpg
echo "deb [signed-by=/usr/share/keyrings/zalos.gpg] https://cpfriend1721994.github.io/zalos/apt stable main" | sudo tee /etc/apt/sources.list.d/zalos.list
sudo apt update && sudo apt install -y zalos
```

### Fedora — DNF Repository (recommended)
```bash
sudo curl -fsSL https://cpfriend1721994.github.io/zalos/zalos.repo -o /etc/yum.repos.d/zalos.repo
sudo dnf install -y zalos
```

### Arch Linux — Pacman Repository (recommended)
```bash
curl -fsSL https://cpfriend1721994.github.io/zalos/zalos.gpg -o /tmp/zalos.gpg
FPR=$(gpg --show-keys --with-colons /tmp/zalos.gpg | awk -F: '/^fpr:/ { print $10; exit }')
sudo pacman-key --add /tmp/zalos.gpg && sudo pacman-key --lsign-key "$FPR" && rm -f /tmp/zalos.gpg
printf '\n[zalos]\nServer = https://cpfriend1721994.github.io/zalos/arch/$arch\n' | sudo tee -a /etc/pacman.conf
sudo pacman -Sy zalos
```

### Ubuntu 24.04+ (`.deb` single file)
```bash
ARCH=$(dpkg --print-architecture)
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*${ARCH}\.deb" | head -1)
wget -O zalos.deb "$URL"
sudo apt install ./zalos.deb
```

### Fedora 43+ (`.rpm` single file)
```bash
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*fc43\.$(uname -m)\.rpm" | head -1)
sudo dnf install "$URL"
```

### Arch Linux (`.pkg.tar.zst` single file)
```bash
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*$(uname -m)\.pkg\.tar\.zst" | head -1)
curl -fL -o zalos.pkg.tar.zst "$URL"
sudo pacman -U zalos.pkg.tar.zst
```

### Snap

Available on the Snap Store for `amd64`, `arm64`, `armhf`, and `riscv64` architectures. The download is ~110–123 MB because the Snap carries more system libraries, and the `riscv64` build may lag behind.

```bash
sudo snap install zalos
# Allow mic & camera permissions for calls if not auto-connected:
sudo snap connect zalos:camera
sudo snap connect zalos:audio-record
```

### NixOS / Nix
```bash
nix run github:cpfriend1721994/zalos
nix profile install github:cpfriend1721994/zalos
```

### AppImage (portable, glibc ≥ 2.35)
```bash
ARCH=$(uname -m)
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*-${ARCH}\.AppImage" | head -1)
wget -O Zalos.AppImage "$URL"
chmod +x Zalos.AppImage
./Zalos.AppImage
```
The AppImage (~37 MB) bundles its own Qt 6.12.1 LTS runtime with QML AOT compilation, color emoji fallback, and slim FFmpeg 9.1 LGPL playback — zero system Qt packages required (works cleanly across Ubuntu 22.04+, Debian 12+, Fedora, openSUSE, and Arch; requires `glibc ≥ 2.35`).

More AppImage usage notes (Firejail sandboxing, updating with AppImageUpdate, menu integration with appimaged) are on the AppImage hub page: https://appimage.github.io/Zalos/


### Build from source (other distributions)
For other distributions without a prebuilt native package, use **Snap** or the portable **AppImage** above, or build from source:

Builds run in containers, so the only prerequisites are `docker` (or `podman`) with Compose and Git.

```bash
git clone https://github.com/cpfriend1721994/zalos.git
cd zalos

docker compose run --rm build
docker compose run --rm test
docker compose run --rm gui-check
docker compose run --rm package-appimage
```

The AppImage is written to `dist/`. The `.deb`, `.rpm`, `.pkg.tar.zst`, Snap and Nix packages are built by CI when a version tag is pushed. See [CONTRIBUTING.md](CONTRIBUTING.md) for the contributor workflow.


---

## 🧩 Third-party

* Qt 6.12.1 LTS ([LGPLv3](https://www.gnu.org/licenses/lgpl-3.0.html)): bundled in the AppImage, `.deb`, `.rpm` and `.pkg.tar.zst`; source at https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/ (see [Qt and FFmpeg: replace the libraries](#qt-and-ffmpeg-replace-the-libraries))
* FFmpeg 9.1, slim LGPL build ([LGPL](https://ffmpeg.org/legal.html)): loaded lazily at runtime for voice/video decoding and AAC voice recording; source at https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
* miniaudio 0.11.26 ([MIT-0 / Public Domain](https://github.com/mackron/miniaudio/blob/master/LICENSE)): header-only audio playback and capture (`third_party/miniaudio/`)
* OpenSSL 3 ([Apache License 2.0](https://www.openssl.org/source/license.html)): system library, loaded at runtime
* zlib ([zlib License](https://zlib.net/zlib_license.html)): system library
* libcurl ([curl License](https://curl.se/docs/copyright.html)): downloads pictures, files and link previews; system library, loaded at runtime (the Snap ships it)
* SQLite 3.55.0 ([public domain](https://sqlite.org/copyright.html)): local message database, built statically into `zalos` with FTS5 search (FTS3/FTS4, R*Tree and Geopoly left out)
* XZ Utils / liblzma ([public domain](https://tukaani.org/xz/)): system library
* Zstandard ([BSD 3-Clause](https://github.com/facebook/zstd/blob/dev/LICENSE)): system library, decompresses phone history sync batches and compresses offline message payloads
* Opus 1.6.1 ([BSD 3-Clause](https://opus-codec.org/license/)): call audio, bundled in `zalos-call-audio` (`engines/zcall-cpp/third_party/opus`)
* mimalloc 3.7.3 ([MIT](https://github.com/microsoft/mimalloc/blob/main/LICENSE)): memory allocator, embedded statically in `zalos` (`third_party/mimalloc/`)
* yyjson 0.13.0 ([MIT](https://github.com/ibireme/yyjson/blob/master/LICENSE)): fast JSON parser for bulk backup and manifest paths (`third_party/yyjson/`)
* ankerl::unordered_dense 5.5.0 ([MIT](https://github.com/martinus/unordered_dense/blob/main/LICENSE)): flat hash tables for internal model indexes (`third_party/unordered_dense/`)
* libjxl 0.13.0 ([BSD 3-Clause](https://github.com/libjxl/libjxl/blob/main/LICENSE)): decodes JPEG XL (`.jxl`) images; linked statically into the `kimg_jxl` plugin
* KDE kimageformats 6.33.0, JPEG XL plugin `kimg_jxl` ([BSD 2-Clause](https://invent.kde.org/frameworks/kimageformats)): built against Qt 6.12.1, loaded by Qt's image reader; the only JPEG XL library file in the AppImage, `.deb`, `.rpm` and `.pkg.tar.zst`
* libjxl dependencies: Highway ([Apache 2.0](https://github.com/google/highway/blob/master/LICENSE)), Brotli ([MIT](https://github.com/google/brotli/blob/master/LICENSE)), skcms ([BSD 3-Clause](https://github.com/google/skcms/blob/master/LICENSE)); Highway 1.4.0, Brotli 1.2.1 and skcms are built into the plugin
* OpenH264 ([BSD 2-Clause](https://github.com/cisco/openh264/blob/master/LICENSE)): video calls; not bundled in the `.deb`, `.rpm`, `.pkg.tar.zst` or AppImage (the system copy is used), while the Snap ships `libopenh264-8`
* libpulse ([LGPL 2.1 or later](https://gitlab.freedesktop.org/pulseaudio/pulseaudio/-/blob/master/LICENSE)): audio I/O, loaded dynamically at runtime via `miniaudio` (with ALSA fallback) and the call engine
* Noto Sans ([SIL Open Font License 1.1](https://openfontlicense.org/)): interface font, `assets/fonts/`
* Twemoji ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)): emoji art of the colour emoji fallback `assets/fonts/TwemojiMozilla.ttf` (Twemoji 17.0.3 from jdecked/twemoji, COLR v0 built with Mozilla's twemoji-colr tooling)
* ICU 73 (`libicu*.so.73`, shipped by Qt 6.12.1): [Unicode-3.0 / ICU license](https://www.unicode.org/license.txt)
* libxcb, xcb-util and libXext modules (MIT): bundled with Qt; `x86_64` packages ship GLib 2.90.3 (`libglib-2.0`, `libgthread-2.0`, LGPL-2.1 or later)
* All third-party components, their versions and full license texts: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The license texts are installed in `/usr/share/licenses/zalos/`.

### Qt and FFmpeg: replace the libraries

Qt 6.12.1 and FFmpeg 9.1 are LGPL libraries. They are separate shared-library files, so you can replace them with your own builds of the same versions (Qt 6.12.x, FFmpeg 9 ABI). QML AOT code depends on the Qt minor version, so a replacement must be Qt 6.12.x.

* `.deb`: libraries in `/usr/lib/zalos/qt6/lib/`, plugins in `/usr/lib/zalos/qt6/plugins/` (root needed to write)
* `.rpm`: libraries in `/usr/lib64/zalos/qt6/lib/`
* `.pkg.tar.zst` (Arch): libraries in `/usr/lib/zalos/qt6/lib/`
* AppImage: run `./Zalos-<version>-x86_64.AppImage --appimage-extract`, replace the files in `squashfs-root/usr/lib/qt6-fallback/lib/`, then start the app with `squashfs-root/AppRun`

Sources: [Qt 6.12.1](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/) and [FFmpeg 9.1](https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz).

## 🤝 Contributing

Contributions are welcome. Please read the [Contributing Guidelines](CONTRIBUTING.md) and
[Code of Conduct](CODE_OF_CONDUCT.md) before opening a pull request.

---

## 📄 License

Distributed under the **MIT License**. See [LICENSE](LICENSE).
