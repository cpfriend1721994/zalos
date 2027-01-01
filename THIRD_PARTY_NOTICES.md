# Third-Party Notices

Zalos is released under the MIT License (see `LICENSE`). The packages (`.deb`, `.rpm`, AppImage, Snap, Flatpak, Nix) also ship the third-party components below. Each component keeps its own license. Full license texts are installed with the package in `/usr/share/licenses/zalos/` (the `licenses/` folder of this repository).

## Components shipped in the packages

| Component | Version | License | Shipped as | Copyright / source |
| :--- | :--- | :--- | :--- | :--- |
| Qt (QtBase, QtDeclarative, QtImageFormats, QtSvg, QtWayland) | 6.12.1 | LGPL-3.0-only | `usr/lib/zalos/qt6/` (`LICENSE.Qt-LGPLv3`) | Copyright (C) The Qt Company Ltd. and other contributors. Source: https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/ |
| FFmpeg (libavcodec, libavformat, libavutil, libswresample, libswscale; slim LGPL build, loaded lazily via `dlopen`) | 9.1 | LGPL-2.1-or-later | `usr/lib/zalos/qt6/lib/` | Copyright (c) the FFmpeg developers. Source: https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz |
| miniaudio | 0.11.26 | MIT-0 / Public Domain | `usr/bin/zalos` (header-only, bundled in `third_party/miniaudio/`) | Copyright (c) David Reid (`mackron/miniaudio`) |
| ICU (libicuuc, libicui18n, libicudata) | 73 (as shipped in Qt 6.12.1) | ICU License / Unicode-3.0 | `usr/lib/zalos/qt6/lib/` | Copyright (c) 2016 and later Unicode, Inc. and others |
| libxcb, xcb-util modules (cursor, icccm, image, keysyms, randr, render, render-util, shape, shm, sync, util, xfixes) and libXext | 1.15 (Ubuntu 24.04 builder) | MIT | `usr/lib/zalos/qt6/lib/` | Copyright (C) the X Consortium and the XCB project authors |
| GLib 2.90.3 (libglib-2.0, libgthread-2.0; x86_64 packages only) | 2.90.3 | LGPL-2.1-or-later | `usr/lib/zalos/qt6/lib/` | Copyright (C) the GLib team and contributors. Source: https://download.gnome.org/sources/glib/2.90/glib-2.90.3.tar.xz |
| SQLite (amalgamation in `third_party/sqlite/`, pinned by `VERSION`) | 3.55.0 | Public domain | `usr/bin/zalos` (static) | https://www.sqlite.org/copyright.html |
| PCRE2 (inside Qt Core, Qt-bundled) | 10.49 | BSD-3-Clause with PCRE2 exception; BSD-2-Clause (JIT) | `usr/lib/zalos/qt6/lib/libQt6Core.so.6` | Copyright (c) 1997-2024 University of Cambridge and contributors |
| libwebp (inside `libqwebp.so`, Qt-bundled) | Qt 6.12.1 build | BSD-3-Clause | `usr/lib/zalos/qt6/plugins/imageformats/` | Copyright (c) Google Inc. |
| KDE kimageformats JPEG XL plugin (`kimg_jxl.so`, decode only) | 6.33.0 | BSD-2-Clause | `usr/lib/zalos/qt6/plugins/imageformats/` | Copyright (c) KDE contributors. Source: https://download.kde.org/stable/frameworks/6.33/kimageformats-6.33.0.tar.xz |
| fcitx5-qt (`libfcitx5platforminputcontextplugin.so`, Qt input-method plugin) | 5.1.17 | BSD-3-Clause | `usr/lib/zalos/qt6/plugins/platforminputcontexts/` | Copyright (c) the fcitx5-qt authors. Source: https://github.com/fcitx/fcitx5-qt |
| libjxl (JPEG XL, static in `kimg_jxl.so`) | 0.13.0 | BSD-3-Clause | `kimg_jxl.so` | Copyright (c) the JPEG XL Project Authors |
| Highway (static in `kimg_jxl.so`) | 1.4.0 | Apache-2.0 | `kimg_jxl.so` | Copyright (c) the Highway Project Authors |
| Brotli (static in `kimg_jxl.so`) | 1.2.1 | MIT | `kimg_jxl.so` | Copyright (c) the Brotli Authors |
| skcms (static in `kimg_jxl.so`) | commit pinned in `packaging/common/build-libjxl.sh` | BSD-3-Clause | `kimg_jxl.so` | Copyright (c) Google Inc. |
| Opus (static in `zalos-call-audio`) | 1.6.1 | BSD-3-Clause | `usr/libexec/zalos/zalos-call-audio` | Copyright 2001-2023 Xiph.Org, Skype Limited, Octasic, Jean-Marc Valin, Timothy B. Terriberry, and others (`licenses/opus-COPYING.txt`) |
| Zalos call engine (`zcall-cpp`) | in this repository | BSD-3-Clause | `usr/libexec/zalos/zalos-call`, `zalos-call-audio` | Copyright (c) 2024-now doandat943 and Việt Nam Linux Family (`zcall-cpp.LICENSE`) |
| Noto Sans (family renamed to "Zalos Noto Sans" by Zalos, without the scripts Zalos does not use) | 2.015 | OFL-1.1 | `usr/share/zalos/fonts/NotoSans-*.ttf`, `usr/share/zalos/fonts/NotoSans-OFL.txt` | Copyright 2022 The Noto Project Authors. Source: https://github.com/notofonts/latin-greek-cyrillic |
| Material Icons and Material Symbols (interface icon outlines, some modified by Zalos) | — | Apache-2.0 | `usr/bin/zalos` (in `src/core/platform/icon_paths.cpp`) | Copyright Google LLC. Source: https://github.com/google/material-design-icons |
| Noto Sans, Noto Sans CJK, Noto Sans Thai, Noto Sans Lao, Noto Sans Khmer (letter outlines of the language icons) | — | OFL-1.1 | `usr/bin/zalos` (in `src/core/platform/icon_paths.cpp`) | Copyright 2022 The Noto Project Authors; Copyright 2014-2021 Adobe (Noto Sans CJK) |
| Twemoji Mozilla (COLR v0 emoji font, Twemoji emoji art) | Twemoji 17.0.3 (`jdecked/twemoji`), COLR built with `mozilla/twemoji-colr` 0.7.0 tooling; modified by Zalos: joined emoji also match without U+FE0F | CC-BY-4.0 (art); Apache-2.0 (font build code) | `usr/share/zalos/fonts/TwemojiMozilla.ttf`, `usr/share/zalos/fonts/TwemojiMozilla-CC-BY-4.0.txt` | Copyright 2014–2021 Twitter; 2022–present Jason Sofonia & Justine De Caires (`jdecked/twemoji` LICENSE) |
| mimalloc | 3.7.3 | MIT | `usr/bin/zalos` (static, bundled in `third_party/mimalloc/`) | Copyright (c) 2018-2026 Microsoft Corporation, Daan Leijen (`third_party/mimalloc/LICENSE`) |
| yyjson | 0.13.0 | MIT | `usr/bin/zalos` (static, bundled in `third_party/yyjson/`) | Copyright (c) 2020 YaoYuan `<ibireme@gmail.com>` (`third_party/yyjson/LICENSE`) |
| ankerl::unordered_dense | 5.5.0 | MIT | `usr/bin/zalos` (header-only, bundled in `third_party/unordered_dense/`) | Copyright (c) 2022 Martin Leitner-Ankerl (`third_party/unordered_dense/LICENSE`) |

Qt also bundles further third-party code inside its own libraries. Their licenses are listed in Qt's `qt_attribution.json` files, in `src/3rdparty/` of the Qt 6.12.1 source (https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qtbase-everywhere-src-6.12.1.tar.xz).

## Libraries required from the system (not shipped)

These libraries are loaded from the host at run time. They are not in the packages:

- FreeType (`libfreetype.so.6`; FTL or GPL-2.0-only, at your option)
- zlib (`libz.so.1`; zlib license)
- OpenSSL (`libssl`, `libcrypto`; Apache-2.0), used by crypto and the Qt TLS backend
- libcurl (`libcurl.so.4`; curl license, MIT-style), loaded at run time to download pictures, files and link previews; the Snap ships Ubuntu's `libcurl4t64`
- GLib (`libglib-2.0.so.0`; LGPL-2.1-or-later; aarch64 packages only, x86_64 packages ship GLib 2.90.3), Mesa / libGL / libEGL, libxkbcommon, PulseAudio / ALSA (loaded dynamically by `miniaudio` and `zalos-call-audio`), fontconfig, D-Bus, Wayland client libraries
- OpenH264 (`libopenh264`; Cisco BSD-2-Clause binary, loaded only when the user installs it)

## LGPL components: source and replacement

Qt 6.12.1, FFmpeg 9.1 and GLib are used under the GNU Lesser General Public License. The shared libraries are separate files in the package, so you can replace them with your own builds that use the same ABI:

- Source code of Qt 6.12.1: https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/
- Source code of FFmpeg 9.1: https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
- Source code of Zalos: https://github.com/cpfriend1721994/zalos

Full texts: `licenses/LGPL-3.0-only.txt` and `licenses/LGPL-2.1-or-later.txt`. How to replace a library is described in `README.md` (section "Qt and FFmpeg: replace the libraries").

## License texts

The license texts used above are installed in `/usr/share/licenses/zalos/licenses/`:

- `LGPL-3.0-only.txt`, `LGPL-2.1-or-later.txt`
- `Apache-2.0.txt`, `MIT.txt`, `BSD-2-Clause.txt`, `BSD-3-Clause.txt`
- `OFL-1.1.txt`, `Unicode-3.0.txt`, `PCRE2-exception.txt`, `opus-COPYING.txt`

The copyright lines in the tables above come from each upstream project. Refer to the license file in each upstream source tree for the complete notice.
