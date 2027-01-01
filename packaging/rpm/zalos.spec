%global debug_package %{nil}
%global _binary_payload w9.xzdio
%undefine _include_minidebuginfo
%undefine _include_gdb_index
%global _find_debuginfo_dwz_opts %{nil}

Name:           zalos
Version:        1.8.4
Release:        1%{?dist}
Summary:        Native Qt6 (C++/QML) messaging client for Zalo on Linux
License:        MIT AND BSD-3-Clause AND BSD-2-Clause AND Apache-2.0 AND OFL-1.1 AND LGPL-2.1-or-later AND LGPL-3.0-only AND Unicode-3.0
URL:            https://github.com/cpfriend1721994/zalos
Source0:        %{name}-%{version}.tar.gz

%global __provides_exclude_from ^%{_libdir}/%{name}/(qt6)/.*$
%global __requires_exclude_from ^%{_libdir}/%{name}/(qt6)/.*$
%global __requires_exclude ^libQt6.*$|^libicu.*$

BuildRequires:  cmake >= 3.22
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  pkgconf-pkg-config
BuildRequires:  openh264-devel
BuildRequires:  zlib-devel
BuildRequires:  openssl-devel
BuildRequires:  xz-devel
BuildRequires:  libzstd-devel
BuildRequires:  desktop-file-utils

Requires:       mesa-libGL
Requires:       mesa-libEGL
Requires:       fontconfig
Requires:       freetype
Requires:       dbus-libs
Requires:       libxkbcommon
Requires:       libxkbcommon-x11
Requires:       libwayland-client
Requires:       libwayland-cursor
Requires:       libwayland-egl
Requires:       openssl-libs
Requires:       libcurl.so.4()(64bit)
Requires:       xz-libs
Requires:       zlib
Requires:       libzstd
Requires:       libbrotli
Requires:       libdrm
Requires:       libicu
Requires:       pulseaudio-libs
Requires:       libXext
Requires:       libXrandr
Requires:       krb5-libs
Recommends:     openh264

%description
Zalos is an open-source, high-performance native messaging client
for Zalo on Linux built with Qt6 (C++ and QML). It supports Wayland
and Xorg seamlessly, integrates with GTK and Qt desktop environments, and
includes native cryptographic verification for E2EE message synchronization.

%prep
%setup -q

%build
%ifarch aarch64
export CFLAGS="$(echo %{build_cflags} | sed 's/-g[a-z0-9=-]*//g')"
export CXXFLAGS="$(echo %{build_cxxflags} | sed 's/-g[a-z0-9=-]*//g') -g0 -DNDEBUG"
%endif
%cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DZALOS_QML_AOT=ON
%ifarch aarch64
%cmake_build -- -j5
%else
%cmake_build
%endif

%install
%cmake_install
bash packaging/common/bundle-qt6.sh /opt/qt6 %{buildroot}%{_libdir}/%{name}/qt6 %{buildroot}%{_bindir} %{buildroot}%{_libexecdir}/%{name} --build-icu-shim

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop

%files
%{_bindir}/%{name}
%{_libexecdir}/%{name}/zalos-call
%{_libexecdir}/%{name}/zalos-call-audio
%{_libdir}/%{name}/qt6
%license %{_datadir}/licenses/%{name}/zcall-cpp.LICENSE
%license %{_datadir}/licenses/%{name}/LICENSE
%license %{_datadir}/licenses/%{name}/THIRD_PARTY_NOTICES.md
%license %{_datadir}/licenses/%{name}/licenses/*
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg
%{_datadir}/metainfo/io.github.cpfriend1721994.zalos.metainfo.xml
%{_datadir}/%{name}/fonts/TwemojiMozilla.ttf
%{_datadir}/%{name}/fonts/NotoSans-Regular.ttf
%{_datadir}/%{name}/fonts/NotoSans-Italic.ttf
%{_datadir}/%{name}/fonts/NotoSans-Medium.ttf
%{_datadir}/%{name}/fonts/NotoSans-SemiBold.ttf
%{_datadir}/%{name}/fonts/NotoSans-SemiBoldItalic.ttf
%{_datadir}/%{name}/fonts/NotoSans-Bold.ttf
%{_datadir}/%{name}/fonts/NotoSans-BoldItalic.ttf
%license %{_datadir}/%{name}/fonts/NotoSans-OFL.txt
%license %{_datadir}/%{name}/fonts/TwemojiMozilla-CC-BY-4.0.txt

%changelog
* Fri Jan 01 2027 Zalos Team <dev@zalos.local> - 1.8.4-1
- Remove a chat from a label when it is unticked and saved.
- Apply a confirmed group action to the group it was started from.
- Reuse video picture memory and refresh the window once when the theme changes.
- Resize the chat list by dragging its edge and follow the system setting for reduced animations.

* Thu Dec 31 2026 Zalos Team <dev@zalos.local> - 1.8.3-1
- Keep the chat in place after a call instead of scrolling up and loading older messages.
- Carry the speed on when swiping again on a touchpad.
- Leave typed smileys that Zalo on the computer does not convert as text.

* Wed Dec 30 2026 Zalos Team <dev@zalos.local> - 1.8.2-1
- Scroll the chat and the chat list by the same distance for every wheel notch, without a long glide.
- Scroll faster with a touchpad on Wayland and keep moving after the fingers are lifted.

* Tue Dec 29 2026 Zalos Team <dev@zalos.local> - 1.8.1-1
- Fix QR sign-in staying on the confirmation screen after confirming on the phone.
- Support building with FFmpeg 6.1 and report a missing or older FFmpeg at configure time.
- Download files and pictures that Zalo moved to new servers.
- Show leaving a group as leaving, and keep formatting when sending text with one picture.
- Keep the camera connection when screen sharing stops in a group call.
- Convert voice messages to text and announce group reminders when they are due.
- Resume interrupted downloads and phone sync after a dropped connection.
- Skip alerts for messages already read on the phone, and report the own online status.
- Keep the chat list correct after large message batches; let paused media sleep and resume in place.

* Sun Dec 27 2026 Zalos Team <dev@zalos.local> - 1.8.0-1
- Major startup memory and bundle size reductions (lazy Kerberos shim, ICF, removed Qt6::QuickTemplates2).
- Unified screenshot preview inside the photo and video viewer.
- Drag over the text of a message to copy just a part of it; double-click picks a word.
- Scheduled messages wait for the network and can be sent again when they fail.
- Keep unsent pictures and files with their chat; paste table cells as text; pause sound when locked.
- Keep the microphone off on hold; safer backups and clearer phone sync results.

* Fri Dec 25 2026 Zalos Team <dev@zalos.local> - 1.7.4-1
- Stop redrawing the window without need while reading older messages.

* Fri Dec 25 2026 Zalos Team <dev@zalos.local> - 1.7.3-1
- Show who reacted in a small menu right above the reactions, on hover or click.
- Forward a whole album; view and draw on a waiting picture before sending.
- Keep tags in single photo captions; less memory in open chats.
- Simpler settings pages; optionally open the last chat at startup.
- Reload pictures that failed on a weak network; keep the window size after clicking a notification.
- Give memory back after a minute without use, also with the window open.
- Less memory for rounded pictures, avatars and conversation rows.

* Thu Dec 24 2026 Zalos Team <dev@zalos.local> - 1.7.2-1
- Translate photo captions, video captions and link messages.
- Switching back to a conversation left at the bottom returns to its newest message.
- Notice a lost network sooner while a VPN stays up; less memory for hidden interface parts and viewed pictures.
- Lighter chat scrolling; no black band on the ended call screen; actions on just-sent messages.

* Wed Dec 23 2026 Zalos Team <dev@zalos.local> - 1.7.1-1
- Release graphics memory while the window is hidden (hardware acceleration), smaller texture atlas and fewer mipmaps.
- More visible jump-to-latest button, calmer pinned message bar, timestamped screenshot and edited photo file names.

* Sun Dec 20 2026 Zalos Team <dev@zalos.local> - 1.7.0-1
- Optional system SQLite via ZALOS_SYSTEM_SQLITE (off by default; the bundled SQLite stays the default).

* Sun Dec 20 2026 Zalos Team <dev@zalos.local> - 1.6.5-1
- Chat scroll state, message row layout data, link text and extra data cached per message; composer send, message menu and conversation switch moved to the core.

* Sat Dec 19 2026 Zalos Team <dev@zalos.local> - 1.6.4-1
- Offline data is fully written when the app closes; shutdown always waits for the sync worker (PR #91).

* Fri Dec 18 2026 Zalos Team <dev@zalos.local> - 1.6.3-1
- Lower chat and idle memory usage (StyledText message bubbles, avoid duplicate photo caching, smaller cacheBuffer and raw cache cap, trim when minimized).

* Thu Dec 17 2026 Zalos Team <dev@zalos.local> - 1.6.2-1
- Conversation info can delete a chat's history, like Zalo PC (#85).
- Copy group link moved to the chat header, next to search.
- Storage settings list saved media per chat and clear several chats' saved data at once; messages are kept (#85).

* Wed Dec 16 2026 Zalos Team <dev@zalos.local> - 1.6.1-1
- Smoother chats: out-of-order confirms, deletions and edits update only the affected rows; search uses a time index.
- Tooltips and message parts load only when needed; chat, call and conversation info screens split into lazy parts.
- Fixed data from a previous account after signing out, early success notices, and screen-share temporary files.

* Tue Dec 15 2026 Zalos Team <dev@zalos.local> - 1.6.0-1
- Group management and community improvements, seen-by backup preservation, theme upgrades, and chat performance and layout fixes.

* Mon Dec 14 2026 Zalos Team <dev@zalos.local> - 1.5.5-1
- No more crashes when downloading media or link previews from old or broken servers; failed media is retried once (#82).
- Pictures, files and link previews download through libcurl; the package now requires it.
- Group description changes from other devices show at once with a notice in the chat.
- Label menu on the rail, Conversation bar settings tab and label icons in the chat list.
- Group description editing, group actions by role and disappearing messages in Conversation info.
- Profile-style contact card, profile cover, QR code sharing; Add to groups and Share contact card in the chat header.
- Photo collage for photos sent together; group chat rows show who is typing.
- Fixed font picker names, one-line message box hint and forwarding memory use.
- Lower memory at start-up; notification sounds play through the system sound player.

* Sun Dec 13 2026 Zalos Team <dev@zalos.local> - 1.5.4-1
- Touch screens: long-press menus, swipe to reply, swipe chat rows for pin, mute and archive, pinch to zoom images, bottom-sheet menus in narrow windows.
- Personal QR codes: show, copy, save or share your QR code, and open other people's QR links.
- Contacts tabs for Official accounts, Strangers and deleted accounts.
- Forward a message to several chats at once; recall shows a 3-second undo countdown.
- Keyboard focus moves between the chat list and the conversation with Left, Escape and Up (#81).
- The monochrome tray icon is a symbolic Z that follows the panel colours.
- Compute several list labels and counts natively; typed row views replace untyped data.

* Sat Dec 12 2026 Zalos Team <dev@zalos.local> - 1.5.3-1
- Monochrome tray icon is now a plain Z mark, without the round background.
- Section and linked-device icons are round and use the theme accent colour.
- Opening a conversation with the mouse moves keyboard focus to the list, so arrow keys scroll it.


* Fri Dec 11 2026 Zalos Team <dev@zalos.local> - 1.5.2-1
- Add a monochrome tray icon option that follows the light or dark interface.
- Pin GitHub Actions to commit SHAs, and update the security policy and repository settings.

* Thu Dec 10 2026 Zalos Team <dev@zalos.local> - 1.5.1-1
- Fix recalls so only the original sender in the same conversation can recall a message; fix unread counts with phone-only message IDs; roll back failed backup imports.
- Keep group history requests, QR login and login-info errors from stalling; fix sound playback freezes and duplicate sounds.
- Move sound playback, package detection, media copies, avatar encoding and sync metadata decoding off the interface thread; cap poll, broken-media and removed-message caches.
- Fix call controls keyboard access and interface-scale layout; remove unused code; drop the QML design support plugin from the bundle.
- Raise QML AOT coverage to 99.07 %.

* Wed Dec 09 2026 Zalos Team <dev@zalos.local> - 1.5.0-1
- Move the bundled runtime to Qt 6.12.1 LTS with FFmpeg 9.0.2, libva and fcitx5-qt 5.1.17; ship the LICENSE, third-party notices and LGPL texts.
- Add customizable outgoing call ringback with custom audio files and auto-preview (#70), new-owner picker when leaving a group as owner, Telegram-style right-click Formatting submenu, dedicated top formatting bar for 1-row chat, right-click Save bank account on bank cards, and 6-provider map selection (Google Maps, Apple Maps, OpenStreetMap, HERE WeGo, Waze, Vietmap) in Chat settings and location menus.
- Improve file message cards (separate Download/Open/Folder buttons, 2-line wide filenames with hover tooltip, expanded file-type badges), widen font picker by 1.5x, align semantic icons across views, and fix Navigation bar toggle alignment.
- Optimize memory usage, startup/database overhead, scrolling smoothness, and QML AOT compilation (98.98%).
- Fix MediaArchive startup SSL crash loop (#69) and 11 async shutdown crash risks.
- Fix birthday update format, color emoji on reaction jump button, automatic/manual retry for newly uploaded mobile photos, silent-leave wrapping, read-only left groups with Delete conversation, Linked devices badge, bank card echo revert/holder display/width, two-view Bank accounts modal with flat logos and QR popup, loading/placeholder flashes across views, first-open draft restoration, and media viewer video retry.

* Tue Dec 08 2026 Zalos Team <dev@zalos.local> - 1.4.5-1
- Add 5% interface scale slider (80%-150%), dedicated Navigation bar tab with 4 label tag themes, and smart name/phone/@username search (related to #67).
- Add Zalos window, chat-area, and screen-region screenshot studio with blur redaction, crop, and styled-frame preview.
- Add friend request notifications/badges, 2-way synced Priority/Other inbox with Other unread badge, media viewer retry, visual message box previews, and redesigned Security settings with linked devices.
- Fix dark/system theme button and selection contrast, Received tab layout, friend-accepted notices, photo URL/path leaks, and .ubuntu24.04 .deb release naming (fixes #68).

* Mon Dec 07 2026 Zalos Team <dev@zalos.local> - 1.4.4-1
- System theme gives every button type the desktop palette; danger buttons keep Zalos red.
- Label and conversation filter menus open on hover, fit long labels at any zoom and stay in the window.
- Group calls show as call cards; recalled messages, chat status and special notices follow the app language.
- Friend requests show counts per tab and refresh without a Reload button; switching categories no longer closes the app.
- Message and ringtone pickers have a preview button; poll voters view redesigned.
- Clear and delete buttons use filled red; send buttons use filled blue.
- Start sync beside its description; auto-save switches in backup order; storage sections reordered.
- Default like reaction shows in colour again; emoji search hint and filter tabs fit at 125 % and 150 % zoom.

* Sat Dec 05 2026 Zalos Team <dev@zalos.local> - 1.4.3-1
- Show the message and ringtone sound lists in Settings › Notifications again.

* Sat Dec 05 2026 Zalos Team <dev@zalos.local> - 1.4.2-1
- Fix startup inside Firejail and with QML_DISABLE_DISK_CACHE set.
- Keep scheduled messages on sign-out and the live database untouched during PC backup import.
- Stay paused after Zalo is opened elsewhere; keep unread sync and group history loading.
- Apply graphics changes on restart and fix --check-deps.
- Fix the search shortcut on the lock screen, profile online status and other interface issues.
- Confirm unfriend, report, Community upgrade and catalog deletes; check reminder dates.
- Keep sound previews and chat history loading per chat; release memory from Mark as read.
* Fri Dec 04 2026 Zalos Team <dev@zalos.local> - 1.4.1-1
- Open zalo:// and zalo.me links in Zalos.
- Fix the Add member button in group chats.
- Fix a grey flash when opening a chat in the dark theme.
- Preview the desktop's real colours on the System theme card.
- Compile more of the interface ahead of time and drop the unused QtCore QML module.
* Thu Dec 03 2026 Zalos Team <dev@zalos.local> - 1.4.0-1
- Add a hover reaction bar on messages like Zalo PC.
- Scrub recalled message content from local storage and backups, and discard stale in-flight media downloads.
- Move source baseline to Qt 6.8 LTS and C++20, modularize session and settings code, and parallelize system tests.
- Bundle Qt 6.11.3, FFmpeg 7.1.6 and a JPEG XL decoder built from libjxl 0.13.0.
* Wed Dec 02 2026 Zalos Team <dev@zalos.local> - 1.3.6-1
- Keep welcome buttons from overlapping at larger interface sizes.
- Wrap long labels in Settings, Contacts and Conversation info instead of cutting them off.
- Size drop-down lists to their longest option.
- Add right-click actions (open, reply, forward, copy) to message search results.
- Pause, resume, seek and stop voice messages from media keys and the desktop media widget (MPRIS).
- Reply to the previous or next message with Ctrl+Up and Ctrl+Down.
- Read the current Zalo Web API version at sign-in and use Zalo's current QR sign-in flow, including the second scan.
- Retry downloads and synced phone history batches whose last write fails, instead of keeping them as complete.
* Tue Dec 01 2026 Zalos Team <dev@zalos.local> - 1.3.5-1
- Keep the most recent stickers in the local cache when it is full.
- Match compact chat layout breakpoints to the chat list at scaled interface sizes.
* Mon Nov 30 2026 Zalos Team <dev@zalos.local> - 1.3.4-1
- Show new versions in a banner above the chat list with release notes, progress and restart.
- Bundle Qt wayland-decoration-client plugins so GNOME Wayland keeps window buttons and resize borders (#26); add an optional Zalos window frame.
- Bundle the fcitx5 Qt input plugin in .deb and AppImage packages (#27).
- Show member photo collages for groups in profiles; add a clear button to search boxes.
- Fix the Snap package failing to start and make "Start with system" work in Snap.
- Keep chat list labels and badges at full size and shorten long labels (#24); fix group call audio, video and invitee tiles.
- Add live internal interface scaling (110% included, default 100%) without restart with crisp icons and avatars, OKLab surface separation for dark system themes, and WCAG contrast improvements (#25).
- Manage `cache/videos` in StorageManager, auto-save incoming/synced media locally per account, and add checksum-verified `.zbak` Data Export/Import (#23).

* Sat Nov 28 2026 Zalos Team <dev@zalos.local> - 1.3.3-1
- Add a phone-style layout for narrow and short windows (screen tiles down to 360x420): the chat fills the window, header and composer tools move into a More menu, conversation info and Settings open full window, and video call split view stacks vertically.
- Render icons, avatars, badges and rounded image masks sharply across all scales; draw concentric antialiased online/offline status dots centered at fractional scales (90%, 125%); redraw :v as a 3D glossy vector matching the original and rendered 1:1 at every pixel size; balance inline (16/19/23 vs 14/17/20 px) and jumbo 1-3 (44/36/32 vs 40/33/29 px) emojis and :v with consistent color emoji fallback; and keep confirmation dialogs inside narrow windows.
- Read prefixed and text-typed mute ids and ignore error mute replies; show clear labels for quoted media; retry server info in the newer signed format when it fails.
- Lock on sleep, skip idle lock during calls, keep failed passcode attempts across restarts, add Forgot passcode (sign out) and Esc/mouse Back/touchpad swipe back to return to the chat list in narrow windows, and keep Esc and shortcuts scoped when dialogs are open.
- Add multi-select (copy/forward/delete), photo albums, a GIF tab, Important/Urgent messages, admin delete for everyone, mark as read (including "Mark as read" in the tray menu when unread messages exist), @ mention badge and jump, undo for deleting a conversation, keyboard shortcuts sheet (Ctrl+/), and floating date while scrolling.
- Improve voice messages (seek, speed, autoplay next), resume reading position, drag and drop into the attachment tray, file download progress with Save as and download folder setting, stable media sizes, refreshed login/account menu/empty states, consistent text sizes, screen reader labels, and an offline tray icon (removing the light/dark mode toggle from the tray menu).
- Fix phone history import contact lookups (sequential batches, #20) and indexed expiry lookup (#19), close notifications of recalled messages, fix the dock badge and autostart under Flatpak, and hide chat list previews with anti-peeking.
- Harden security: block peer links/files from reaching local files, restrict link opening to web/mail/phone, enforce HTTPS-only sign-in cookies, bound call video frame sizes, keep call engine keys private, and require checksum verification in a private folder for updates.
- Check for updates automatically (off / every launch / daily / weekly) with optional automatic install, replacing the manual check button; settings rows use one card style.
- Fix cancelled screenshots being sent, merge settings into one file (migrated once), reset more state on sign-out, and speed up message merging, list updates, database startup and call media packets.
- Show search results in Chats / Contacts & groups / Messages tabs, add a result list to search inside a chat, open found messages with the same outline and a single blink, match message actions (reactions, reply, forward, copy, menu) to each message type, and add scroll bars to every scrolling list.
- Disable bundled libopus intrinsics on 32-bit ARM builds.

* Thu Nov 26 2026 Zalos Team <dev@zalos.local> - 1.3.2-1
- Add Settings > Chat Settings (chat background & default quick emoji), tray menu notifications toggle and Settings entry, and 80%-150% interface scale.
- Use the SQLite partial indexes for client message id lookups so large phone history imports stay fast.
- Decompress Sync v2 zstd batches without a content size (iOS) with a bounded streaming decoder.
- Accept the --force-sync-v2 debug flag at startup.

* Wed Nov 25 2026 Zalos Team <dev@zalos.local> - 1.3.1-1
- Fix app restart (e.g. toggling hardware acceleration) leaving the previous instance running in the system tray and spawning a duplicate app and status bar icon.
- Import text messages, group polls and recalled messages from phone history sync; reprocessing an existing history no longer duplicates messages.
- Add middle-click autoscroll, faster mouse wheel and touchpad scrolling, and a refreshed linked-devices list in Settings.
- Keep expired photo and video placeholder icons and hover actions visible when several are shown together.

* Tue Nov 24 2026 Zalos Team <dev@zalos.local> - 1.3.0-1
- Wire zBusiness Tools to live server APIs (business profile lookup, product catalog & item CRUD, and auto-reply rules) alongside existing quick-message shortcuts.
- Add Zalo-style OpenStreetMap tile preview cards with sender avatar pins for shared location messages and fix wide panoramic image sizing/aspect fit.
- Persist labels in SQLite offline cache for instant startup display, fix navigation rail label rendering and hover stability, and fix desktop System Theme colors and KDE/GNOME font detection.
- Improve narrow-window (480x440+) responsive layouts, modal Esc/keyboard navigation, DPR image decoding bounds, media-run capping, async sound/clipboard handling, and bundle Qt 6.8.3 LTS with QML AOT compilation cleanly.
- Fix the UI font falling back to the emoji font when the desktop font is missing (Noto Sans fallback, bundled under OFL), links that failed to open or were not clickable, and zBusiness catalog error 113.
- Use native portal file dialogs instead of Qt Quick Dialogs and the system SQLite for the bundled SQL driver; RPMs are now repackaged from the Ubuntu 24.04 build.

* Mon Nov 23 2026 Zalos Team <dev@zalos.local> - 1.2.10-1
- Fix being stuck on "Connecting to server" with WebSocket error 501 on Qt 6.4 (the realtime URL now always has a "/" path).
- Fix a crash in rounded images when the device pixel ratio changes on Wayland.
- Stop the AppImage from falling back to the bundled Qt after a normal exit (--version, --check-deps, second instance).
- Fix the chat jumping back to the bottom while scrolling up as photos load or messages arrive.
- Start in English until a language is chosen and save the language picked on the sign-in screen.
- Use the system Qt in the AppImage only from 6.4 to 6.12.
- Keep 1-1 call relay servers alive while ringing, recover audio across Wi-Fi/VPN changes or P2P drops (ChangeAddress, P2P stop, multi-ROC SRTP fallback, packet deduplication, jitter buffer reset), and add an Auto/Manual microphone gain toggle in the call device menu.
- Improve Sync v2 phone history transfer with two-phase conversation/message batches, idle-phone wake-up (cmd 592), and quote/mention/TTL metadata, plus group_poll host fallback and quote reply owner/cliMsgId normalization.
- Fix missing images when opening conversations after reading photo+text sequences on mobile (getrecentv2-to-getoldv2 chaining, stringified/alternate chat.photo parsing, 1-1/post-login/reconnect history sync, group_cloud_message host fallback, and offline cache reparse).

* Fri Nov 20 2026 Zalos Team <dev@zalos.local> - 1.2.9-1
- Add Zalo PC-style polls: info lines for every poll event, card under the latest event, full vote dialog (single/multiple choice, change or remove votes, add options, voters per option, close and share), all creation settings with Zalo's limits, and pinned polls.
- Fix chats read on the phone staying unread (persistent per-conversation read points applied in order, get-last-seen sync after reconnect/window show/every 15 minutes).
- Fix phone history sync failing with code -1 when the phone app goes to the background after confirming.
- Fix poll votes replacing earlier choices, double votes when adding options, and the placeholder poll card; release viewer memory on close and stop caching full-size photos; fix Window attached-property QML warnings.
- Default to software rendering with automatic fallback to software when a hardware renderer fails.
- Require fewer system packages (libopus, PulseAudio and OpenH264 are recommendations; a private libopus copy is used only when the system has none), read the browser key over D-Bus, keep working without Qt Multimedia codecs, and add zalos --check-deps.

* Thu Nov 19 2026 Zalos Team <dev@zalos.local> - 1.2.8-1
- Fix call hangup not ending remote calls (clear both incoming callbacks on accept/reject/non-incoming state, pre-UI-socket hangup cancellation, sendUi flush, >4 MiB video guard, UDP EndCall on pre-answer cancel, and omitted undefined fields on group end/cancel).
- Fix group chat sidebar previews (plus desktop notifications, birthday ecards, and offline SQLite startup backfill) missing sender names with incremental updates on async profile or alias resolution.
- Fix image clicks in chat and Info Panel not opening ImageViewer; cap fetchBytes at 64 MiB and keep static WebP images non-animated.
- Optimize CPU, RAM, and I/O across Qt/QML and zcall-cpp (batched SQLite writes, off-thread >32 KiB API decrypt, P2P verification, thread_local SRTP HMAC, native YUV/NV12/YUYV camera paths, paused hidden spinners, and single-session PulseAudio probe).

* Wed Nov 18 2026 Zalos Team <dev@zalos.local> - 1.2.7-1
- Add phone history sync v2 fallback (beta, OpenSSL 3 + Protobuf + cmd 590/591), flexible libzstd linking, Qt 6.4 QML fixes, 1-1 screen sharing, PiP/tray call controls, animated GIF playback, and Wayland IME/retry hardening.

* Mon Nov 16 2026 Zalos Team <dev@zalos.local> - 1.2.6-1
- Add group invite box, friend recommendations, mutual groups, E2EE linked devices, safe link scanning, abuse reporting, Community upgrade, bank card REST APIs, and memory/image decoder hardening.

* Mon Nov 16 2026 Zalos Team <dev@zalos.local> - 1.2.5-1
- Add in-app update support (AppImage SHA-256 self-update + gh-releases-zsync, .deb/.rpm pkexec install), conversation type filter, smart mobile sync prompt, Settings About & GPU toggle restart, and 90% QML AOT coverage.

* Sun Nov 15 2026 Zalos Team <dev@zalos.local> - 1.2.4-1
- Replace pactl/pacat subprocesses with direct libpulse-simple dlopen(), bundle libopus.so.0 fallback in AppImage, and detach AppImage cleanly from launching terminals.
- Expand Emoji Picker (1,000+ emojis with scroll-all tabs), reactions (54 unique), emoticon shortcodes (86), and full Sticker catalog with live debounced search.
- Sync upstream Zalo Web API_VERSION 695, /api/cm/getrecentv2 + /api/cm/getoldv2 cloud paging, lenient profile fallback, and sendLink->sendText fallback.

* Sun Nov 15 2026 Zalos Team <dev@zalos.local> - 1.2.3-1
- Self-contained AppImage with surgical Qt 6.4 fallback, glibc 2.35 compatibility shim, dynamic host-ICU/libproxy forwarding, and zstd -22 compression (~22 MB).
- Fix Qt 6.4 QML compatibility (remove read-only AnimatedImage.sourceSize and pragma ComponentBehavior: Bound in Loader files).
- Canonical MIT LICENSE, AppStream metainfo validation, and no auto-detach in AppRun.

* Sun Nov 15 2026 Zalos Team <dev@zalos.local> - 1.2.2-1
- Release GPU scene-graph/textures on tray hide, add MADV_COLD + PR_SET_MEMORY_MERGE + GLIBC_TUNABLES, filter minimal Qt plugin path, lazily load QtMultimedia/FFmpeg and self-heal RenderGuard v2.
- Pause animations, carousel, clock and presence polling while hidden; single-shot MessageScheduler, jittered WebSocket reconnect backoff, debounced contact refresh and versioned group sync.
- Asynchronous portal theming, lazy sticker store, incremental ContactModel, virtualized group member ListView, cached C++ @mentions, split Avatar/Media RAM caches and static WebP detection.
- Streaming 64 KiB ZDB4 decryption, background-thread mobile sync & search, indexed messageTs, optimal 640x360 camera format selection, post-answer video encoding, active-only group video decode and x86_64 LTO.

* Sat Nov 14 2026 Zalos Team <dev@zalos.local> - 1.2.1-1
- Mobile history sync: transient download errors (HTTP 400/404/429/5xx, dropped connections) are retried with backoff; the download no longer logs private URLs (thanks @daiphuc).
- Call status shows the real reason (declined, no answer, unreachable, server unreachable, audio device failure); engine crash shows "lost connection".
- Chat stays where you scroll: scroll-bar and wheel scrolling are no longer pulled back to the newest message.
- Message list and sidebar update in place (no full redraw per message); avatars decode off the UI thread; smoother history loading.
- Reconnect at once after network-up or resume from suspend; stalled logins and requests time out instead of hanging.
- Large uploads and downloads stream from disk; downloads are no longer confused by files with the same name.
- My Documents has its own rail button between Messages and Contacts; the Messages button returns to your last chat.
- Chat info panel floats over the chat in narrow windows instead of hiding it.

* Wed Nov 11 2026 Zalos Team <dev@zalos.local> - 1.2.0-1
- C++ call engine (zalos-call, zalos-call-audio) is the only call engine; no Node.js or Python in calls or packages.
- Fix a crash when starting a call; lighter memory use (lazy QML pages and menus, image provider for chat media).
* Tue Nov 10 2026 Zalos Team <dev@zalos.local> - 1.1.1-1
- Native C++ browser session reader removing external Python dependency for login sessions.
- In-chat system notifications and message logs on call start and completion.
- Mention cursor repositioning and unread group mention filtering in Direct tab.
- Call overlay controls vertical centering and UI refinements.

* Mon Nov 09 2026 Zalos Team <dev@zalos.local> - 1.1.0-1
- Group voice and video calls from group chats, with participant state in the call overlay.
- My Documents thread with a built-in media/file/link browser; legacy cloud labels are migrated.
- Kiki Assistant and zBusiness tools destinations (profile, product catalog, auto reply, package).
- Official and system accounts no longer offer call, add-group or share-contact actions.
- Contacts list quick actions for voice call, video call and chat.
- Call engine always uses the bundled C++ call engine; the Settings engine picker was removed.
- Harden mobile history sync with checksum/size verification and a download stall timeout.
- Larger, anti-aliased system tray unread badge; refreshed documentation and screenshots.

* Sun Nov 08 2026 Zalos Team <dev@zalos.local> - 1.0.8-1
- Fix unread badge resurrection across restarts via dual seen dispatch and client-side fallback read points.
- High-res cover/avatar photos and layered chat background blur effect with proper layout clipping.
- Speed up aarch64 packaging on CI runners using precompiled headers, DWARF suppression, and increased concurrency.
- Fix AppImage AppStream packaging warnings and self-extract type2 runtime to protect against 504 gateway timeouts.
- Sync call engine (callee status code 160) and scope session cookies to Zalo domains.

* Sat Nov 07 2026 Zalos Team <dev@zalos.local> - 1.0.7-1
- Interactive draft attachments bar for pasted clipboard images (Ctrl+V) and multi-file queueing.
- In-app ImageViewer annotation canvas (pen, rect, arrow, text, undo, print, clipboard copy).
- Window geometry persistence, dock unread counter badge, and chat background opacity controls.
- Audio-only answering for incoming video calls, automatic IR webcam filter, and outgoing ringback tone.

* Sat Nov 07 2026 Zalos Team <dev@zalos.local> - 1.0.6-1
- Deduplicate messages by cliMsgId in MessageModel and offline.db (mobile resync duplicates) with a one-shot migration.
- Render Zalo text emoticons (:v, :)), =)), :D, :P ...) as emoji with token boundaries.
- Create the ImageViewer media player on demand so photos never initialise QtMultimedia.
- Minify the GitHub Pages site into _site/ during deployment.

* Fri Nov 06 2026 Zalos Team <dev@zalos.local> - 1.0.5-1
- Telegram Desktop-inspired memory architecture: single-buffer MessageModel, zero-RAM raw_json duplication, scaled QImageReader decode, lazy ConversationInfoPanel, and background tray memory trimming.
- Complete mobile history sync cleanup (cleanMobileSync) and 64-bit znoise resolution for mentions and quotes.
- In-app video player in ImageViewer, clickable avatars/cover photos/chat backgrounds, and reactive avatar-mode chat backgrounds.
- Fix emulated aarch64 Nix OOM (disable QML AOT on aarch64, cap build cores to 2) and silence freopen unused-result warning.

* Fri Nov 06 2026 Zalos Team <dev@zalos.local> - 1.0.4-1
- First published release: bind-mount-free CI packaging, Nix sandbox fix for emulated aarch64.
- Fix outgoing 1-1 video call camera state, early file_done race, attachment extensions, and mute sync.
- Optimize build speed and binary size across x86_64 and aarch64.
- Repoint all metadata/homepage to cpfriend1721994 and AppStream id to io.github.cpfriend1721994.zalos.

* Sat Oct 31 2026 Zalos Team <dev@zalos.local> - 1.0.0-1
- Initial Qt6 release with GTK/Qt theming, Wayland/X11 and E2EE support.

