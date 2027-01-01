# Changelog

All notable changes to **Zalos** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [1.8.4] - 2027-01-01

### Added

- **Resize the Chat List:** drag the edge between the chat list and the chat to make the list wider or narrower; Contacts uses the same width. Zalos remembers it, and a double click on the edge brings back the automatic width.
- **Paste With Formatting:** Ctrl+V in the message box now keeps bold, italic, underline, strikethrough, lists and indents when you paste from Word, Google Docs, web pages or AI chats; colours, fonts and pictures in the text are left out. Ctrl+Shift+V, or "Dán không định dạng" in the right-click menu, pastes plain text.

### Changed

- **New Shortcut for Recording:** "Ghi âm" is now Ctrl+Shift+R, because Ctrl+Shift+V pastes plain text.
- **Follows "Reduce Animations":** when animations are turned off in your system settings, Zalos no longer slides, fades or shimmers either, and the mouse wheel scrolls without gliding.
- **Interface Scale Starts at 75%:** the interface scale slider now runs from 75% to 150% in 5% steps (with 75% matching the previous 85% size and every step shifted uniformly by +10%, milestones 75% / 100% / 125% / 150%).
- **Clearer, Better-Balanced Text:** Zalos uses its built-in hinted Noto Sans unless you choose another font in Settings (never mixed with a copy installed on your computer), following your desktop's smoothing and hinting settings cleanly at every scale. Instead of ten text sizes there are seven, each with Vietnamese-safe minimums and gentler heading growth: a 13 px tier for chat previews, filter tabs, search boxes, menus, buttons, dropdowns, Settings tabs and rows, segmented choices, Info Panel section headers and compact detail rows, alongside more compact 16 px / 14 px Settings headers. Small UI controls (tabs, buttons, dropdowns, menus, checkboxes, chips, Settings rows, Info Panel quick-action captions) and read chat titles use medium weight so smaller Vietnamese text stays crisp without looking thin, while 11 px is reserved strictly for bold badges and counts. Wrapped messages have extra breathing room between lines, group sender names, group member lists and reply quotes share distinct readable colours that also match initial avatars, sender prefixes in the chat list keep their accent blue tint, and timestamps and shortcuts sit in a softer third shade.
- **Calmer Themes and Refined "Siêu tối" Dark Style:** text is no longer navy or almost pure black, and message previews, times and icons step back behind names so lists are easier to scan. Chat, pinned, selected and input backgrounds sit closer together across standard, soft and tinted light and dark styles (high-contrast palettes stay strong). The "Siêu tối" pitch-black dark style keeps its pure black rail and chat background while using smoother neutral obsidian shades for cards, inputs, pinned chats and search boxes, calmer tinted accents, and softer borders instead of harsh grey-blue blocks and stark outlines.
- **Click a Sticker to See Its Pack:** clicking a sticker in a chat now opens the pack it belongs to instead of showing it as a picture.
- **Sent GIFs Are Cleaned Up:** GIFs you send from the GIF search were kept on your computer forever. They now follow the same size and age limits as temporary videos, and Settings → "Bộ nhớ tạm" counts and clears them under "Video và GIF tạm".
- **Graphics Acceleration as Three Choices:** Settings → "Chung" → "Tăng tốc phần cứng" now lets you pick between "Tắt", "OpenGL" and "Vulkan" on one bar instead of a separate switch and list.
- **Same Look for All Search Boxes:** search boxes in Contacts, My Documents, Chat Info, group member lists and the emoji panel now match the main chat search box.
- **Cleaner Selection Bars and Bulk Menu:** when selecting several chats or messages, the bar now always shows the selected count (starting at 0) with "Hủy" right next to it and actions on the far right, and the bulk chat menu now shows icons on every row.
- **Status Beside Your Profile Picture:** a profile's status now appears to the right of the avatar without a speech-bubble icon, centered beside the picture when short and growing downward from the top of the avatar when longer.
- **Consistent Settings and Account Controls:** your name in the account menu uses the same bold text as "Công cụ zBusiness", "Lấy màu hệ thống" in Settings → "Giao diện" uses the same button style as "Đặt lại" under interface scale, "Đặt mã khóa" and "Đặt mã PIN" in Settings → "Bảo mật" use standard buttons, and the three link buttons at the bottom of Settings → "Về ứng dụng" use tinted accent buttons.
- **Bank Logo Inside QR Code & BIN on the Right:** bank transfer QR codes now place the bank's logo in the center of the QR code (with higher error correction for reliable scanning), and the bank's BIN badge aligns at the far right of the bank name row on transfer cards and previews.
- **Avatar Inside My Profile QR Code:** your profile QR code now shows your circular avatar (or initials if no photo is available) in the center.
- **More Compact Message Hover Actions:** the reply, forward and more bar that appears when pointing at a message is now a smaller rounded pill matching the size of the quick-reaction emoji button.
- **Cleaner Conversation Info Panel:** reminder preview rows use smaller text with a compact icon and only reserve space for the delete button on hover, quick-action rows sit closer together when labels fit on one line, and the member count badge on composite group avatars uses a balanced medium weight in secondary text colour.

### Removed

- **"Follow System" Font Option:** the font list in Settings already shows every font on your computer that can display Vietnamese, so the separate "Theo hệ thống" choice is removed. If you were using it, or the font you chose is no longer installed, Zalos uses its own font and Settings shows that.

### Optimized

- **Lighter Video:** videos and video calls now reuse the memory of earlier pictures instead of asking for new memory for every one, and give it back when the video or call ends.
- **Smoother Scrolling and Pointing:** a group's picture in a list no longer loads, drops and loads its members' pictures again, people lists measure their text less often while you scroll, and moving over the emoji panel redraws only the highlight.
- **Switching Between Light and Dark Once:** changing the theme refreshed the whole window two or three times. It now happens once.
- **Less Waiting in Profiles, Selections and Calls:** opening a profile again shows the large picture right away without asking Zalo for it, selecting messages no longer reads each of them from disk, and a call no longer checks every camera on each change.
- **Lighter Drawing:** finding the ready-made picture of a button, bubble or icon takes much less work each time it is drawn.
- **Search Keeps Up With Typing:** typing another letter now stops the message search for the previous text instead of letting it run to the end.
- **Simpler Code Inside:** more of the chat info panel, contacts, the emoji panel, profiles, polls and menus now runs as native code, several lists create only the part you are looking at, and code that was no longer used is gone.

### Fixed

- **Menus on Touchscreens:** in a narrow window, menus opened by touch now appear at the bottom centre of the window, where they are easy to reach, instead of where you tapped.
- **Names Starting With an Emoji:** the picture in the middle of a profile QR code and the small pictures of a group showed a broken character for names that begin with an emoji. They now show the emoji.
- **No "Seen" While Zalos Is Locked:** if Zalos locked itself with a chat still open, new messages in that chat were marked as seen, were not counted as unread and showed no notification. They now stay unread and notify you as usual, without showing who wrote or what, until you unlock.
- **Notifications Wait for the Passcode:** clicking a notification while Zalos is locked opened the chat behind the lock screen and marked it as seen. The chat now opens after you unlock.
- **Chats Can Be Removed From a Label:** unticking a chat in "Hội thoại trong thẻ" and saving said the label was updated, but the chat stayed in it. It is now removed.
- **Group Actions Stay With Their Group:** if another chat opened while Zalos was asking you to confirm disbanding or leaving a group, or removing or blocking a member, the action could go to the chat that had just opened. It now always applies to the group you started from.
- **Formatting Buttons Show What Is On:** the bold, italic, underline and strikethrough buttons above the message box now light up when the selected text already has that style.
- **Clean Edges Around Profile Pictures:** after switching the theme or font, a white or black ring could stay around the status dot, and group and personal pictures sometimes showed a stray border or coloured edge. The gap around the dot now always shows what is really behind it, also in the sidebar and on pinned, selected and hovered chats.
- **Older Sticker Packs Open Again:** "Xem bộ sticker" said a pack doesn't exist when Zalo had only taken it out of its sticker store. Zalos now shows its stickers as long as Zalo still provides them.
- **Group Calls Without a Name:** the call screen now shows "Group call" when Zalos is in English, and a group call that can't start is no longer shown as a one-to-one call.
- **Incoming Group Calls Stay in the Chat:** the "Incoming group call" line could go missing when the connection dropped and came back at that moment. And when Zalos can't join a group call, it now asks you to answer on your phone instead of saying group calls aren't supported on Linux.
- **Old Backups Can Be Restored:** a Zalos backup (`.zbak`) made by a version that didn't save reactions yet was refused. It can now be restored. Drawings in a Zalo PC backup are no longer read as voice messages when the backup gives their type only as a number.
- **Crisp Text at Fractional Scaling:** text positions now snap to physical pixels with linear texture filtering and hinted Noto Sans faces, and timestamps and call cards no longer lose their top pixel row under software rendering at 125% or other fractional display scales.
- **Coloured Text Is Readable Everywhere:** blue and red text was too dim in the dark theme, green text too pale in the light one, and grey text could get lost on a selected chat when you use your own accent color. Links, errors, drafts, "Đang hoạt động" and times now always stand out enough from what is behind them.
- **Long Sound Names Are Shown in Full:** the sound lists in Settings → "Thông báo" are now wide enough for their longest name.
- **My Documents in Narrow Windows:** the button that opens the documents view in the "My Documents" chat no longer disappears when the window is narrow.
- **Right Words for Empty Contact Lists:** empty lists of official accounts, strangers and deleted accounts no longer say that you have no friends yet.
- **"Select Conversations" Works Again:** choosing "Chọn nhiều hội thoại" from a chat's right-click menu now enters multi-select mode, and "Bỏ chọn tất cả" and bulk actions properly leave it when finished.

## [1.8.3] - 2026-12-31

### Added

- **Today in Contacts:** Contacts now opens on a new "Hôm nay" page. It shows birthdays today and in the next 7 days, your recent searches, and people you used to chat with a lot but haven't for two months. Clicking someone whose birthday is today opens the chat with a wish already typed and birthday stickers ready; nothing is sent until you send it.
- **Since When You've Been Chatting:** a profile now has a "Nhắn từ" line under the birthday, with the month of your first message and the number of messages, counted from what is saved on this computer.
- **Recall Several Messages at Once:** select your own messages and press "Thu hồi" in the bar at the bottom to take back up to 50 of them for everyone, like in Zalo on the computer. The button is available when every selected message can still be recalled.
- **Send and Receive Folders:** drop a folder on a chat, or press "…" → "Gửi thư mục", to send it in one message like Zalo on the computer, up to 800 MB. A folder someone sends you shows its name and number of files; click it and Zalos saves it next to your downloads and opens it, without replacing anything already there. Folders with unsafe contents are not unpacked.
- **Add People to a Group Call:** while hosting a group call, press the new "Thêm người" button to invite more members of the group. The list leaves out people who are already in the call or being called, and Zalos tells you when someone declines, is busy or doesn't answer.
- **Recent Searches:** click the empty search box to see the people, groups and keywords you last opened from search. Remove one or clear them all. They stay on this computer, and hidden chats never show up there.
- **See a Sticker's Pack:** right-click a sticker in a chat and choose "Xem bộ sticker" to open the pack it belongs to. You can send its stickers, or add the pack to yours or remove it.
- **Zalo AI Stickers:** if your account has AI stickers, they appear as their own section in the sticker panel. AI stickers you receive now look like stickers instead of photos.
- **Take a Screenshot From Any App:** Settings → "Chung" → "Phím chụp màn hình ở mọi ứng dụng" lets the screenshot shortcut work while you are using another app or Zalos is hidden in the tray. Your desktop asks which keys to use. The switch only appears on desktops that support it, such as recent KDE Plasma and GNOME.
- **Remove a Friend Suggestion:** press "×" next to someone in "Gợi ý kết bạn" and they leave the list right away.
- **Record as Text:** while recording from "…" → "Ghi âm", you can now choose between "Gửi bản ghi âm" and "Gửi dạng văn bản", like in Zalo on the phone. With text, press "Xong" and Zalo turns what you said into text and puts it in the message box, so you can check it before sending. Zalos remembers your choice, and you can switch while you speak. Enter finishes a recording and Esc cancels it. The choice appears only when Zalo offers speech to text for your account; the recording is then sent to Zalo to be converted, but not to the person you are chatting with.
- **Use Your Desktop's Accent Color:** Settings → "Giao diện" → "Màu nhấn" has a new "Lấy màu hệ thống" button on the right. It takes the accent color your desktop uses now and sets it as your custom color.
- **Emoji, Stickers and GIFs as Three Buttons:** Settings → "Trò chuyện" → "Biểu tượng, sticker, GIF", right below "Công cụ soạn tin", chooses between one button for all three, as before, and a separate button for each next to the message box.
- **Scroll the Emoji Bars With the Mouse Wheel:** turn the wheel or swipe the touchpad over the bar of reactions on a message to see more of them. It also works on the suggested stickers above the message box and on the sticker packs and GIF topics. The chat behind stays where it is.

### Changed

- **Settings Window Fits Its Content:** the settings window is now exactly as tall as its longest page, "Trò chuyện", and follows the interface scale, so no page needs scrolling unless the Zalos window is too small.
- **Profiles Without Scrolling:** a profile always fits in the window. When the window is low, the cover photo gets shorter and fewer shared groups are listed first.
- **Clearer Icons:** seven icons that were drawn badly now look right, such as "Xóa khỏi nhóm", "Thêm vào nhóm", muted chats and the color palette. "Gỡ quyền phó nhóm" has its own icon, so it no longer looks like "Xóa khỏi nhóm" in the same menu, and the OpenStreetMap icon is easier to recognize at small sizes.
- **Calmer "Latest Messages" Button:** pointing at the round button that takes you back to the newest message now only makes it brighter; it no longer grows.
- **Full Names in "Who Reacted":** the list of people who reacted to a message now gets wider to fit the longest name instead of cutting it short. Names, emojis and buttons in it are now the same size as the text in the chat.
- **Typed Smileys Match Zalo PC:** `:)))`, `=)))`, `=))`, `;)`, `<3`, `:/`, `:-)`, `:-(`, `:-D`, `:-P` and `:-/` now stay as you typed them, because Zalo on the computer doesn't turn them into pictures. Zalo's own codes such as `:)`, `:))`, `:D`, `:v` and `/-heart`, and everything in the emoji picker, still show as pictures (#113).
- **Screenshots Ask Who to Send To:** pressing "Gửi" on a screenshot when no chat is open now lets you choose the chat instead of picking one for you.
- **Resend Stickers:** a sticker that failed to send now has "Gửi lại".
- **A Preview When a Photo Can't Be Loaded:** if the original photo can't be loaded, for example because Zalo no longer keeps it, the photo viewer now shows the smaller picture from the chat and says so. "Thử lại" is still there.
- **A Title Above Personal Details:** a profile now has a "Thông tin cá nhân" title above the phone number, gender and birthday, in the same style as "Nhóm chung".
- **Same Look for More Pop-ups:** the pinned message, release notes and schedule message pop-ups now use the same frame, title and fields as the other Zalos dialogs.

### Optimized

- **Uses Less Memory:** Zalos now keeps fewer profile pictures ready in memory, limits the member lists it keeps by the number of people instead of the number of groups, stores sticker details in a smaller form, closes unused image connections after a minute, and gives back memory that is only needed while starting. Pictures you scroll far back to may take a moment longer to appear.
- **Lighter Chats:** messages, the file, voice, call and contact cards, reactions, and the reply, typing and unread bars are now drawn directly instead of being put together from many small parts, so an open chat needs a little less memory.
- **Lighter Menus and Settings:** right-click menus, "…" menus, the settings pages and the business tools now build only the rows they show. Chips, tabs and small buttons are drawn directly, like the messages. Drop-down lists, emoji, pinned messages, mutual groups and poll voters now reuse their rows while you scroll.
- **Less Memory for Message Text and Pictures:** message backgrounds share their rounded corners, messages with links or mentions are laid out in a simpler way, and profile pictures no longer keep a second copy after they are painted.
- **Less Waiting When You Open a Chat:** opening a chat no longer has to wait for other work on the saved messages when there is nothing new to save, and photos and files in the chat info are not asked for again within a minute.
- **Smaller App:** the AppImage is about 4% smaller than 1.8.2, and Zalos takes about 6 MB less memory right after it opens.

### Fixed

- **The Chat No Longer Scrolls Up by Itself After a Call:** when you weren't at the newest message, ending a call could throw the chat to the top, where it kept loading older messages until you scrolled down. The chat now stays where it was, and reaching the top loads one page at a time (#112).
- **The First Chat Opens at the Newest Message:** the first chat you opened after starting Zalos could open at the top and load older messages by itself.
- **Scrolling During a Call Stays in the Call:** turning the mouse wheel over the full call screen no longer scrolls the chat behind it (#112).
- **Touchpad Swipes Add Up:** on Wayland, swiping again while the chat or the chat list is still gliding now carries the speed on instead of stopping first. Swiping the other way still turns around at once (#111).
- **Replies Stay in Their Chat:** if you picked a message to reply to and then opened another chat, the next message you sent there quoted the message from the first chat. The reply is now dropped when you change chats.
- **Replying With One Picture Keeps the Quote:** a reply with text and one picture was sent without the quote, and the quote then stuck to your next message. The quote now goes with the text, and the picture follows.
- **Drafts Keep Their Formatting:** bold, colors, sizes and lists in an unsent message are still there when you come back to the chat or restart Zalos.
- **No More Flicker on New KDE Versions:** after Zalos came back from the tray or was left alone for a minute, the window could keep jumping between old and new pictures until you moved it to another monitor or resized it. Zalos no longer clears picture memory that the desktop is still reading.
- **Map Preview No Longer Loads Forever:** some networks block the OpenStreetMap server that the map picture of a shared location comes from, and the card kept spinning. Zalos now uses the German OpenStreetMap server when the first one can't be used. If neither works, the card says so and tries again when the connection comes back.
- **Sticker Packs Stay in Your List:** adding or removing a sticker pack before your list had loaded could replace the list saved in your account. Zalos now waits for it.
- **Friend Suggestions Without Duplicates:** people who already sent you a friend request no longer show up as suggestions too, and the reason for a suggestion is shown again.
- **Profile Pictures Follow the Interface Scale:** after changing the interface scale, profile pictures made of initials stayed at the old size until Zalos was restarted.
- **Group Call Screen Keeps Up:** the group call screen could show the previous list of people until the next change in the call.
- **Deleted Messages Stay Hidden While You Can Undo:** after deleting a message only for yourself, going through many chats and coming back within a few seconds could show it again.
- **New Group Photos Show Up:** when Zalo reports a new group photo without saying where it is, Zalos now looks it up instead of keeping the old one.
- **Search Results Open the Message:** clicking a message you found in a chat you hadn't opened yet said the message couldn't be opened. Zalos now loads the chat first and then goes to the message.
- **The Result List Can Be Hidden Again:** when searching inside a chat, pressing the eye button a second time now hides the list of results, and moving to the previous or next result keeps it open.
- **"Last Seen" Stays Current:** the "Truy cập … trước" line above an open chat was only looked up when you opened the chat. Zalos now checks it again about every 45 seconds while the window is visible.

## [1.8.2] - 2026-12-30

### Added

- **See How Far a File Has Been Sent, and Stop It:** while a picture or file is being sent, Zalos shows the percentage, and files also get a progress bar. Press the X on the file, or "Hủy" under a picture, to stop sending; the message is then removed.
- **Shortcuts to Start a Call:** Ctrl+Alt+C starts a voice call and Ctrl+Alt+V starts a video call in the open chat. In a group, Ctrl+Alt+V opens the list to pick who to call. You can change both in the shortcut settings.
- **Reconnect After Zalo Opens Elsewhere:** when Zalo is opened in another browser or computer, Zalos now says that it is paused and shows a "Kết nối lại" button. Before, it kept saying it was connecting, and you had to restart it or sign in again. Zalos still doesn't reconnect by itself, so the two don't keep pushing each other out.
- **Important Notices While Zalos Is Hidden:** you now also get a desktop notification when the connection is paused, your session expires or a scheduled message can't be sent. They follow your new message notification setting. If the tray icon disappears while the window is hidden, a notification lets you open Zalos again.
- **Bank Accounts in Messages:** when someone sends you a bank account number together with the bank name, a line under the message shows the bank, the number and the name, with "Sao chép số", "Mã QR" and "Lưu". It also works when the number, the name and the bank are on separate lines. Zalos never fills in an amount; check the details before you transfer.

### Changed

- **Faster Sending of Large Files:** files over 3 MB are now sent in up to four parts at the same time instead of one after another.
- **Save Dialogs Remember Your Folder:** saving a picture, video or file now starts in the folder you last saved to. Choosing another download folder in the settings starts over from there. The Flatpak and Snap versions keep starting in the usual folder.
- **Smoother Scrolling With the Mouse Wheel:** in the chat and the chat list, every notch of the wheel now moves the same distance, however fast or slowly you turn it. Before, turning it at a steady pace moved less per notch, and the list kept gliding for up to half a second after a fast spin. It now stops almost as soon as you do (#109).
- **Faster Touchpad Scrolling That Glides:** on Wayland, scrolling with a touchpad now moves one and a half times as far as before in every list. The chat and the chat list also keep moving for a moment after you lift your fingers, and stop when you scroll again or click.
- **Newer Build Tools:** the containers for building and testing from source now use Fedora 44, because Fedora 43 no longer gets updates. The Nix package is built from a newer nixpkgs, with Qt 6.12.1. The other downloads are built as before.
- **Background Permission in the Flatpak Version:** the first time you hide Zalos to the tray, it asks the system for permission to keep running in the background.

### Optimized

- **Much Less Redrawing at 125%, 150% and 175% Display Scale:** when Zalos draws without the graphics card, which is the default, it now repaints only the part of the window that changed instead of the whole window, so hovering, typing and new messages take far less processor time.
- **Less Memory While Zalos Is Hidden or Idle:** after five idle minutes Zalos lets go of cached chat data and the member lists of groups you don't have open, and fetches them again when you need them. On Wayland it also gives the memory holding the window picture back to the system while the window is hidden, or after one minute without mouse or keyboard use, when Zalos draws without the graphics card and the window frame comes from the desktop, as on KDE Plasma, or is Zalos' own.
- **Lighter Chat List, Tabs and Scroll Bars:** chat rows, sidebar tabs, filter buttons, scroll bars and the typing dots are built from far fewer parts. The typing dots now move at 10 frames a second.
- **Lighter Group Management for Large Groups:** the lists of join requests and blocked people now build only the rows you can see. Each list scrolls in its own area and stays where it is when you approve, decline or unblock someone.
- **Less Memory for Pictures and Messages:** avatars, icons and other pictures no longer keep drawing data after they are painted, message backgrounds at 125% and 150% are built from small shared corners, and message text is laid out fewer times.
- **Lighter AppImage While Running:** the part of the AppImage that reads the app from its own file now uses about 4 MB less memory, for a download about 1 MB larger.

### Fixed

- **Hiding a Chat No Longer Hangs:** after you hide or unhide a chat, or set, change or remove the PIN, the PIN window now closes or shows the result. Since 1.4.3 it could stay on the waiting circle with no way to close it.
- **Your Own Sound File Shows in the List:** when you use your own file as a message sound, ringtone or waiting tone, the settings now show its name instead of the first built-in sound.
- **Expired Files Say So Before You Pick a Folder:** "Lưu thành…" on a file that Zalo no longer keeps now tells you right away, instead of asking where to save it and failing afterwards.
- **One Sound for Many Reactions:** when someone taps several reactions on the same message in a row, Zalos plays the notification sound once instead of for every tap.
- **Programs Disguised as Other Files:** Zalos now also looks inside a downloaded file before opening it. A program with no file extension, or one named like a document, opens its folder instead of running.
- **Your Own Calls No Longer Ring Here:** a call you place from your phone or another computer is no longer shown as an incoming call in Zalos.
- **Older Reactions Show Up on Older Messages:** a reaction that reached Zalos before its message is now kept and shown once the message arrives. After you sync messages from your phone, Zalos also asks Zalo for older reactions again. Zalo decides how far back they go (#110).
- **Safe Downloads in the AppImage Again:** in 1.8.0 and 1.8.1 the AppImage could not load your system's libcurl, so pictures, files and link previews went through the older download code, which could close Zalos on a server with a bad security certificate (#82).

## [1.8.1] - 2026-12-29

### Added

- **Read a Voice Message as Text:** press the text button on a voice message, or right-click it and choose "Chuyển thành văn bản", and Zalo turns it into text shown under the message. You can copy the text or hide it again.
- **Group Reminders When They Are Due:** when a reminder in a group comes due, or is 30 minutes or 1 day away, Zalos now shows a notice in the chat and a notification.

### Changed

- **Downloads Continue Where They Stopped:** when the connection drops while a file is downloading, Zalos picks up from the part it already has instead of starting over. If the server can't do that, or the file has changed, it downloads the whole file again.
- **Your Online Status Follows Zalos:** friends see you online while Zalos is open on your screen, and no longer once you hide it, lock the screen or quit. This follows the online status setting of your Zalo account.

### Optimized

- **Paused Videos and Voice Messages Rest:** while a video or voice message is paused, Zalos no longer keeps the processor and the sound device busy.
- **Lighter Video Playback:** playing a video now uses at most four decoding threads instead of one for every processor core, which takes less memory.
- **Steadier Photo Albums:** when another photo joins an album or you resize the window, the photos already shown stay in place instead of being loaded again. The error and play marks on photos are created only when they are needed.
- **Fewer Read Receipts:** opening a chat you have already read no longer sends its read receipts again.

### Fixed

- **Signing In With the QR Code Works Again:** in 1.8.0, after you confirmed the sign-in on your phone, Zalos stayed on "Đã xác nhận trên điện thoại. Đang đăng nhập..." and never opened your chats. It now signs in as before (#106, #107, thanks @zitsmez).
- **Building With FFmpeg 6.1:** Zalos can now be built from source on systems that ship FFmpeg 6.1, such as Void Linux with `ffmpeg6-devel`, and plays and records with the same FFmpeg version it was built with. When FFmpeg is missing or older than 6.1, the build now stops at the start and says which version it needs, instead of failing halfway with compiler errors (#105).
- **Files and Pictures From Zalo's New Servers:** Zalo is moving some files to new addresses that Zalos refused to download from. They now download again, and pictures and files that were skipped for this reason are fetched the next time Zalos starts.
- **Leaving a Group Says So:** after you leave a group yourself, in Zalos or on your phone, the chat now says "Bạn đã rời nhóm" instead of saying you were removed.
- **Formatting Kept When Sending One Picture:** bold, colors and other formatting were lost when you sent text together with a single picture. The text is now sent as its own message, followed by the picture.
- **Camera After Sharing Your Screen in a Group Call:** when you stop sharing your screen, Zalos no longer tells the server to close your media connection, which could stop others from seeing your camera.
- **No Alerts for Messages You Already Read:** after Zalos reconnects, messages that you already read on your phone no longer show a notification or play a sound.
- **Syncing From Your Phone Survives a Dropped Connection:** if the connection drops while Zalos is asking your phone for messages, it now waits for the connection and asks again instead of stopping.
- **Chat List After Many New Messages:** when many chats got new messages at once, such as after reconnecting, some rows kept showing the old message or stood in the wrong place. All of them are now updated and in order.
- **Links With Text in the Info Panel:** a link sent together with several lines of text no longer spills over the rows around it in the conversation info panel.
- **Buttons Stay Highlighted After a Click:** the "..." button of a pinned message, and other round buttons, no longer keep their background after you click them and close the menu.
- **Sound and Picture After a Pause:** when you resume a video or voice message, playback no longer jumps about two seconds ahead.
- **Calls When Zalo Doesn't Send a Call Server:** Zalos now uses Zalo's standard call address when the server list is missing one, instead of failing to call.

## [1.8.0] - 2026-12-28

### Added

- **Copy Part of a Message:** drag over the text of a message to pick just the part you need, then press Ctrl+C or right-click and choose "Sao chép đoạn chọn". Captions of photos and videos work too. Before, you had to double-click the message first, and the right-click menu always copied all of it (#104).
- **Send a Scheduled Message Again:** a scheduled message that failed now has a "Gửi lại" button. If it was long and part of it had already gone out, only the rest is sent.
- **Save Several Pictures and Files at Once:** select the messages you want and press the new download button. Pictures, videos and files go into one new folder in your downloads, and files keep their names.

### Changed

- **Scheduled Messages Wait for the Network:** when the connection is down at the chosen time, the message now waits and is sent once Zalos is connected again, instead of failing at once.
- **Clear Days for Scheduled Times:** the 18:00 and 08:00 buttons now say whether they mean today or tomorrow.
- **Double-click Picks a Word:** double-clicking the text of a message, or holding a finger on it, now picks the word under it right away.
- **Tidier Inside:** opening links and suggesting stickers or contact cards while you type now live in their own parts of the code, and all keyboard shortcuts share one definition.
- **Cleaner Internal Layout:** oversized source files across messages, themes, tray, pictures, backups, and calling were split into smaller, focused files without changing how Zalos looks or works.
- **Unified Screenshot Preview:** capturing the Zalos window or chat area now opens directly in the photo and video viewer instead of a separate popup, keeping blur, crop, styled frame, drawing tools, color swatches, zoom, copy, save, add to composer, and send in one simpler interface.
- **Flat Conversation Info Panel:** replaced horizontal divider lines in the conversation info panel with grouped flat tonal cards for disappearing messages and reminders, group members, and shared media/files/links.
- **Cross-Platform Layer Separation:** isolated Linux desktop, keyring, camera, screen-share, and call-audio integrations behind platform interfaces with a clean non-Linux stub backend to simplify porting Zalos to macOS, Windows, and Android.
- **Redesigned Settings:** the Settings window now keeps one size on every tab, with a full-height list of tabs sorted into groups and the page name beside the close button. Options sit in matching cards, and choices such as language or message layout are shown as one joined control.
- **Friend Suggestions Open Profiles:** click a person in "Gợi ý kết bạn" to see their profile, as in the received and sent requests. The rows now look the same as in those lists.

### Optimized

- **Lighter My Documents, Notifications and Polls:** the rows of these lists are now drawn directly instead of being built from many small parts. Poll choices look the same in the chat and in the poll window, and the mark lights up wherever you point on the row.
- **Lighter Lists of People:** the names suggested after @, the people who reacted to a message, the groups you share with someone and the choice of a new group owner are now drawn directly. In the reaction list you can click anywhere on a row to open the profile, not only on the name.
- **Lighter Welcome Screen:** the row of dots is now drawn in one piece, and the buttons under each picture arrange themselves without hidden copies for measuring. The dots also grow with the interface size.
- **Built Only When Needed:** the undo bars, the friend request notice, and the search tabs and phone lookup card in the sidebar are now created when they appear instead of when Zalos starts.
- **Lighter and Faster Under Load:** large message histories, shared media lists, emojis, system tray handling, and call screens now use less memory, do less work when messages arrive, and load popups and panels only when opened.
- **Drawn Emoji Grid & On-Demand Dialogs:** the emoji picker rows are now drawn directly instead of building dozens of small items per row, and dialogs in Data settings, Security settings, My Documents, the profile QR view, and the add-friend menu are created only when opened.
- **Lower Idle & Minimized Memory Use:** the voice message player releases its audio backend shortly after playback finishes, and hiding or minimizing Zalos trims cached boards, polls, translations, GIF results, reactions, business tool lists, and screen-share previews.
- **Faster Saves, Backups & Lookups:** saving unchanged messages skips extra search indexing, merging Zalo PC backups avoids duplicate lookups, auto-saved media lookups reuse a background database reader, font listing avoids repeated scans, and file uploads no longer hold sent chunks in memory while waiting for confirmation.
- **Lighter Shared Media, Calls and Popups:** shared media and My Documents no longer copy every row into a general-purpose table, pictures uploaded to the graphics card are released once nothing shows them, and popups are all built the same way, only when opened.
- **Smaller AppImage & Lower Startup Memory:** dropped unused bundled Qt files and loaded system Kerberos only when a Kerberos proxy is actually used.
- **Smaller Release Binary:** release builds now merge identical generated code to reduce package size.
- **Lighter Controls:** replaced `QtQuick.Templates` with Zalos's own lightweight controls and overlays for a smaller bundle and lower startup memory.
- **Simpler Audio, Video & Camera:** replaced `Qt6::Multimedia` with built-in lightweight audio, on-demand video/voice playback and recording, and direct Linux camera support, trimming bundle size and runtime dependencies.

### Fixed

- **Sharp Emoticons on Scaled Screens:** emoticons drawn in messages are no longer blurry at 125% or 200% display scaling.
- **Drawings Stay on the Picture:** lines drawn on a photo keep their place when you zoom, resize or rotate the view, and "try again" on a picture that failed to load works.
- **Screen Picker Frees Its Previews:** closing the screen sharing picker now releases the previews of your screens and windows.
- **Message Box Stays Usable:** a group whose member list has not arrived yet no longer locks the message box.
- **Microphone Stays Off on Hold:** your microphone now stays off for the whole time a call is on hold, and call recordings keep the other person's voice when your microphone is silent.
- **Safer Backups:** an export that fails no longer destroys your previous backup, exports say how many attachments were skipped, and hidden chats leave no trace in them.
- **Honest Phone Sync:** when messages are missing after a sync from your phone, Zalos now says so, and syncing again gets the rest.
- **Saved Photos and Files Are Retried:** downloads that failed are tried again automatically, and an interrupted import of photos and files can be completed by importing again.
- **Deleting a Chat Elsewhere:** removing history on another device no longer takes newer messages with it on this computer.
- **Lists Stay Visible:** group request lists, blocked lists and reminders are no longer emptied when a refresh fails.
- **Start Hidden When Maximized:** Zalos set to start hidden no longer opens its window because it was maximized last time.
- **Typing Indicator:** a chat no longer keeps saying someone is typing after Zalos frees memory in the background.
- **Contacts Search in Narrow Windows:** the search box in Contacts now works when the window is narrow.
- **Contacts Search Starts at the Top:** searching or switching lists in Contacts after scrolling down now shows the first result instead of staying in the middle.
- **Fewer Alerts for Messages Already Read:** a message Zalos already knows you read on another device no longer shows a notification or plays a sound when it arrives late.
- **Spreadsheet Cells Paste as Text:** pasting something that was copied as both text and a picture, such as cells of a table, now puts the text in the message box instead of a picture.
- **Waiting Pictures and Files Stay in Their Chat:** switching to another chat no longer drops the pictures and files you had not sent yet. They are there again when you come back, until you close Zalos.
- **Pasted Pictures Are Kept Longer:** a pasted picture or screenshot that waited more than 15 minutes in the message box could be cleaned up before you sent it. It is now kept for a day.
- **Locking Zalos Pauses Sound:** a voice message or video that is playing now pauses when Zalos locks, and the media keys cannot start it again until you unlock.
- **Steady Ringing Tone:** muting the microphone or speaker while a call is ringing no longer restarts the tone.
- **Line Breaks Stay When Copying From a Pinned Message:** copying a picked part of a pinned message or note now puts normal line breaks on the clipboard, so other apps show them correctly.
- **Group Pictures in Search Results:** groups without a picture of their own now show their members' pictures in the search results, as they do in the chat list, instead of a plain group icon.
- **Quicker Search by Date:** searching inside a chat with both a start and an end date could take a second or more in a long chat. It now answers right away.
- **Ringing Stops When a Group Call Fails:** the ringing tone now stops as soon as Zalos says the group call could not start, instead of going on for three more seconds.
- **No Late Results After Signing Out:** a profile opened from a QR link, a contact card looked up while you typed, or a late reply about pinning, muting, archiving or privacy settings no longer shows up or changes anything after you signed out.
- **Open Chat Stays Loaded in the Background:** trimming memory in the background no longer clears the messages of the chat you currently have open, and sticker categories keep their links intact.
- **Call Recording & Background Safety Fixes:** ending a call while recording now closes the audio file properly, recalled messages always stay scrubbed from search when replayed, and late group-action or member-lookup replies after signing out are ignored.
- **Clean Message Edges After Closing Menus:** closing a right-click menu over a message on scaled screens (such as 125% or 175%) in software rendering mode no longer leaves a thin white streak along the edge of the message bubble.

## [1.7.4] - 2026-12-25

### Added

- **Tags Stand Out While You Type:** a person tagged with @ is now shown in the link color in the message box. If any part of the tag changes, it goes back to plain text and nobody is notified.
- **Pick Messages With Ctrl and Shift:** Ctrl+click a message to start picking and pick it, then click more messages to add or remove them. Shift+click picks everything from the last picked message to the one you click, up to 100. A group of pictures is picked as a whole.
- **Recall Without Waiting:** while a recalled message waits its 3 seconds, a new "Recall now" button next to "Undo" recalls it at once.
- **Restore Deleted Messages:** deleting one or more messages for yourself now shows a 5-second bar with a "Restore" button, so you can bring them back before the deletion is sent. If sending fails, the messages return automatically.
- **Pause and Drag in Voice Messages:** the button on a voice message now pauses it instead of stopping it. Drag the round handle on the bar, while it plays or is paused, to go on from that point.
- **Scroll Through Pictures and Videos:** in the picture viewer, scroll down for the next picture or video and up for the previous one. Hold Ctrl while scrolling to zoom. While you draw on a picture, or when there is only one, scrolling still zooms.

### Fixed

- **Reading Old Messages No Longer Keeps the Processor Busy:** after older messages loaded above the ones you were reading, the window kept redrawing about 60 times a second for up to several minutes, although nothing on it moved. An open chat that nobody touches now draws nothing.
- **Conversation Info Opens the Original Picture:** clicking the picture of a person or group in the conversation info now shows the original instead of the small, blurry one from the chat list.
- **Tags Stay in Drafts:** switching chats or restarting Zalos no longer turns the tags in an unsent message into plain text.
- **Tags Reach the Right Person:** when two people in a group have the same name, deleting one tag no longer moves it to the other person. Changing a tagged name into another name no longer notifies the first person.
- **Your Private Names Stay Private:** tagging a contact you gave a nickname now writes their own Zalo name in the group. You can still search by the nickname.
- **Tags in Scheduled Messages and Replies:** scheduled messages keep their tags, and tags in replies are now sent in the same format as in other messages.
- **Joined Emoji Show as One Picture:** emoji made of several parts, such as 🧎‍♀️‍➡️, 🤷‍♀️ and ❤️‍🔥, are no longer split into a person, a sign and an arrow.
- **Unsent Photos Keep Your Message:** sending photos or files while disconnected, or after a chosen file was moved or deleted, no longer empties the message box. Your text and files stay there, and Zalos tells you why nothing was sent.
- **Picking a Tag Keeps Your Formatting:** choosing a name from the list no longer clears bold and colored text, and Ctrl+Z can undo it.
- **Drafts Survive Other Sends:** answering from a notification, sending a wave or resending a failed message no longer clears the draft you were writing in that chat.
- **No Leftovers After a Restart:** when the AppImage restarted itself, for example after changing a graphics setting or updating, a helper of the old run stayed in memory (about 16 MB each time) until Zalos was closed. Starting it from a terminal or opening a link in a browser could leave one behind too. The old helper now ends with the old run, and helpers left by earlier versions are cleared half a minute after Zalos starts.
- **Closing Zalos No Longer Waits:** when Zalos was still tidying its saved messages, closing it or signing out could hang until that work ended. It now stops at once and goes on the next time you open Zalos.
- **The Sign-in Code Renews Itself Again:** after signing out while Zalos was still opening your last session, the QR code on the sign-in screen no longer expires without a new one taking its place.
- **Reminders Show Up in the Notification List at Once:** a reminder added, changed or removed in the open chat now updates the notification list and its red dot right away. Since 1.7.2 it could stay out of date until you opened the list again or something else changed.
- **Tests on 32-bit Systems:** three tests no longer fail when Zalos is built from source for i686, where the processor rounds numbers a little differently. Calls now use the same timing values there as on 64-bit systems (#103).

### Changed

- **Lighter Windows:** text messages, the rows of the chat list, contacts and group members, menu rows, buttons, switches and check boxes are now drawn directly instead of being built from many small parts. An open chat has about a third fewer parts, so it needs less memory, and message rows are ready in about half the time. They look the same as before. Loading placeholders, the typing note, the pinned, reply and scheduled bars, search results, the filter menu and two confirmation windows are now built only when they are shown.
- **More Shared Parts:** settings rows, lists of people, icon buttons, tabs and the notices in a chat now use the same drawn parts everywhere, and the notices are built only when needed. The selected tab in the reaction list is now light blue, and long settings text uses the full width of its row.
- **Smoother Screen Sharing on X11:** shrinking the picture of your screens, and drawing the small previews in the screen picker, no longer happens on the part that draws the window. The picker opens right away and the previews appear a moment later.
- **Less Kept in Memory:** Zalos no longer stores a formatted copy of plain messages, and forgets the download status of old files that no open window shows. A voice message that has finished playing is closed right away instead of staying open until the next one. The saved list of known stickers also leaves memory while the window is hidden, and is read again when a sticker is shown. Hiding Zalos now also clears the saved-media lookup cache, cached drawn shapes and QR images, and idle row pools, while bounding session-long lookup maps. The emoji picker reads directly from the built-in list instead of keeping a separate copy in memory, and plain text messages skip creating extra media and touch helpers until needed. The call window and the video parts it needs are now loaded when a call starts, not every time Zalos opens.
- **Tidier Inside:** everything Zalos draws itself now shares one base, every message (text, photo, file, card, call) uses the same drawn frame, and the code that starts Zalos, receives and sorts messages, places calls, installs updates, restores backups and copies messages from the phone is split into small steps with their own tests. Phone-history sync, session requests, message formatting and media runs, quick messages, group-owner actions, personal QR handling, type registrations, and the largest chat, sidebar, contacts and picture-viewer screens are split into smaller, focused files. Menus that open beside another menu share one part, the pictures on the welcome screen are drawn directly, the message box has its own file, unused code is gone, and signing out clears everything kept about the account in one step. Nothing looks or works differently; it makes later fixes safer.

## [1.7.3] - 2026-12-25

### Added

- **Forward a Whole Album:** the forward button next to a group of pictures now sends all of them. The right-click menu keeps "Chuyển tiếp" for the one picture and adds "Chuyển tiếp tất cả N ảnh".
- **Look at a Picture Before Sending:** click a picture waiting in the message box to view it full size. You can draw on it, and "Thêm vào tin nhắn" replaces the waiting picture with the drawn one.
- **Open the Last Chat at Startup:** Settings → "Hội thoại" has a new option, off by default, to start in the chat you had open last instead of the welcome screen.

### Changed

- **See Who Reacted in Place:** hovering or clicking the reactions on a message now opens a small menu right above them, like the bar for choosing a reaction, instead of a window in the middle of the chat. It closes when the pointer leaves or the chat scrolls.
- **Sending Shows Your Message:** sending or replying while reading older messages now takes the chat to the newest message. Messages from others, or sent from your phone, still leave you where you are.
- **Simpler General Settings:** Settings → "Cài đặt chung" now groups its options into three short cards without the extra descriptions. Options that would do nothing yet stay hidden until they apply. "Dùng khung cửa sổ của Zalos" moved here from the appearance page. "Thanh hội thoại" is now called "Hội thoại". The "Về ứng dụng" page is tidier too.
- **Chat Settings With a Live Preview:** Settings → "Trò chuyện" now starts with a small chat that shows your background, message layout, message tools and quick emoji as you change them. The chat background is chosen from named buttons, and changing or removing your own picture has its own buttons. The quick emoji setting offers eight common ones and a button for the rest.
- **One Message Box, Two Places for the Tools:** the classic message box is gone. Settings → "Trò chuyện" → "Công cụ soạn tin" now only chooses where the tools go: behind one button on the left, or in a row above the box. The emoji and send buttons stay on the right either way, and stickers and GIFs are in the emoji button. If you used the classic box, you get the row on top.
- **Simpler Account Menu:** "Báo lỗi" replaces "Hỗ trợ" in the menu under your avatar and opens the Zalos issue page. The old item opened the help site of the official Zalo app. The large picture and name at the top are gone: the first row now shows your small picture and name, and opens your profile.
- **Your Status Dot When Hidden:** with "Hiện trạng thái hoạt động" turned off, or while there is no connection, your avatar on the left now shows a grey dot instead of no dot.
- **Contacts Open the Profile:** clicking a person in "Danh bạ" now opens their profile instead of the chat, and the buttons on the row start with "Xem hồ sơ". The chat button is still at the end of the row. Groups, official accounts and deleted accounts open the chat as before.
- **Message Yourself in My Documents:** choosing "Nhắn tin" for your own account, for example after looking up your own phone number, now opens My Documents instead of a chat with yourself. "Kết bạn" no longer appears for your own account.

### Fixed

- **Tags in Photo Captions:** sending one photo to a group with a caption that tags someone no longer loses the tag.
- **Pictures Missing After Starting on a Weak Network:** avatars, group avatars, photos and stickers that failed to load are now tried again automatically, and right away when the connection returns.
- **Window Shrinking After a Notification:** clicking a notification, such as a friend request, no longer shrinks a maximized or full-screen window.
- **Black Window After Minimizing:** with hardware acceleration on, Zalos no longer drops its graphics while the window is only minimized or covered, a likely cause of the window staying black on some computers. Graphics memory is now given back only while Zalos is hidden to the tray (#99).
- **Message Order With a Wrong Clock:** messages you send now stay in the right place when your computer's clock is slow or fast.
- **Recall Then Quit:** quitting Zalos right after recalling a message, while "undo" is still offered, no longer drops the recall. Zalos sends it before closing and waits at most two seconds.
- **Delete a Chat Then Quit:** quitting Zalos right after deleting chats, while "undo" is still offered, no longer brings them back at the next start. Zalos finishes deleting before it closes, which usually takes a moment and at most eight seconds for several chats.
- **Wrong Picture in Your Profile:** after viewing someone else's profile, clicking your own avatar no longer opens that person's picture.
- **Theme Previews With Your Own Accent Colour:** the light and dark previews in the appearance settings now show the colour you would really get, whichever theme is in use. The note that your colour was adjusted for readability also follows the theme right away.
- **Tests Crashing at Random:** when building Zalos from source, the data tests no longer stop now and then with a bus error. Each test now waits for background work to finish before its database is removed. The app itself is not affected (#100).
- **Tests on Musl Systems:** the test suite no longer needs a memory function that only glibc has, so it can be built on musl distributions such as Void and Alpine (#101, thanks @Coolllyn).

### Optimized

- **Less Memory in Open Chats:** right-click menus, the pinned message windows, the windows of the conversation info panel and most tooltips are now created only when first used.
- **Less Memory for Pictures and Lists:** rounded pictures kept ready no longer carry leftover drawing data. Parts of avatars, conversation rows and the chat screen that are usually hidden, such as placeholders, badges and the message selection bar, are now created only while they are shown.
- **Memory Given Back:** search and hidden-window data are released when no longer needed.
- **Less Memory While You Are Away:** after a minute without mouse or keyboard use, Zalos gives back the memory held by its message store and interface, and after five minutes the pictures it kept ready. This also works with the window open, and never during a call.
- **Smoother Message Lists:** Zalos now remembers which photos and videos in a chat have a caption instead of working it out again for every message it draws. In our measurements, reading a long chat takes about half the processor time.
- **Colours Worked Out Once:** with the system theme or your own accent colour, interface colours are now calculated only when the theme changes, not each time something is drawn.
- **Libraries:** updated the memory allocator (mimalloc 3.7.3) and hash tables (unordered_dense 5.5.0) to their latest fixes.

## [1.7.2] - 2026-12-24

### Added

- **Delete a Chat When Leaving a Group:** the leave group window has a new checkbox "Xóa cả cuộc trò chuyện", off by default. When it is on, the chat is removed from this computer after the group is left. Your phone and other devices keep their copy.
- **Noise Suppression in Calls:** the call device menu has a new "Khử tiếng ồn" switch under "Tự động điều chỉnh". It is off by default and can be changed during a call.
- **Translate Captions and Links:** "Dịch" in the right-click menu now also works on the caption of a photo or video and on link messages. The translation appears under the message, the same as for text messages.

### Changed

- **Leave Group Window Fits Small Screens:** the list of members to pick as the new owner shrinks to fit the window, so the leave group window stays inside small windows.
- **Marking Many Chats as Read:** "mark all as read", marking a label as read and the notification button now also tell the other side you have seen chats you had not opened yet, unless you turned that off.
- **Translation Fallback:** when Google's main translation service fails or limits requests, Zalos now tries the backup service right away and keeps using it until that one fails too.
- **Icons for Label Badges:** in Settings → Navigation bar, "Hiển thị bên trong thẻ" shows the tag and category options as icons instead of text.
- **Status Icon Colour:** the icon in front of a profile's status now has the same colour as the status text.
- **More Consistent Small Buttons:** the small icon buttons on file cards, in the in-chat search bar and in several windows now react to a press the same way and can be reached with the Tab key.

### Optimized

- **Lighter Startup:** the right-click menus, the side bar menus and the welcome slides are now created only when you first use them, which roughly halves what Zalos builds at start.
- **Faster Search and Lists:** searching in the forward window now filters the list instead of rebuilding it, and contacts, mentions, shared files and people search do less repeated work.
- **Less Work During Video Calls:** without graphics acceleration, video is no longer prepared while the window is hidden or minimized. Your screen share preview now updates at the same 10 frames per second that is sent.
- **Quieter Calls in the Background:** the audio troubleshooting tools now run only when the call actually has a sound problem, not every few seconds.
- **Faster Automatic Media Saving:** picking the next file to save no longer goes through the whole waiting list.
- **Less Memory in the Chat List and Chats:** swipe buttons, the notification panel and the text formatting bar are now created only when you use them, and Zalos keeps fewer viewed pictures in memory. Pictures you scroll back to are read again from disk.
- **AppImage Uses About 50 MB Less Memory:** the helper process that runs beside Zalos in the AppImage now takes about 16 MB instead of 67 MB. The download is about 2 MB larger.
- **Lighter Scrolling in Chats:** Zalos now builds only the parts of a message that you can see. In our measurements, text messages take about 28% less processor time and 35% less memory while scrolling, and photo albums and group notices save more.
- **Backup and Restore No Longer Freeze the Window:** exporting and importing a backup now run in the background. You can keep chatting while they run, and new messages are saved as usual. You can also cancel an import part-way: what was already added stays, and importing the same file again adds the rest.
- **Less Memory When Syncing From Your Phone:** messages from the phone are now read a few hundred at a time instead of all at once, so a large history no longer has to fit in memory.
- **Faster Finish After a Zalo PC Import:** Zalos no longer goes through every stored message again after importing a Zalo PC backup.
- **Smoother Window During Video Calls Without Graphics Acceleration:** on computers where Zalos draws without the graphics card, preparing the pictures of a video call no longer holds up the window.
- **Less Waiting With a Large History:** marking a chat as seen, finding unread mentions at start and opening My Documents read much less from disk, and storage figures are now counted in the background.

### Fixed

- **Mark as Read Skipped Unopened Chats:** chats you had not opened since starting Zalos could show as unread again, or on your other devices, after you marked them as read.
- **Esc Not Closing Some Windows:** Esc now closes dialogs such as the label members window.
- **Some Photos and Files Not Saved Automatically:** items stored on two more Zalo download servers are now saved.
- **Chat Not at the Bottom After Switching:** switching to another conversation right after scrolling to the newest message, or scrolling up in another conversation before coming back, could leave a conversation away from its newest message or at an old position. A conversation you left at the bottom now reopens at the bottom.
- **Lost Network Not Noticed With a VPN On:** when Wi-Fi or the cable dropped while a VPN stayed on, Zalos could keep showing as connected for over a minute. It now checks the connection as soon as the network changes, and reconnects sooner when the network returns.
- **Black Band on the Ended Call Screen:** a black strip no longer appears behind the red button when a call ends.
- **Missing Actions on a Message You Just Sent:** reply, react and forward now appear as soon as the message is sent.
- **Older Messages Loading Twice or Not at All:** pinning or muting a chat while older messages were loading could lose track of the loading.
- **Chat List Jumping When You Pin or Mute:** pinning or muting a chat no longer scrolls the list back to the open conversation, and no longer closes the file view of My Documents.
- **Wrong Group Name After a Failed Group Call:** a group call that could not start no longer leaves its group name behind for the next call.

## [1.7.1] - 2026-12-23

### Added

- **Translate Messages:** right-click a text message and choose "Dịch" to see its translation right under it, only on your screen. The text is sent to Google, so Zalos asks for your permission the first time. In Settings → Chat, turn it off or pick the language to translate into: Vietnamese, English, Chinese (Simplified or Traditional), Japanese, Korean, Thai, Lao, Khmer, French, German or Russian, each with its own icon. The original language is detected automatically (#96).
- **Add to Groups and Share Contact From Contacts:** pointing at a person in Contacts now also shows "Thêm vào nhóm" and "Chia sẻ danh thiếp" next to the call and chat buttons, so you no longer have to open the chat or the profile first.
- **Remember Reading Position Setting:** a new "Nhớ vị trí đang đọc khi chuyển hội thoại" switch in Settings → Conversation bar, on by default, controls whether a conversation reopens where you left off when you switch back to it. Zalos forgets it when you quit; turning the switch off forgets it right away.
- **Select a Range of Conversations:** while selecting several conversations, Shift+click selects everything up to the clicked row, and Shift+Up/Down extends or shrinks the selection.
- **Cancel a File Download:** the download button on a file card turns into a cancel button while the file is downloading.
- **Save All Pictures of an Album:** right-click a group of pictures and choose "Lưu tất cả N ảnh" to save them together. They go into a new folder inside your download folder, named after the conversation and the time and numbered in the order they were sent (#97).
- **Giant Text Size:** the text size menu has a new "Chữ rất lớn" option, and text sizes and colours set in the Zalo phone app now show in the chat.

### Changed

- **Redesigned Settings:** the Settings window is shorter and easier to scan, with one short description per option and related switches grouped in one card.
  - **Data:** one new tab replaces storage, sync and backup. Syncing from your phone comes first, then a tile for each kind of media to save automatically.
  - **Backup:** "Sao lưu…" walks you through three steps: what to include, Zalos or Zalo PC, and where to save. You can close the window while it runs. "Nhập dữ liệu…" imports a backup file.
  - **Temporary cache:** now has its own tab, with a coloured bar that shows how much each kind takes and a button to clear each one.
  - **Chat:** the message box style and the chat background are chosen from small previews that follow your message layout. Click + to use your own image as the background, or × to remove it.
  - **Notifications and Privacy:** each tab fits on one screen. Privacy is split into what applies on this computer and what applies on all your devices.
  - **Security:** the status or button of each card sits on its right side, and app lock and hidden conversations show a status only once a code is set.
  - **Navigation bar:** the label switch sits under Kiki, and its style choices appear only when it is on.
  - **General:** new buttons open the downloads folder and the call recordings folder.
  - **Appearance:** the tab is now called "Giao diện chung" in Vietnamese, and the rainbow swatch and colour bar for a custom accent have smooth edges.
- **Redesigned Reminder Window:** opening a reminder now shows a window in the same style as polls, sized to its content, with edit, delete and close as icons at the top. Join and Decline have equal width and the one you chose is highlighted. Up to 7 people are listed, and "Xem thêm" shows the rest in a scrolling list.
- **Tidier Poll Window:** the poll window now fits its content instead of always being tall, sharing to the group is an icon next to the close button, and the separate Close button is gone. A closed or expired poll shows a small badge next to the title instead of a line of text.
- **Flatter Conversation Details:** the full lists of reminders, members, photos, files and links use the same spacing, icons and text sizes as the conversation info panel, and files and links are grouped by month. Reminder delete buttons appear when you point at a row, and each empty list explains what will show up there.
- **Icons in Conversation and Filter Menus:** every action in the conversation right-click menu, the conversation filter menu and the label menu now has an icon, the mute and label submenus are only as wide as their text, "Chọn nhiều tin nhắn" moves to the top of the message menu, and Share has its own icon. "Chuyển vào Hội thoại khác" is now "Chuyển sang mục Khác".
- **Longer Message Box, Shorter Tools Menu:** the message box now grows up to 9 lines, then scrolls with a scroll bar. "Mở rộng ô soạn thảo" is gone, and "Nhắc tên thành viên" leaves the tools menu; type @ in the message box to mention someone.
- **Menu Opens on Hover:** pointing at the + button next to the search box opens its menu, the same as the filter button.
- **Choose OpenGL or Vulkan Directly:** turning on hardware acceleration now always shows "Cách vẽ giao diện" with two options, OpenGL (the default) and Vulkan; the Automatic option is gone. Zalos checks for Vulkan right away. When it can't be used, the Vulkan option is dimmed and pointing at it tells you why: a missing library, a missing driver, or a graphics card without Vulkan. After installing what is missing, reopen Settings and it is checked again. If you used Automatic, Zalos now draws with OpenGL.
- **More Room for the Chat:** the conversation list and the conversation info panel are 10 dp narrower, and the info panel no longer leaves a gap for its scroll bar.
- **Standard Light Theme Contrast:** the chat background of the Standard light theme is now as dark as in the High contrast theme, with darker secondary text, so messages stand out more. With a custom accent colour, your own messages are lighter in light themes.
- **Window Outline:** the thin line around the window takes the colour of the title bar, and is hidden when Zalos draws its own window frame.
- **Pictures Save as JPG:** `.jxl` pictures from Zalo are now saved as `.jpg`, so they open in other apps, documents and websites. Zalos takes the JPG version from the Zalo servers, and converts the picture itself when that version is not available. Type a name ending in `.png` to get a PNG. Pictures shown in the chat, the media archive and backups keep their original format (#97).
- **Downloading Several Pictures From the Media Viewer:** the selected pictures and videos are now saved one after another into one new folder, with a single message at the end that tells you how many were saved.
- **Copied Messages Include the Time:** copying several selected messages now puts the date, time and sender in front of each one.
- **Stronger High Contrast Themes:** in both high contrast themes, secondary text, hints, links, icons and dimmed labels are darker (or brighter on dark) so every label reads at least as clearly as the WCAG AAA level, and the chat, input and side areas are set further apart from each other.
- **Easier-to-Spot Latest Messages Button:** the round button that jumps back to the newest message is now filled with the main button colour and carries a larger arrow, so it stands out over the conversation.
- **Calmer Pinned Message Bar:** the pinned message bar now uses a quiet background close to the chat title bar in every theme, so it draws less attention while still standing apart from the chat title bar without a line. The expanded list of pinned messages and the My Documents filter bar follow the same colour, and the list's "Thu gọn" button now has the same size, look and place as the "+n ghim" button that opens it.
- **Mute Options in a Submenu:** right-clicking a conversation, or several selected ones, now shows a single "Tắt thông báo" row that opens a small submenu with the four mute durations, the same way "Phân loại" works, so the menu is shorter.
- **Fewer Lines in Menus:** menus no longer draw a line before Log out, Report, Delete and other destructive actions, and the conversation right-click menu has no lines at all. The screenshot menu drops its title, since each option already says what it does.
- **View Profile Pictures From Conversation Info:** the picture at the top of the conversation info panel is larger and easier to see, the name sits a little further from its edit button, and in a one-to-one conversation clicking it now opens it in the media viewer, the same as for groups. If the person has no picture, it still opens their profile.
- **No More Overwritten Screenshots:** saving a screenshot, or a photo you drew on in the media viewer, now suggests a file name with the date and time, such as `zalos-screenshot_20261223_153045.png`, so a new save never replaces an earlier one.

### Optimized

- **Graphics Memory Freed While Hidden:** with hardware acceleration on (Vulkan or OpenGL), Zalos now releases its graphics memory 15 seconds after the window is hidden to the tray or minimized, so it holds almost no video memory while it waits in the background. Opening the window again rebuilds it, which can take a moment longer for the first frame. On low-end machines that use the simpler render mode, graphics memory is still kept.
- **Less Video Memory With the Window Open:** with hardware acceleration on, the shared texture area that holds small images such as avatars, icons and emoji is limited to 8 MB instead of growing with the window. Measured with Vulkan and a maximized window on a 2560×1600 screen, Zalos now uses about 134 MB of video memory instead of about 198 MB. Avatars and icons no longer keep extra scaled-down copies that they never used, and chat photos keep them only when shown at less than half their loaded size.

### Fixed

- **Forwarded Pictures Arriving as Files:** forwarding a `.jxl` picture now sends it as a picture. Before, it was sent as a file attachment.
- **Pictures Saved With the Wrong Format:** saving a `.jxl` picture under a name ending in `.jpg` or `.png` now writes a real JPG or PNG. Before, the file kept its original format and many apps could not open it.
- **Voice Messages Sent to the Wrong Conversation:** switching conversations, locking Zalos or signing out while recording now cancels the recording. Before, the recording bar stayed on screen in the new conversation, but sending it went to the previous one.
- **Mentions Badge After Restart:** the @ badge and the mentions filter now come back after you restart Zalos, instead of disappearing until someone mentions you again.
- **Pinning in Busy Groups:** pinning or unpinning a message right after someone else changed the pinned list now retries once by itself instead of failing.
- **Endless Reconnecting:** when Zalo refuses the current session, Zalos now waits longer between tries and tells you to sign in again, instead of reconnecting over and over.
- **Zalo Emoticons Match the Phone:** every Zalo emoticon now shows as an emoji that matches the one on your phone. `:+`, `--b` and codes in capitals such as `/-HEART` no longer show as plain text, `:+` and `:-|` are added to the emoji picker, and 25 faces that have no matching standard emoji, such as the headband, smoking and nosebleed faces, are drawn in the same flat style, size and height as the other emoji.
- **Missing Tooltips:** some tooltips did not appear when you pointed at a button; they now always open.
- **Safer File Downloads:** files in messages are only downloaded from Zalo servers, and a message can no longer make Zalos copy a file from your own computer.
- **Link Previews Show the Page Title:** links shared from the Zalo phone app, such as a Google Maps place, now show the page title under the message, for example the place name, rating and type, followed by its address and site name, the same as on the phone. Before, the card repeated the raw link as its title and left the page title out. Copying, searching and replying still use the message text as sent.
- **Menus Behind Settings and the Media Viewer:** opening Settings or another dialog, or the photo and video viewer, now closes any open menu, and moving the mouse over the left navigation bar behind them no longer pops up its menus over the window in front. Right-clicking the empty area around a photo, video or dialog no longer opens the menu of the message or conversation behind it.
- **Clean Exit on Log Out or Shut Down:** when the desktop asks Zalos to close, for example when you log out or shut down, it now quits the same way as choosing Quit from the tray, so the latest messages and settings are saved first.
- **Clearer Outlines on Menus and Popups:** menus, drop-down lists, tooltips, dialogs and other popups now draw their outline, and the separator lines inside menus, in one soft colour picked for each theme: it blends with the menu background yet stays easy to see whatever is behind it, from the conversation list to the chat and message bubbles. High contrast themes get a stronger line. Every other outline and separator in the app now uses the same colour, except the line on the left navigation bar. Menu and popup edges are also drawn on whole screen pixels, so no edge looks thicker or darker than the others at scales such as 125 %, and separator lines across the app no longer flicker darker when you move the mouse over them. The line between folders on the left navigation bar uses its own lighter shade of the bar colour instead of a line that almost disappeared.
- **Search Results in a Conversation:** the list of matches under the in-conversation search bar now has its own raised background, rounded corners and a clearly visible outline, with more room around the result count, and sits slightly inside the chat area, so it no longer blends into the conversation list and the info panel next to it.
- **Memory Trim When Minimized on Wayland:** minimizing the window on Wayland desktops such as KDE Plasma now frees memory after 15 seconds, the same as hiding it to the tray. Before, only hiding to the tray did.

---

## [1.7.0] - 2026-12-21

### Added

- **Select Several Conversations:** right-click a conversation and choose "Chọn nhiều hội thoại", or Ctrl+click it, to select up to 5 conversations. Your selection stays while you switch tabs, filters or search. Right-click a selected row or press "Thao tác" to pin or unpin, mark as read or unread, mute or unmute, add or remove a label, move to or from Other conversations, or delete them all at once. The menu only offers what applies to the selection: when every selected conversation is pinned it offers only unpin, and when they are all muted it offers only unmute. Deleting asks for confirmation first, and one Undo brings back every deleted conversation. If some conversations can't be changed, one notice says how many.
- **Sync Progress in the Chat List:** while history syncs from your phone, or while a backup is being exported or imported, a small card under the conversation search shows what is happening and how far it has got, even after you close Settings. It tells you when to confirm on your phone, and clicking it opens the sync settings again.
- **Link Previews in Conversation Info:** the full Links list has a button in its top corner that shows or hides a preview image for every link that has one.
- **Optional System SQLite:** build with `-DZALOS_SYSTEM_SQLITE=ON` to link the system SQLite (3.45.0 or newer, built with FTS5) instead of the bundled 3.55.0. It is off by default, so AppImage, deb and rpm packages stay self-contained.

### Changed

- **New Flat Design:** areas are now set apart by colour and spacing instead of lines, so the window looks calmer and content stands out. The conversation list, chat, info panel and Settings no longer draw borders between them, message bubbles and cards lose their outlines, and the pinned message bar stays solid in every theme. Settings is regrouped into clearer sections. The light Standard and High contrast themes put white cards on an off-white background, so Settings rows stand out again and the conversation list and info panel are less glaring. The call screen, Kiki and zBusiness follow the same look. Popup outlines and the dividers between rows and menu items stay.
- **Larger Conversation Search:** the search box above the conversation list is taller with larger text, and the top bar of the conversation list, Contacts and the notification center now lines up with the chat title bar, so the search box, its buttons and the chat header icons sit on one line.
- **Edge-to-Edge Rows:** pinned, hovered and selected conversations now fill the full width of the list without rounded corners, so pinned conversations form one calm block instead of separate cards. Contacts categories and contact rows follow the same look.
- **Tidier Conversation Info:** icons, titles and arrows in the conversation info panel line up in one column, and every divider has the same length with a small gap at both edges.
- **Easier-to-Spot Pinned Conversations:** in light themes pinned conversations have a slightly darker background that no longer blends into the list, hovering a row no longer looks like it is pinned, and hovering a pinned conversation darkens it a little more.
- **Bundled FFmpeg 9.1:** the video and audio libraries in the packages move from FFmpeg 9.0.2 to 9.1.
- **Bundled kimageformats 6.33:** the JPEG XL image plugin moves from kimageformats 6.24.0 to 6.33.0.
- **Bundled GLib 2.90.3 (x86_64):** x86_64 packages ship GLib 2.90.3 instead of the system GLib, which includes upstream security fixes. The bundle is built on Ubuntu 22.04, so it needs no newer glibc than 2.35. aarch64 packages keep the system GLib.
- **Video Files:** `.avi` files are treated as video in chat, the media viewer and the file card, matching how they are sent.
- **Image Files:** `.bmp` files are sent and shown as files, not as photos.
- **Storage Sizes:** storage usage shows KB and MB with one decimal and GB with two decimals.
- **Profile Cover:** the camera button on the cover photo is removed. While editing your profile, a note explains that the cover photo can only be changed in the Zalo app on your phone.
- **Bundled Emoji Font Twemoji 17.0.3:** the colour emoji font moves from Twemoji 14 to Twemoji 17.0.3, so newer emoji get colour artwork, the family emoji uses its redesigned artwork, and the three hearts 🩵 🩶 🩷 render in colour instead of as blank boxes.
- **My Documents Filter Bar:** the filter bar under the My Documents header uses the same background as the pinned message bar.
- **Faster Media Viewer Open:** opening a photo or video from the chat builds the media list once instead of twice.
- **Wider Conversation Info Panel:** widened the conversation info panel from 280 dp to 320 dp (overlay threshold raised from 620 dp to 660 dp) so media grids, file names and member rows have more breathing room.
- **Smoother Conversation Switching:** the missed-call list in the notification center now has its own index, so switching conversations no longer scans every stored message, which kept large histories slow to switch.
- **Faster Media Auto-Save During Sync:** saving each message to the media archive reuses its prepared database queries instead of preparing them again, so phone sync with media auto-save spends less time on the main thread.
- **Lighter Call Background:** a custom chat background behind a call is decoded at most 1280 px wide instead of at full photo size.

### Fixed

- **Search in My Documents File View:** pressing message search while My Documents shows its files now leaves the file view and opens the search bar, instead of opening it hidden behind the file list. Switching to the file view closes an open search.
- **Conversation Info Photos/Videos:** the full Photos/Videos list shows 4 items per row again instead of 3.
- **Conversation Info Files:** each file in the full Files list shows a coloured tile with its type (PDF, DOCX, XLSX…), plus its size and date, like file cards in the chat.
- **Sign-In Device Shown as Windows:** Zalo no longer reports a new Zalos sign-in as coming from Windows. Zalos now identifies itself as Chrome on Linux, with a Chrome version that keeps up with current releases. Sessions you are already signed in to keep working as before; sign out and scan the QR code again to see Linux in Zalo (#93).
- **Custom Accent Colour Popup:** the popup sizes itself to its content and stays inside the window instead of running past the right edge.
- **Call Screen in Light Themes:** on a call without video, the caller name, call status and corner buttons use the theme's text and button colours, so they stay readable on a light background. When a call ends, the dark shade and button bar at the bottom are hidden.
- **zBusiness Package Card:** an inactive package no longer shows white text on a light card, and the benefit check marks are no longer white circles in dark themes. The package name follows the app language right after you switch it.
- **First zBusiness Catalog:** the add-catalog button appears when you have no catalog yet, even if your package allows only one.
- **Drafts in Locked Groups:** in a group where only admins can send messages, or one you were removed from or that was disbanded, typing while the message list has focus no longer creates a hidden "[Draft]" that can't be removed. A draft saved before the group was locked is cleared when the lock is detected (#94).
- **Emoji in Shortened Text:** desktop notifications, reaction previews, label names, send-failure notices, update notes, GIF searches and screenshot text no longer cut an emoji in half when they shorten long text, so they no longer end in a broken character.
- **Screen Share Frame Rate:** sharing your screen through the desktop portal sends the intended 10 frames per second instead of about 7.
- **Confirmation Dialog Width:** at 125–150 % interface scale, confirmation dialogs (unfriend, leave group, delete catalog, clear storage…) are no longer much wider than intended.
- **Link and Location Cards:** link and location cards in the chat grow with the interface scale, like contact cards.
- **Old Changes Received Again After Quitting:** quitting Zalos soon after a group or conversation change arrived no longer makes the server send that change again on the next start.
- **My Documents in English:** items without a title show "Photo", "File", "Link", "Shared location" or "Bank transfer details" when the app language is English.
- **Call Timer:** the call duration no longer wraps after 99 minutes.
- **Screenshot Language:** screenshot notices follow the app language instead of always using Vietnamese.
- **Screenshot File Name:** a screenshot saved as `.gif` or `.bmp` is written as `.png` with the extension replaced, not `name.gif.png`.
- **RPM Source List:** the RPM build writes its file list to a unique temporary file instead of a fixed `/tmp` path, so two builds at the same time no longer overwrite each other.

## [1.6.5] - 2026-12-20

### Added

- **Quick Reply When Declining Calls:** decline a one-to-one incoming call with one of your quick messages from the arrow beside Decline. The message goes to the caller; if it can't be sent, the call keeps ringing.
- **Speaker Layout in Group Calls:** a Speaker layout puts the person who is talking in the main tile, and the speaker's tile gets a green border. Choose Auto, Speaker or Grid from the Layout menu.
- **Remind Me from a Message:** text messages in the open chat have a Remind me menu with +10 minutes, +1 hour, tonight at 21:00 and tomorrow at 08:00.
- **Send With Ctrl+Enter:** Settings › Chat can send with Ctrl+Enter, so Enter starts a new line. Enter stays the default.
- **Notification Center:** the bell in the sidebar header lists reminders in the open chat, friend requests, missed calls and unseen reactions. It has filter tabs for reminders, friend requests, missed calls and reactions (tap a tab to filter, tap again to clear), and Mark all as seen. Missed video calls have a video icon. Seen state is saved on this computer. Reminders whose time has passed are left out, and friend requests show no time because the server does not send one.
- **Notifications While Zalos Is Open:** a new option raises notifications even while the window is focused or the open chat gets new messages. It is off by default.
- **Encrypted Sign-In Session:** the saved sign-in session is encrypted with a key kept in your desktop keyring. Without a keyring the session is still saved with owner-only file access, and Security shows a notice.
- **Block and Report in One-to-One Chats:** the conversation info of a one-to-one chat has Block/Unblock and Report buttons next to Delete conversation, with Block before Delete. Blocking stops messages and calls from that person. Report asks for a reason, and Other needs a short description.
- **Screenshot Delay and Annotations:** The screenshot menu on the navigation rail can delay a capture by 0, 3 or 5 seconds. Before saving, copying or sending a capture you can draw arrows, boxes, text and pen strokes on it.

### Changed

- **Sidebar Header:** the separate Create group button is gone. The Add friend button now shows a plus icon and opens a menu with Find & add friend, Create group and Join group via link.
- **Contacts Header:** the search field and the add-friend button use the same style and height as the chat list header.
- **Screenshot Menu:** the delay is one row on the navigation rail that cycles through 0, 3 and 5 seconds, and the capture rows are named "Capture screen with Zalos" and "Capture screen hiding Zalos".
- **Notification Settings:** the extra line under the Notifications title is removed.
- **Conversation Tabs:** when Priority is split, the Other tab sits next to Priority instead of after Unread.
- **Contacts Width:** the contacts list keeps the same width as the chat list, so switching tabs no longer resizes the bar.
- **Conversation Bar Settings Icon:** the Conversation bar tab in Settings uses a list icon instead of a filter icon.
- **Contacts Detail Header:** the top bar of each contacts section is 56 dp, the same height as the chat header.
- **Security Settings Order:** the sign-in session encryption card sits at the top of the Security tab.
- **Stranger Settings:** the stranger message and stranger call toggles in Privacy no longer show a description line.
- **Label Count Setting:** the "Show chat count on each label" toggle sits right below "Show labels on navigation bar".
- **Deleted Account Name:** a conversation with a deleted account shows the name "Zalo user" in conversation info, and its alias button is hidden.
- **Sign-In Layout:** the browser-session sign-in button sits directly under the QR code. The phone number tab is gone, since phone sign-in was removed.
- **Larger Sign-In QR:** the QR code on the sign-in screen is larger (up to 320 dp), and it no longer opens a zoomed view when clicked.
- **Profile Editing:** Edit profile turns name, status, birthday and gender into inputs in place, with a Save button. Photo edit icons appear in the same mode. Escape leaves edit mode without saving.

### Removed

- **Phone Sign-In Form:** the phone number and password form on the login screen is removed. Zalo Web does not accept password sign-in from third-party apps, so sign in with the QR code or the browser-session button, which is now the only other option. Its "Other sign-in methods" heading is removed too.

### Fixed

- **Notification Panel Hover:** moving the pointer over the right side of the notification panel no longer opens the sidebar's filter menus behind it.
- **Disappearing Messages Icon:** the timer icon in conversation info uses the same blue as the section icons in the panel.
- **Linked Device Icons:** the device icons in Security settings are shown bare, without a round background.
- **Wide Photo Previews in My Documents:** photo and video previews in the My Documents list stay square, so a very wide photo is cropped to the square instead of stretching its preview over the file name and time.

### Optimized

- **Chat Scrolling in the Core:** the scroll position, following the newest message, the new-messages counter, loading older history and jumping to a message moved from the interface into a C++ scroll policy, so the message list only applies its results.
- **Message Layout Data in the Core:** each message's row kind, card kind and layout flags are model roles computed in C++, so message rows choose their layout from typed values instead of checking strings in QML.
- **Cached Link Text per Message:** linkified text, link card descriptions and extra card data are built once per message and kept in a 2 MB cache, instead of being rebuilt every time a row is shown.
- **Composer, Message Menu and Conversation Switch in the Core:** sending a composed message, building the message menu and switching conversations (draft saving and the scroll target) moved from the interface into the `ChatController`.
- **Smaller Nix Build Image:** the Nix build image no longer pre-builds aarch64 native build tools, clears the Nix cache within each pre-build step, and turns on store deduplication, so it is smaller to push and pull.

## [1.6.4] - 2026-12-19

### Added

- **Musl Test Suite:** `docker compose run --rm build-musl` and `docker compose run --rm test-musl` build the app and run the CTest suite on Alpine 3.25.1 (musl libc, Qt 6.12.1). Packages stay glibc-only; this is a build-and-test check for musl users (#89).
- **Long Message Split Check:** a new `test_spec` suite checks how long messages are split into several parts on 1,500 random messages per run (Vietnamese with and without precomposed accents, emoji sequences, @mentions, text styles). Every part must stay within Zalo's size limit, keep the text in order with nothing lost, keep every @mention whole and in exactly one part, keep each style on the same characters, and never cut a character in two.
- **Memory Budget Report:** a new system test fills 40 chats with synthetic messages, opens and searches them, loads avatars and photos, then measures how much memory each cache really holds (text formatting, images, database) and checks that hiding the app keeps only the open chat in memory. The numbers are written to `memory_budget.json` in the build folder so later changes can be compared.
- **Custom Accent Colour:** click the multicolour swatch next to the accent presets in Appearance to open a colour picker with a hue bar, a saturation and brightness area, and a hex code field. The app derives the buttons, hover and navigation colours from the chosen colour, and lightens it when it would be hard to read on the current background.
- **Sender Avatars in Notifications:** desktop message notifications show the sender's avatar, or the group's avatar, when it is already loaded. They fall back to the app icon while anti-peeking is on or the app is locked.
- **Official Account Cards:** template cards from official accounts show their real title, description, image and button, instead of the generic "You have a new message" line.
- **Memory Allocator Check:** a new `test_allocator` suite checks that the low-memory settings of the built-in memory allocator are active, that transparent huge pages are off, that `MIMALLOC_*` environment variables set by the user still take priority, and that a background thread gives memory back after a heavy task.
- **Message Database Checks:** a new `test_sqlite_db` suite checks the built-in message database layer: how every kind of value is saved and read back (compared with what the previous engine did), empty text versus missing values, reusing a saved query for many messages, busy timeouts, and reading while another part of the app is writing.
- **Realtime Connection Checks:** new `test_ws_codec` and `test_realtime_socket` suites check the built-in realtime connection against a local test server: the connection request, message framing and its size limits, invalid text, ping replies, how a connection is closed, secure connections, and connecting through a proxy.

### Changed

- **Call Screen Background:** the ringing call screen uses the chat background (colour or image, with the same opacity and theme colours) instead of always showing the caller's avatar.
- **Quick Reaction Strip:** hovering the quick reaction emoji in a chat shows the same scrollable strip of reactions as the message menu. The message menu no longer has that strip.
- **Default Quick Emoji Picker:** the default quick emoji setting has a smiley tile at the end of the same row that opens every reaction Zalo supports; once a reaction outside the row is chosen, the tile shows that emoji, so any of them can be picked.
- **Conversation Menu Icons:** rows in the conversation right-click menu no longer show icons.

### Fixed

- **Smoother Camera in Calls:** many built-in webcams give only 10 frames per second in their uncompressed HD mode. The app picked that mode and sent about 10 frames per second even when the connection allowed 24. It now picks a camera mode that gives at least 20 frames per second. The app also dropped every other camera frame when the camera ran close to the call's frame rate (common in dim rooms), halving it; frames are now spaced evenly instead. When the call quality goes up during a call, the app also no longer restarts its video encoder, which used to send an extra full picture each time.
- **Video Size Requests in Group Calls:** the app now tells the call server how large each member's video is shown and asks for a matching quality, as the official desktop app does. A pinned or full-window member can then be received sharper when their device sends a larger picture; phones that send only one small picture look the same as before. Before, every member was requested at the lowest quality whatever the tile size.
- **Reminder Times Without a Time Zone:** on systems with no time zone set (common on Alpine and other musl distros), chat reminders for a preset hour or a typed date and time were set one second early and showed as 7:59 instead of 8:00.
- **Mention Colour Follows Theme:** @mentions and links change colour when the theme changes, without restarting.
- **Calls From Profile:** the voice and video call buttons on a profile now call that contact, instead of doing nothing when that chat is not open.
- **Offline Data Flushed on Close:** the offline database writes its pending changes to the main file when the app closes, and shutdown always waits for the background sync worker to finish (PR #91).
- **Chat Background Opacity:** the default background opacity is 90% (was 15%), and the slider now goes up to 90% (was 80%). Existing users keep the value they already saved.
- **Sharp Emoji:** the colour emoji font is now Twemoji (COLR v0 vector outlines, 1.4 MB), so emoji stay sharp at every size instead of a fixed bitmap. Emoji artwork is CC BY 4.0.
- **Realtime Connection Behind a Proxy:** the live connection and image downloads now follow the system proxy settings, so messages arrive on networks that require a proxy.
- **Avatar Backgrounds Use the Original Image:** the chat and call backgrounds set to the avatar use the full-size avatar (240 px) instead of a small, circle-cropped copy, with the same frosted blur and tint as contact cards.

### Optimized

- **Smaller Database Cache:** the offline database keeps at most 4 MB of recently used data in memory instead of 16 MB. Measurements on a 40,000-message history showed no difference in startup, saving messages or search speed, and the app uses up to about 12 MB less memory while it syncs a lot of messages.
- **Clean WAL on Close:** the offline database runs a WAL checkpoint (`TRUNCATE`) before it closes, so the `-wal` file is written back and emptied on exit; `sqlite3_close` does not always do this on musl builds.
- **No Orphaned Sync Worker:** shutdown waits for the background sync worker instead of giving up after a 3 s timeout and leaving the thread to clean itself up later, which removes the orphan path.
- **Chat History Loads Off the Interface Thread:** the cached history of a conversation is read and decoded in the background, so the first page appears without freezing the window when a long chat is opened.
- **Lighter Animated Stickers & GIFs:** animated stickers and GIFs load only while they play (in view, or under the pointer in the sticker picker), so off-screen animations no longer keep memory.
- **Lower Memory in Offline Storage:** saved messages reuse their compression buffers instead of allocating new ones for every message.
- **Low-Memory Allocator Settings in Every Package:** the memory settings of the built-in allocator are now part of the app itself, so the RPM, DEB, Arch, Nix, Flatpak and Snap packages get them too; before, only the AppImage set them at launch. Three of these settings were applied to the wrong option and are now correct, and transparent huge pages are turned off for the app process. The log shows the active settings at startup and the memory in use after the app is hidden.
- **Memory Returned After Heavy Background Work:** background threads give their free memory back to the system when they finish heavy work, such as loading chat history, backing up or restoring data, syncing history from the phone, decoding or saving images, and reading files to send. Avatar loading does this once a batch of avatars is done.
- **Built-In Message Database Engine:** the local message database (SQLite 3.55.0 with full-text search) is now built into the app instead of coming through a Qt plugin. Every package gets the same database engine, the Qt SQL module and its plugin are no longer shipped, and saving messages and loading chat history read values directly without an extra conversion step. The database files are unchanged, so no migration is needed.
- **Built-In Realtime Connection:** the connection that delivers new messages instantly now uses a small client built into the app instead of the Qt WebSockets module, which is no longer shipped. It sends exactly the same connection request as before, follows the system proxy, and reconnects the same way after a network drop.

## [1.6.3] - 2026-12-18

### Added

- **Personal Sticker Pack Sync & Welcome Suggestions:** added a toggle button in the sticker picker header to add or remove sticker packs in your synced Zalo personal sticker list (`/api/message/sticker/personalized/update`), and display welcome sticker suggestions (`/api/message/sticker/suggestion`) when the Recent tab is empty.
- **System Proxy Support:** enabled Qt system proxy configuration (`QNetworkProxyFactory::setUseSystemConfiguration`) so HTTP requests and WebSocket connections respect OS and environment proxy settings automatically.

### Optimized

- **Smoother Conversation List:** the last-message preview of each conversation (including "[Draft]" / "[Bản nháp]") is prepared in C++, so scrolling the list does less work per row. The preview switches language at once when the app language changes.
- **Smoother Chat & Menus:** chat bubbles compute their text and state in C++ instead of QML, and popup menus are positioned in C++, so opening menus and scrolling chats do less work.
- **Lighter Composer & Viewer:** sending a message, attaching several files at once and opening the image viewer or annotations run fewer steps in the interface, so they respond faster. Behaviour is unchanged.
- **Archive Label Fix:** the swipe-archive label ("Main chats" / "Other chats") now updates immediately after archiving.
- **Lower Chat & Idle Memory Usage:** kept plain chat message bubbles on `Text.PlainText` (without allocating `QTextDocument`) while formatted/rich bubbles use `Text.RichText`, disabled duplicate Qt Quick pixmap caching on chat photos and media-run thumbnails, halved the message list off-screen `cacheBuffer` (`height * 0.75`, min `600dp`), capped in-memory raw message cache (`256` / `128`) when `offline.db` is active, and triggered background memory/texture trimming after `15 s` when minimized as well as when hidden to the tray.
- **100% QML AOT Coverage:** moved multi-call poll-vote and contact/conversation-open handlers into C++ (`submitPollDraft`, `openContactAtRow`, `openConversationAtRow`), added `MediaRunLayoutBox` and `PopupPlacement.mapItemToOverlay`, and eliminated all remaining QML side-effect and type-shadowing blockers (`15,567 / 15,567` functions compiled ahead-of-time).

### Changed

- **Profile Name Colour:** the name on a profile is always white with a black outline, in both light and dark themes.
- **Unknown Contact Avatar:** contacts whose name is not known show the default person icon on the accent colour instead of initials such as "NZ".
- **@all Suggestion Icon:** the @all entry in the mention list shows an @ icon on the accent colour instead of the letter "A".

### Fixed

- **Delivered Receipts Without Message ID:** 1-1 delivered receipts arriving with only a timestamp now resolve the latest outgoing message at or before that time so the delivered checkmark persists reliably.
- **Call Hold/Unhold Responses:** answering peer hold/unhold requests during a 1-1 call now sends the expected `/api/voicecall/holdresp` and `/api/voicecall/unholdresp` acknowledgements.
- **Group Pin Board Fallback:** when `/api/board/pin/list` returns empty or fails, group pins fall back to `/api/board/list`.
- **Missing Sticker Pack Titles & Covers:** personal sticker packs absent from the default catalog now fetch their title and cover via `/api/message/sticker/category/detail`.
- **Mention Display:** messages with an @mention no longer show raw style text (`a{color:...}`) before the mention.
- **Formatted Message Persistence:** styled text messages preserve their formatting (`styles` in `params` / `textProperties`) when saved and reloaded after restarting Zalos.
- **Sticker Pack Bar Scroll:** selecting a sticker pack no longer resets the horizontal sticker pack bar back to the beginning.

## [1.6.2] - 2026-12-17

### Added

- **Tinted Light Style:** added the "Ánh màu" (Tinted) style under Zalo Light in Appearance settings, subtly tinting the window background, conversation list and inputs with your chosen accent colour.
- **Arch Linux Packages & Pacman Repository:** added `.pkg.tar.zst` (`x86_64` and `aarch64`) release packages and a GPG-signed Pacman repository (`arch/$arch`) alongside APT and DNF.
- **Delete Conversation:** conversation info has a "Xóa hội thoại" button in the row of actions under the avatar, like Zalo PC. It asks for confirmation, deletes the conversation's messages for you on every device, and can be undone for a few seconds, the same as "Xóa hội thoại" in the chat list menu (#85).
- **Data by Chat:** Settings → Storage lists the chats whose photos, videos, files and voice messages are saved on this computer, largest first, and clears the saved data of one, several or all of them at once. Messages are kept and nothing is deleted from the Zalo account (#85).
- **Reminder Details:** clicking a reminder in conversation info, or the reminder notice in a chat, opens its details: title, time and repeat. In groups it also has "Tham gia" and "Từ chối" buttons with the number of people who answered, and a list of who joined and who declined.
- **Edit Reminders & Notes:** reminders can be edited from their details (title, time, icon, repeat), and pinned group notes have a "Sửa" button.
- **Contact Card from a Phone Number:** typing only a phone number in the message box shows the matching Zalo account above it, with a button to send its contact card instead. The lookup waits until you stop typing, remembers results, and stops for the session if Zalo's hourly phone-search limit is reached.
- **Create Notes:** in group chats the "Thêm công cụ" menu of the message box has "Tạo ghi chú". It asks for the note text and creates a note pinned in the group, the same as Zalo PC.
- **GIF Categories:** the GIF tab shows Zalo's GIF categories as buttons under the search box; clicking one shows its GIFs and clicking it again goes back to trending.
- **System yyjson for Packagers:** the CMake option `ZALOS_SYSTEM_YYJSON` (off by default) builds against the distribution's yyjson 0.8.0 or newer instead of the bundled 0.13.0, found through pkg-config or yyjson's CMake package, so distribution packages pick up yyjson fixes without a new Zalos release; the Nix package now uses it (#84).

### Changed

- **Group Link:** "Sao chép link nhóm" moved from the conversation info actions to the chat header, left of the search button (in the "Thêm" menu when the window is narrow); its place in conversation info now holds "Xóa hội thoại".
- **Group Actions:** in conversation info, "Thêm thành viên" comes before "Quản lý nhóm", and "Giải tán" uses the create-group icon with a minus instead of a plus, so it is not confused with "Xóa hội thoại".
- **Sticker Suggestions:** suggestions follow Zalo's list of sticker keywords, so phrases of several words such as "chúc mừng" are matched, with or without Vietnamese accents, and ordinary words no longer trigger a lookup. Until the list loads, the last word is used as before.
- **Profile Cover:** the profile shows its cover photo as it is. The name uses the theme's text colour (dark in light themes, light in dark themes) with a soft contrasting glow, so it stays readable on any photo and its edges look smooth instead of jagged.
- **Contact Card Cover:** the cover is very lightly blurred and washed with the theme's background colour only as much as the name and phone number need to stay readable, in light and dark themes.
- **Text Selection:** selected text in every text box, the profile and messages uses the accent colour with matching text, the same as the message box.
- **Blocking While Signed Out:** blocking or unblocking someone while signed out now says you need to sign in, instead of changing it only on this computer.
- **Error Messages:** more failed actions show the specific reason Zalo gave instead of a generic error.
- **Memory Use:** reactions are kept in memory only for the open chat and loaded per page in the background, saved-media lookups, group member lists and formatted messages use bounded caches, so a large history uses less memory and opens faster.
- **Create Poll:** a cleaner, more compact layout: the question on top, options with a small "Thêm lựa chọn" button, and all settings and the deadline in one card without explanation lines; the window fits its content.
- **Group Call Picker:** the member list shows at least 3 and at most 7 people and scrolls when the group has more; the window fits the list.
- **Navigation Rail Buttons:** in dark themes, hovering, pressing and the selected button are all tinted with the accent colour and get stronger in that order, so the selected button stands out more than a hovered one and stays visible with darker accent colours. In light themes the selected button's icon uses the accent colour instead of always blue.
- **Picker Rows:** the member pickers in "Tạo nhóm" and group calls use the same round check box as the other pickers.

### Optimized

- **Lower Memory Footprint & Tray Trim:** minimized/background trim now also releases SQLite's page cache (`PRAGMA shrink_memory`), formatted message HTML cache, SVG/emoticon icon caches, `QPixmapCache`, and transient failed-avatar URL sets; foreground avatar and media in-memory caches were halved (16→8 MiB and 24→12 MiB) to reduce duplication with Qt's pixmap cache; `ConversationModel` stores filtered row indices instead of copying full `ConversationItem` structs.
- **Shared QML Components & AOT Coverage:** extracted reusable `ZHoverCloseTimer` (replacing duplicated menu hover-close timers) and `ZMultiPickList` (unifying multi-select search/pick lists across 5 modals), moved popup/submenu placement math into `PopupPlacement`, removed unused model/bridge shims, and resolved side-effect/typing AOT blockers across chat, viewer, modals, and sidebar QML (15,607 / 15,648 = 99.74% compiled AOT).
- **Faster Local Build & Test Loop:** local `fast-dod.sh` compiles the Debug test tree once without duplicate QML AOT compilation (`-DZALOS_QML_AOT=OFF`), reads `.aotstats` from the Release AppImage tree (`ZALOS_AOTSTATS_DIR`), balances `test_system_ui` and `test_system_data` shards, reuses `zalos_test_pch` across all unit tests, and caches the patched Qt runtime tree with `zstd -3` locally (~334 s → 195 s).

### Fixed

- **Bank Card Holder Name & Duplicate Detection:** bank cards with an account holder name now show it on its own line below the bank name, parse additional Zalo payload keys (`holderName` / `accountName`), load saved bank accounts at startup to backfill and persist holder names across restarts, detect duplicate bank accounts with a clear error message when adding or editing, and add a bank accounts shortcut button to your own profile.
- **Accent Colour in Dark Themes:** changing the accent colour now recolours the navigation rail buttons immediately, instead of only after clicking them again.
- **Friend Request Button:** a stranger's profile now shows the real request state from Zalo: "Thu hồi lời mời" when you already sent one (even after closing and reopening the profile) and "Đồng ý kết bạn" when they sent you one, instead of always "Kết bạn".
- **Menus in Narrow Windows:** clicking with a touchpad no longer counts as touch, so menus in a narrow window keep their normal size beside the sidebar instead of stretching across the window; on touchscreens the bottom-sheet menu keeps the normal menu width too.
- **Search Freezing:** typing in the sidebar search or the in-chat search no longer freezes the app while messages are searched. Searches run in the background and only the latest query's results are shown. Searching a large message history is faster thanks to a prefix index; the index is rebuilt once in the background after updating (#86).
- **History Deletion Freezing:** clearing a chat's history or deleting a conversation runs in the background in small batches, so a long conversation no longer freezes the app.
- **Opening Far Search Results:** a message found far back in history loads in the background instead of blocking the app.
- **Unread Counts:** unread counts of conversations that are not open are counted in the background, so a long history no longer slows login and sync.
- **Cover Photo Corners:** contact cards and profiles no longer show cut, smudged or bleeding corners on cover photos, and the profile's top border is no longer hidden under the cover.
- **Seen While Away:** messages arriving in the open chat while Zalos is minimized or in the background are no longer reported as seen; they count as unread and are marked seen when you come back to the window, like Zalo PC.
- **Voice Messages from Phones:** voice messages play the AAC copy Zalo provides instead of the phone's AMR file, which Zalos could not play.
- **Sending Voice Messages:** Zalos also accepts the upload confirmation Zalo sends for voice messages, so sending one no longer waits for the two-minute timeout.
- **Image Viewer Zoom:** one mouse-wheel notch zooms 25%, the same as the zoom buttons; touchpad scrolling no longer zooms in big jumps and a sideways swipe no longer zooms out.
- **Building Without OpenH264:** Zalos builds again when the OpenH264 headers are not installed; video calls then show as unavailable, as intended.
- **Group "Seen By" Names:** hovering the seen avatars under a group message shows the names of the members who saw it, instead of an empty tooltip.
- **Quick Schedule Times:** the "18:00" and "08:00" buttons in "Hẹn giờ gửi tin nhắn" schedule the message for the next time the clock shows that hour, instead of doing nothing.
- **Messages Not Saved After Updating:** while the search index was rebuilt in the background after an update, a message arriving at the same moment could fail to save, and saving could then keep failing until Zalos was restarted. The rebuild no longer leaves a gap, and a failed save no longer breaks later ones.
- **Long Message IDs:** very long numeric message and account IDs from Zalo no longer lose their last digits.
- **Cleared Reactions:** a reaction added after its sender cleared their earlier reactions on a message is no longer lost when Zalos restarts.

## [1.6.1] - 2026-12-16

### Added

- **Default Cover Photo:** profiles and contact cards without their own cover photo show Zalo's default cover picture instead of a plain background. It is downloaded once and kept in the local picture cache, and the text on it adapts to the picture.
- **Accent Colours:** added Brown and Gray accent colour options in Appearance settings, with Gray placed at the end of the palette.
- **Long Messages:** text longer than one Zalo message (3000 bytes) is split like Zalo PC — at line ends first, then between words — and sent in order; mentions and emoji are never cut, formatting carries over and a reply quote stays on the first part.
- **Input Limit:** the composer, drafts and scheduled messages stop at 150,000 characters with a notice; an oversized draft is not saved.
- **Group Member List:** clicking the member count under a group's name opens the detailed member list in conversation info.
- **Join Requests:** group admins see a banner with the number of people waiting for approval, and "Xem" jumps to the pending list in group management; the count updates when new requests arrive.
- **My Documents:** items can be deleted one at a time or several at once, and new Video and Voice filters sit next to the existing tabs.
- **Product Photos:** products can have a photo picked from the computer, with Zalo's size and count limits.
- **Catalog Limits & Sharing:** product and catalog names, descriptions and prices follow Zalo's length limits, the catalog and product count limits show a clear message, the last catalog can't be deleted, and each catalog has a copy-link button.
- **Business Tools:** products can be deleted in bulk, and auto-reply can run all day or within a chosen time of day, including overnight.

### Changed
- **Contact Card & Profile Covers:** cover photos show without a fading overlay, and the name, phone and copy icon on a contact card over a cover, and the name on a profile over its cover, use a shade from white through grey to black, chosen so they stay readable against the photo behind that text; on the light theme the card's text is white.
- **Loading & Sending Motion:** conversation and contact lists show placeholder rows while they load, a new message rises into place as it is sent, a new reaction pops in, and the composer shakes when a message is over the character limit.
- **Kiki Assistant:** the Kiki button in the sidebar shows when it is turned on in Settings and opens the real Kiki page in the browser; the built-in sample replies were removed.
- **Mentions:** @mentions in messages are no longer shown in bold.
- **Smoother Avatars and Photos:** avatars and photos that are already loaded appear instantly without a grey flash or fade; the placeholder and fade only show when loading actually takes time, and more avatars stay in memory.
- **My Documents Search:** searching My Documents ignores Vietnamese accents, like the chat list and message search.

### Fixed
- **Messages Missing After Switching Chats:** a chat opened while the connection was weak or down now loads its history once the connection is back, and a failed history load is retried on the next open instead of staying empty.
- **Link Cards from Official Accounts:** link cards from official accounts and Zalo show their thumbnail and description when the message provides them, including single-line template messages that previously showed only the title.
- **Call Window Sharing:** sharing the screen in a 1-1 call no longer shrinks the call window to the corner, matching group calls; the small call window's bottom controls blend into its border.
- **Rail Menus in Portrait:** right-click menus from the navigation rail (label folders, account, screenshot, zBusiness) stay beside the rail and no longer stretch across a narrow portrait window.
- **Avatars on a Weak Connection:** when an avatar fails to load because of a network hiccup, Zalos keeps a neutral circle and retries instead of falling back to initials or the default icon.
- **Deleting in My Documents:** the message menu says "Xóa tệp" only for files; other items say "Xóa tin nhắn".
- **Weak Connection Call Banner:** the "Weak connection" badge during a call now sits below the call timer instead of overlapping the elapsed time (#83).
- **Sign-out Leftovers:** replies to business tools, pins, sticker categories and polls that arrive after signing out no longer write the previous account's data into the next session, and a reconnect no longer clears the syncing state of a newer sync.
- **Block & Status Notices:** blocking, unblocking and status changes report success only after Zalo confirms them.
- **Scheduled Messages:** sent and cancelled scheduled messages are removed instead of kept for the whole session.
- **Resending Failed Messages:** "Gửi lại" keeps the mentions, formatting, reply quote and urgency of the failed message.
- **Videos Shown as Folders:** videos sent from Zalos appear as files on Zalo PC instead of folder cards.
- **Formatting from Zalo PC:** text with several styles at once (for example bold and red) keeps all of them instead of showing as plain text.
- **Phone Sync Stopping Early:** a conversation with nothing new on the phone no longer ends the whole phone sync; other per-batch errors keep the sync going and that part is fetched again next time.
- **Sending Products:** sending a product from Business Tools posts one message with its name, price, description and image link instead of an image plus separate text.
- **Auto-reply Audience:** auto-reply rules aimed at audiences Zalos cannot edit are shown read-only and keep their recipients instead of being cleared on save.
- **Product Catalog on Personal Accounts:** opening Product Catalog no longer fails with an error on accounts that haven't used it yet; Zalos turns the catalog on like Zalo PC does, explains when Zalo hasn't made it available, and loads every product instead of only the first 100.
- **Business Benefits:** the business account benefits list no longer shows made-up numbers.
- **Blank Gaps in Chats:** switching between conversations no longer leaves empty gaps between messages or a blank space under the last message that hid newer messages.
- **Deleting a Conversation:** messages that arrive while a conversation is being deleted are kept, and a notice tells you when the local history couldn't be cleared.
- **Reconnect Delays:** a connection that drops right after signing in no longer resets the reconnect delay, so repeated drops back off instead of retrying every few seconds.

### Optimized

- **Smoother Screen Sharing & Calls:** screen share frames are scaled to the size they are sent while they are captured, so sharing several monitors no longer builds a full-resolution picture each frame; incoming call video is copied fewer times, and group call tiles that are hidden skip decoding until they are shown.
- **Lighter Photos & Contacts:** rounded photos no longer reload on every small resize step, contact rows create their tooltip and invite buttons only when needed, and copying a photo or reading a local file no longer blocks the interface.
- **Faster Unread Counts & Recalls:** unread counts for conversations that aren't loaded no longer scan every message, and a batch of incoming messages looks up recalls and deletions once per conversation.
- **Smaller Offline Database & Faster Backups:** compressed offline message payloads with Zstandard (keeping full compatibility with existing zlib rows), switched bulk backup and manifest JSON parsing to `yyjson`, and replaced large model lookup maps with flat `unordered_dense` tables.
- **Native UI Offloads & Faster Networking:** replaced QML `Canvas` spinners (`BusyArcItem`) and image-annotation canvases (`AnnotationCanvasItem` with worker-thread export), flattened chat media-run grids and group-call tiles into typed C++ models, moved combo-box width measurement, message/modal selection (`SelectionSet`), shared conversation items (`ConversationSharedModel`), and modal/emoji lists to C++, precomputed `ThemeManager` color tokens for near-100% QML AOT compilation, and enabled `curl_multi` + HTTP/2 multiplexing for media downloads.
- **Updated Bundled Libraries & Packaging:** upgraded bundled SQLite to `3.55.0` and Flatpak OpenH264 to `2.7.0`, added `zstd` build dependencies to Nix and RPM specs, and added `fcitx5-qt` licensing notices.
- **Leaner QML Runtime:** removed `QtQuick.Effects` (`ZBlurEffect` and `ZMaskEffect`) and redundant `QtQuick.Window` imports completely, moved `ZRoundedImage` rounded-corner shaping onto background worker threads in `AvatarImageProvider` (works identically on Vulkan, OpenGL and Software renderers), and added optional Profile-Guided Optimization (`ZALOS_PGO_MODE` / `ZALOS_ENABLE_PGO`).
- **Smoother Chat Scrolling:** replaced per-row `TextEdit` message bodies with lightweight `Text` (activating selectable `TextEdit` only on demand), gated hover action toolbars while scrolling, enabled pixmap caching and display-sized decoding for chat photos, moved image disk existence checks off the GUI thread, and preloaded cached chat history asynchronously before reaching the top.
- **Message Reparse:** a cache upgrade step that could not start a write no longer skips those messages; it retries with a short pause.
- **Screen Sharing:** the temporary screenshot file lives in the private Zalos folder, the screen-share queue is capped, and call helpers start with the system environment instead of the bundled libraries.
- **Nix Builds:** the Nix source set includes `third_party`, so source builds find the embedded allocator.
- **Smoother Chats:** a message confirmed out of order moves its row instead of reloading the whole conversation, deleting messages removes only those rows, editing one message keeps the formatting cache of the others, and the unread badge is counted in one pass.
- **Faster Search & Lists:** global message search uses a new time index (built in the background), My Documents and label pickers filter after a short typing pause, and the group call strip and poll previews create only the rows they show.
- **Lighter Message Rows:** tooltips are created on hover only, and message cards, the chat area, call screen, chat list and conversation info are split into smaller lazily loaded parts.
- **Calls & Screen Share:** call messages between Zalos and its call engine are reassembled in linear time, and screen frames are downscaled while copied instead of after.
- **Less Startup Work:** unused translations and call code were removed, the input method check waits at most 300 ms, and the desktop theme settings file is read once.

## [1.6.0] - 2026-12-15

### Added

- **Midnight Blue Dark Theme:** a deep navy dark variant joins Standard, Pitch Black and High Contrast in Appearance settings.
- **Accent Colour:** choose from ten accent colours in Light and Dark modes while keeping text and links readable.
- **Community Badge & Settings:** Community groups show a Community indicator in Conversation info and Group management, hide the Upgrade to Community button once upgraded, and show the member-list privacy lock only for Communities.
- **Conversation Info Detail View:** Reminders, Members, Photos/Videos, Files and Links show compact previews in Conversation info; clicking any section header opens its full list inside the panel with a Back button and search bar.

### Changed

- **Light & Dark Surface Contrast:** refined surface and card layering across Light and Dark modes so panels, cards, inputs and menus separate cleanly.
- **Zalo Dark Style Row:** all four Zalo Dark style options sit on a single row in wide settings windows.
- **Group Management & Actions:** Group management sizes to fit its options without scrolling on standard windows; the chat header removes the duplicate Add member button, and Add to groups uses its own icon distinct from Create group.
- **Compact Navigation Menus:** in narrow or portrait windows, navigation rail menus open and close on click instead of opening on hover.
- **Profile & Panel Polish:** My Documents profile shows its cloud icon with a fixed blue fallback, Official Accounts use the same tonal badge colour as other profiles and show Share contact card in the chat header, Reminders use a flat monochrome icon, and Group management separates Group mode with a divider.

### Fixed

- **Group Settings Toggles:** toggling several group settings in quick succession no longer reverts an earlier toggle, and group setting changes from other devices update the composer lock immediately.
- **Community Upgrade:** community upgrade requests now follow the app language and show a clear message when the owned-community limit is reached.
- **Seen Status in Backups:** `.zbak` backup restore now merges seen-by lists into existing messages instead of skipping them, stays compatible with older `.zbak` files, and preserves direct-chat seen status across restarts.
- **Chat Text Overflow:** long messages, photo captions, reply quotes, recalled notices, call cards, polls and indented text no longer overflow outside chat bubbles or narrow chat panes.

### Optimized

- **Lower Memory Footprint & Smoother List Scrolling:** embedded `mimalloc` statically with a low-RSS desktop profile, added 10-second idle heap decay and background collection, set a default 32 MB QML JS heap cap alongside verified `CppOwnership` for C++ view pointers, and enabled item pooling (`reuseItems: true`) across 20 additional long list and grid views.
- **Eliminated Periodic UI Stutter:** scoped the 60-second relative timestamp ticker to recent conversations, coalesced online presence updates into range changes, debounced background queue cursor and media archive stats flushes, silenced the 15-minute background profile refresh when conversations are already loaded, and paused animated image layers and spinners while hidden.

## [1.5.5] - 2026-12-14

### Added

- **Label Menu:** right-click a label on the rail to open a menu with Edit, Mark as read and Remove label. The header shows the label name. Edit opens a window to add or remove chats in that label; Mark as read marks the label's chats as read; Remove label asks first.
- **Conversation Bar Settings:** a new Conversation bar tab holds, in order, the label display choice, the Split Priority & Other inbox switch and Hide strangers from the main list (moved from Privacy).
- **Chat List Labels:** a conversation's label shows as a label icon beside the pin and mute icons, in the label colour. Text tag is available in Conversation bar settings.
- **Group Description:** the group description shows under the group name in Conversation info. Owners and deputies can edit it with the pencil button. Changes made on another device appear without a restart and post "updated the group description" in the chat.
- **Group Actions by Role:** group actions in Conversation info are round buttons, laid out in balanced rows of up to four, with Leave group always last. Owners and deputies see Manage group and Add member, the owner also sees Disband, and everyone sees Copy link. Members can add members and change the group name and photo only when the group settings allow it.
- **Disappearing Messages:** a horizontal row with a dropdown for Off, 1, 7 or 14 days, below the action buttons.
- **Contact Card:** a shared contact card has the profile look: a cover header that fades down to the buttons, an avatar with a ring so it stands out on the cover, a name in a shade from white to black (or the theme colour) so it stays readable over the photo, a copy icon next to the phone number, and softer Message and View profile buttons. It has no bubble or border.
- **Profile Cover:** the cover photo extends down behind the name and the action buttons, and fades gradually into the theme colour. A copy icon sits next to the phone number.
- **My QR Code:** your profile has a View QR button that opens your QR code with Share, Copy and Save buttons, and a separate Share QR button that shares it directly.
- **Chat Header:** direct chats have Add to groups and Share contact card buttons in place of Create group. The overflow menu lists the same actions.

### Changed

- **Typing in Group Chats:** in the chat list, a group whose member is typing shows the member's name before "is typing...", instead of just "Typing...".
- **Zalo Name in Profile:** when you gave someone a custom name, their original Zalo name shows as a Zalo name row in Personal Information instead of under the name at the top.
- **Add Friend Button:** in someone's profile, Add friend has the same blue style as Chat.
- **Profile Status:** the status box in a profile is see-through frosted glass, so the cover photo stays visible behind it in every theme. It turns almost solid while you edit your own status.
- **Label Rail:** the labels on the left rail show a label icon by default instead of initials. Settings › Conversation bar › Show label tags switches to text tags. Clicking the active label again leaves the label filter.
- **Conversation Info:** the title and the close button are gone; the back arrow stays in the compact window. Poll and Create group are removed for direct chats, and Hide chat moved into the top row. Reminders, Photos/Videos, Files and Links always show their count, for example (0), and the sections are separated by thin dividers.
- **Find & Add Friends:** the note at the bottom of the window is merged into the description.
- **Settings Tabs:** the settings sidebar shows all its tabs without scrolling when the window is tall enough.
- **Group Info Save:** the Save button in group info editing matches the Change photo and Cancel buttons.
- **Profile Buttons:** Edit profile has the same style as Chat, and the Friend and Stranger badges have the same style as the You badge.
- **Package Dependencies:** the `.deb`, `.rpm`, Snap and Nix packages now need libcurl (`libcurl4t64` / `libcurl4` on Ubuntu and Debian, `libcurl` on Fedora), which Zalos uses to download pictures, files and link previews. Without it Zalos still runs and downloads the old way. `zalos --check-deps` shows a `libcurl` line.
- **Photo Collage:** several photos sent together form one collage that fits inside the bubble. It is wide when the chat is wide and taller when the chat takes half the screen, and it never grows past a fixed height.

### Fixed

- **Crashes on Old Media Links:** Zalos no longer quits while it downloads photos, voice messages, files or link previews from old or broken servers, such as the old Zalo media servers whose security certificates have expired. Pictures, files, link previews and update downloads now go through libcurl instead of Qt's own HTTPS code, which crashed when a server's certificate was invalid, so those downloads now just fail. Media that could not be saved before is tried once more after updating (#82).
- **Group Updates:** a group description changed on another device updates Conversation info and posts "updated the group description" in the chat right away, without restarting Zalos.
- **Profile Action Icons:** the icons in your and other people's profiles show a tooltip on hover.
- **QR Codes:** loading your QR picture and opening a personal QR link now go through the same address checks as other pictures and links from the internet, with a size limit on the QR picture.
- **Forwarding:** forwarding a message to several chats no longer leaks memory each time.
- **Phone History Sync:** a batch of history sent by the phone is saved to disk in the background, so the window stays responsive during a large sync, and a batch over 64 MB is refused before it is fully received.
- **My Documents beside Conversation Info:** with Conversation info open, My Documents stays to the left of the panel instead of losing its right edge.
- **Font Picker:** every font in the list shows its name again, not only the selected one.
- **Message Box Hint:** in the one-line message box, the "Press Enter to send" hint sits on the same line as the typing cursor instead of above it.

### Optimized

- **Memory at Start-up:** Zalos no longer loads the video and audio playback libraries or connects to the sound server when it starts. They load the first time you play a video or voice message, or start a call.
- **Notification Sounds:** built-in notification sounds and ringtones play through the system sound player (pw-play or paplay) when it is installed, so a sound no longer loads the playback libraries into Zalos.
- **Chat List Search:** typing in search and changing filters update the list in place, so the scroll position and selection stay where they were.
- **Find & Add Friends:** the search of your contacts waits 200 ms after the last keystroke before it runs.
- **Call Panel:** members and devices in a call redraw only when their state changes.
- **Font List:** the system font list in Settings loads in one batch.

## [1.5.4] - 2026-12-13

### Added

- **Touch Screen:** on a touch screen, long-press a message to open its menu, tap a message to show its actions, swipe right to reply, swipe a chat row for pin, mute and archive, pinch or double-tap to zoom images, and use a bottom sheet for menus in a narrow window. Mouse behaviour is unchanged.
- **Recall Countdown:** after Recall, the undo bar counts down from 3 seconds before the message is recalled.
- **Share to Many:** in the share and forward window, tick several friends or groups and send to all of them with one Send button; each chat receives its own copy, sent one after another.
- **Personal QR Links:** opening a personal QR link (zaloapp.com/qr/p/...) in Zalos finds the person and opens their profile.
- **Contacts Tabs:** the contacts view has an Official accounts tab (OA) listing official accounts from your conversations, and a Strangers tab listing people who messaged you but are not friends. The Strangers tab is empty when Hide strangers is on.
- **My QR Code:** the QR icon on your profile (next to Edit profile and Share contact card) opens your Zalo QR code with three buttons: Share (send the QR picture to a friend or group), Copy image (clipboard), and Save QR (PNG to the downloads folder).
- **Welcome Tips:** the welcome screen has eight new slides for features that are easy to miss: search operators, replying with the keyboard, scheduled messages, screenshots, pinned chats, reminders, disappearing messages and middle-button autoscroll. Key combinations come from your shortcut settings.
- **Search Operators:** type `from:` (sender), `in:` (conversation), `has:` (link, image, video, file or voice), `before:` and `after:` (dates as YYYY-MM-DD) with or without words in chat search and the global search. `after:` includes its day, `before:` does not. Quote a value with spaces, for example `in:"Family group"`. Text that does not match an operator is searched as before.

### Changed

- **Dialogs:** passcode, PIN and QR dialogs share one dialog component with a close button. The PIN and passcode dialogs gained a close button.
- **Contacts Layout:** the contacts list title reads "Danh sách …" (friends, groups, Official accounts, Strangers), the sidebar tabs drop the "Danh sách" prefix and the Friend requests tab sits last. Clicking the selected tab returns to the friends list.
- **Keyboard Focus Between Panes:** Left or Escape in the message list moves focus back to the chat list, Up in an empty composer moves focus to the message list, and the chat list takes keyboard focus when it appears, so the arrow keys work right after opening Zalos (#81).
- **Symbolic Z Icon:** the monochrome tray icon is now a true symbolic icon: the Zalos Z on its own, with the fold lines of the app icon cut out, recoloured by the panel to match its theme. The unread badge is drawn as an overlay. Zalos sessions in linked devices use the same round chip as the other devices, with the Z inside.

### Fixed

- **Contacts Lists:** the empty space above the Friends, Groups, Official accounts and Strangers lists is gone, and accounts without a name (deleted accounts) move to their own Deleted accounts tab, shown as "Zalo user" with the default avatar and without letter headings.
- **Recalled Shared Messages:** a recalled message no longer shows its "Shared from" header.
- **Monochrome Tray Icon:** the symbolic tray icon is written to the standard user icon folder when Monochrome tray icon is on, so the panel finds and recolours it. Desktop installs get it from the install script.
- **Sent Video Preview:** a video just sent from this device shows as a file card with play and download buttons, instead of "Couldn't open this video", until the conversation is reloaded.
- **My Documents Menu:** the message menu in My Documents no longer offers Recall, and its delete action is labelled "Delete file" ("Xóa tệp").
- **Encrypted Messages:** a message that Zalos cannot read shows a note saying it is end-to-end encrypted instead of raw encrypted text, in the chat and in the sidebar preview.
- **Startup Without OpenSSL 3:** the AppImage bundles the OpenSSL 3 libraries it needs and uses them only when the system lacks them, so it starts on distributions that ship OpenSSL 4 (for example Fedora 45).
- **Startup Maintenance:** clean-up of duplicate messages, the storage format update and compaction run in the background while the chat list loads. A step that fails is retried on the next start and is no longer marked as done.

### Optimized

- **File Type Colours:** file cards in chats and My Documents look up their colour from one native table instead of two copies of a long comparison chain.
- **Chat List Times:** the relative time on each chat row ("5 min", "2 d") is computed natively.
- **My Documents:** day headers are computed natively, and tab counts are counted once per refresh instead of once per tab.
- **Shared Messages:** the "Shared from" header reads typed fields instead of parsing message data on every row.
- **Message Selection:** checking whether a message is selected no longer loops in the interface script.
- **Chat Composer:** group members for @mentions and quick-message matches are looked up natively, so typing no longer passes the whole member list through the interface on every key. The chat area's selection, suggestions and draft attachments moved into their own controllers.
- **My Documents:** filtering, sorting, day grouping, tab counts and selection run in a native model.
- **Downloads:** each file card reads a typed per-file state. The checksum of a download is computed once instead of on every refresh, and progress updates touch only the file being downloaded.
- **Group Avatars:** group avatar members are read from a typed view instead of untyped data.
- **Image Viewer:** drawing colour and selection use typed values, and the viewer no longer builds temporary objects on open.
- **Calls and Polls:** call device labels and selection, and poll voting and poll creation drafts, are native; the poll dialog keeps no script arrays.
- **Business Tools:** catalog, product, auto-reply and profile data are parsed into typed views, and labels come from native helpers.
- **Sidebar and Settings:** menu placement and variant-row reads are native helpers; appearance previews use literal colour tables.
- **Text Labels:** labels across chats, settings, dialogs and modals use one shared text component with the theme's font, size and colour as defaults, instead of repeating them on every label.
- **Settings Lists:** linked devices, storage cache items and reaction options come from native rows, so the settings tabs no longer loop over untyped data in script. Reminders and avatar history read typed rows the same way.
- **Typed Row Views:** pins, search results, suggestions, message menus, message cards, group members, shared media, mutual groups and cloud items read typed fields from small view objects instead of parsing untyped data on every bind. The untyped field helper is gone.
- **Chat Area Split:** the composer attach menu and the pin detail popup moved out of the chat area into their own components.
- **QML AOT Coverage:** 99.40 % of QML bindings and functions now compile to C++ (up from 99.07 %).

## [1.5.3] - 2026-12-12

### Added

- **Hold and Resume:** a one-to-one call can be put on hold and resumed; the other side sees the hold state.
- **Voice to Video:** a one-to-one voice call can be upgraded to video; the other side accepts or declines the request.
- **Screen Share State:** the start and stop of a one-to-one screen share are reported to the server.
- **Group Call Rejoin:** a running group call can be joined from its card in the chat.
- **Forward to Many:** a text message can be forwarded to several chats in one request; when the server refuses, it is sent one chat at a time and a partial result shows as "N/M".
- **Sticker Suggestions:** typing a word in the composer suggests matching stickers above the input; suggestions pause while an input method is composing.
- **Full-Size Avatar:** the avatar viewer shows the full-size avatar when the server provides one.
- **Hide Diary:** your diary can be hidden from a specific friend from their profile (Hide diary / Show diary).
- **Weak Connection Label:** the call window shows a label when the network is weak, with a delay before it appears and clears.
- **Headless Session Check:** `--api-check` checks the saved session without opening the window and exits with a status code.
- **Local File Errors:** unreadable, too-large and blocked files show a specific message.
- **Packaging Metadata Check:** the desktop file and the AppStream metadata are validated in CI.

### Changed

- **Symbolic Icons:** the monochrome tray icon is a round mark with the Z cut out, following light or dark mode; security section and linked device icons are round in the accent colour and use the same mark (#80).
- **Design Consistency:** the Zalos mark in linked devices is the same size as the other device icons. The welcome slides, the notification and appearance previews, the composer urgency chip and the screenshot crop use theme colours instead of fixed colours, and settings corners use the theme's radius sizes. The quick lookup and add-friend icons are circles like the other icon chips, and the login tabs, business tools and avatar initials use theme text colours.
- **GNOME Window Colours:** on GNOME, System mode uses the Adwaita window, view and card colours in light and dark, and the navigation rail takes the neutral sidebar colour instead of the accent. Colours from a custom `gtk.css` are no longer read.
- **GNOME Accent Text:** accent-coloured text in System mode is kept within the lightness range GNOME uses, so it stays readable in light and dark.
- **My Documents Filters:** the My Documents tabs are All, Photos, Files, Link, Map and Bank, with a count on each tab.
- **My Documents Sorting and Search:** items are grouped by day when sorted newest or oldest; sort by newest, oldest, name or size, and search by name or link.
- **My Documents Selection:** select several items to forward them to chats, and save a chat message to My Documents from its menu.
- **My Documents Profile:** the My Documents profile opens a dedicated panel with an overview of the loaded items, and its avatar matches the conversation avatar.
- **My Documents in Chat:** the My Documents conversation opens as a chat by default; the chat header has a button to switch to the documents view beside the conversation list.
- **My Documents Filter Chips:** the filter tabs use the same chip style as the friend-invitation tabs, with a count on each.
- **Call Device Menu:** the microphone, speaker and camera are chosen from compact selectors instead of long lists.
- **Minimized Group Call:** the small call window shows a screen share first, then a member with the camera on.
- **Group Call End:** a group call that ends without the engine's end signal still sends the end request to the server.
- **Shortcuts Layout:** the shortcuts dialog shows three columns by default, two or one on narrower windows, and sizes its columns to the longest shortcut so labels are not cut off; it grows to fit every group without scrolling when the window is large enough.
- **Group Call Mute Icon:** a group member who has muted the microphone shows a mic-off icon on their tile and in the member list.
- **Group Call Focus:** tap any participant's tile, including your own, to show it large with the others in a strip beside it. A screen share takes focus as soon as it starts, and "Grid view" returns to the grid of every tile, including yourself. Members who leave are removed from the grid.
- **Group Call Not Joined:** members who have been invited but have not joined the group call are marked "Not joined yet" on their tile and "Not joined" in the member list.
- **Group Call Presentation:** when someone shares their screen it fills the main area with the other participants in a strip beside it, with a "Screen is being shared" banner.
- **Group Call Layout:** the call screen uses a dark background, a floating control bar with the end-call button separated in red, and the group name at the bottom left.
- **Group Call No Answer:** a member who does not answer within about a minute leaves the call and a "did not answer" notice shows for a few seconds.
- **Group Call Leave Detection:** members who leave the call are removed from the display from the server's member list.
- **System Notices:** the group call end and message pin or unpin appear as centred notices in the chat, and hovering a notice shows its time instead of the action bar.
- **Camera Keyframes:** a safety keyframe is sent every 3 seconds instead of every 10.
- **Echo Cancellation on Device Change:** the echo-cancel chain follows the default device, so audio continues when a headset is unplugged.
- **Opus Loss Adaptation:** the audio encoder adjusts its expected packet loss from the loss measured on the call.
- **Video Retransmission:** lost video packets are resent when the other side asks, within a rate limit.
- **Updater Downloads:** update downloads follow redirects only to GitHub hosts; the downloaded AppImage is checked again before it replaces the installed one.
- **Pinned Packaging Tools:** appimagetool and the Ubuntu runtime are pinned to fixed versions and verified with SHA-256.
- **Autostart Entry:** the autostart command quotes the application path and escapes special characters.
- **Offline Queues:** queued messages are read across up to 150 pages and stop early when the cursor repeats.
- **Offline Database Startup:** the full-text index rebuild and expiry migration run in the background and resume after an interruption, so startup no longer waits for them.
- **Hidden Chat PIN:** wrong attempts are limited with a waiting period; the search box does not reveal a hidden chat while locked.
- **Logout:** the server is told about logout with a short timeout; the local logout never waits for it.
- **Deleted and Recalled Messages:** they stay hidden when history or phone sync brings them back.
- **Unread after Own Reply:** a message sent from another device clears unread up to that message.
- **Phone Sync Overlap:** incremental phone history sync re-reads 60 seconds before its checkpoint; duplicates are ignored.
- **Protocol Trace Logs:** trace lines record the shape of a payload, not its values.

### Fixed

- **Profile Cover Corners:** the cover image in the user profile follows the card's rounded top corners.
- **Minimized Call Record Button:** the record button in the minimized call bar is round like the other call controls.
- **Mute Sync:** timed mutes expire on the server clock, so a mute with a missing start time or a skewed local clock keeps the right end time. Expired timed mutes replayed after a reconnect no longer mute the conversation again, and replayed mute events resync from the server snapshot instead. A late mute snapshot can no longer overwrite a newer mute change, and failed resyncs retry twice.
- **Conversation Mouse Focus:** clicking a conversation moves keyboard focus to the list, so the arrow keys scroll it (#79).
- **Outgoing Group Call Card:** starting a group video call adds an "Outgoing group call" card with a Call back button to the chat and deduplicates any server echo.
- **Group Call Ended Screen:** the ended group call overlay shows the group's avatar without a circular ring or a blurred self-avatar background.
- **Official Account Messages:** messages from official accounts in the offline queues are read.
- **Receipts after Reconnect:** delivered and seen ticks for recent messages are refreshed after reconnecting.
- **Alias List:** the newer alias endpoint is used, and the previous list is kept if the new reply is empty.
- **Stale Call End:** an end signal from an earlier call no longer ends a newer call.
- **Double Submit:** a double click cannot delete or forward the same message twice.
- **One-to-One Seen Receipts:** a seen receipt without a message id uses the real message id.
- **Incoming Group Call Notices:** a group call started by someone else adds an "Incoming group call" card to the right group chat, sent by the caller with their name, avatar and profile, and the "Group call ended" notice lands in the same chat.
- **Group Call Screens:** the ringing and ended screens of a group call show the group's member composite, the same as in the conversation list, instead of your own avatar or an empty area.
- **Outgoing Group Call Notices:** the outgoing and ended notices of your own group calls are added even when the group list is still loading.
- **One-to-One Ended Screen:** the ended screen of an incoming one-to-one call keeps the caller's avatar and name.
- **Call Notice Preview:** the conversation preview of a group call notice no longer starts with a stray colon.
- **Bank Card Avatar:** a shared bank account card shows the sender's avatar like other messages, including the single-column chat layout.
- **Profile Action Buttons:** the Report, Block, Hide diary and Unfriend buttons size to their labels, the profile card widens to fit them, and they are no longer cut off at 80% interface scale.

## [1.5.2] - 2026-12-11

### Added

- **Monochrome Tray Icon:** Settings > General has a "Monochrome tray icon" option that draws the system tray icon in one colour: white in dark mode, black in light mode. It follows the theme when you switch it, and the unread badge stays on top. The bundled logo now includes a symbolic version.
- **Keyboard Pane Switching:** `F6` / `Shift+F6` moves focus between the conversation list and the open chat. They are listed in the keyboard shortcuts dialog (`Ctrl+/`).
- **Keyboard Navigation:** the contacts list and the Cloud list move with `↑` / `↓`, `PageUp` / `PageDown`, `Home` / `End` and open the highlighted item with `Enter`. The emoji picker moves with the arrow keys and inserts with `Enter` or `Space`, and `↓` from its search box enters the grid. In the forward dialog, `↓` from the filter box enters the list and `Enter` sends to the highlighted conversation. Settings tabs move with `↑` / `↓`.
- **Undo Recall:** After you recall your own message, a "Hoàn tác" bar appears for 5 seconds. The recall is sent only when the time runs out, so Undo keeps the message.

### Changed

- **Code Structure:** message handling is split into smaller source files, and the composer suggestion popup, the conversation list keyboard navigation and the contacts, Cloud and forward lists share one keyboard list component. No change for you.
- **Settings Rows:** settings rows, section cards and the interface scale card use the same flat background. The scale card shows an outline only while it has keyboard focus.
- **Drawing Background:** the background popup has two clear choices. "Màu nền" shows the colour with a live preview before you apply it, and "Ảnh từ máy" shows the picture with a crop frame once you pick it.
- **Screenshot Menu:** hovering the screenshot button in the navigation rail opens its menu, as the zBusiness button does. Clicking the button still opens it.
- **Welcome Screen:** each slide has 1 to 3 buttons for the feature it describes: call ringtones for calls, sync and storage for phone sync and data, my files for file sharing, the chat settings for quick messages, anti-peeking, lock and privacy for privacy, and the shortcut list for the keyboard. The buttons sit in one row when the window is wide enough, and wrap to two or three centred rows in a narrow window.
- **Call Messages:** Call entries in a conversation can be selected and deleted for you, like other messages.
- **Continuous Integration:** GitHub Actions are pinned to commit SHAs and updated by Dependabot.
- **Repository Setup:** Blank issues are disabled, with a link to private security advisories. CODEOWNERS and EditorConfig were added. `docs/ARCHITECTURE.md` maps the source tree for contributors.
- **Desktop Entry and Store Metadata:** The desktop entry gains a Vietnamese generic name and keywords, and no longer carries the technical "e2ee" keyword. The AppStream metadata uses the 1.0 developer block.

### Optimized

- **Performance:** message and contact rows that are reused while you scroll no longer start their fade and scale animations on the recycled row. Date labels, file extensions, mention matches, media lookups, QR codes, call tile layouts and poll voter lists are computed in C++ instead of in QML, so scrolling and opening these panels does less work on the interface thread. The QR codes are rendered once when their data changes, not on every paint.

### Fixed

- **Self-Destruct Media:** Photos, videos, voice messages and files from received messages with auto-delete are no longer saved to the local media archive.
- **Desktop Entry:** `scripts/install-user.sh` quotes the launcher path, so an install under a home folder with spaces starts from the application menu.
- **Shared Message Header:** a shared message shows the avatar and name of the person who wrote the original message, not the person who shared it.
- **Chat Focus:** clicking the conversation list or the message area moves keyboard focus there, so arrow keys work without pressing Tab. Typing in the message area moves to the composer, and `Enter` does too.
- **Interrupted Backups:** Temporary backup folders left behind by a crash are removed after 24 hours.
- **Message Recall:** Recalling several messages looks up their senders in one batch.
- **Local Store:** The offline database uses a larger page cache and waits up to 5 seconds when it is busy.

### Security

- **Security Policy:** SECURITY.md lists 1.5.x as supported and points reports to GitHub's private advisory form only.
- **Remote Images:** Avatars, copied pictures and bank logos only load JPEG, PNG, GIF, WebP or JXL files. Other formats sent by the server are ignored in these places.
- **Backup Import:** An import now rejects a malformed entry name length before reading it, so a crafted backup file can no longer force a large memory allocation during import.
- **Call Engine:** The call engine reads its tokens only from the environment; the command-line option was removed.

## [1.5.1] - 2026-12-10

### Added

- **Keyboard Conversation Navigation & Chat Scrolling:** Added arrow/page/Home/End keyboard navigation on the sidebar conversation list (`convList`, `Enter`/`Right` focuses the composer, `Esc` from an idle composer in wide mode returns focus to `convList`, `Down` from the search box enters the list, auto-scrolling to keep the active chat visible) and `PageUp`/`PageDown` (plus `Up`/`Down`/`Home`/`End` when focused on the message list) scrolling in chat ([#72](https://github.com/cpfriend1721994/zalos/issues/72)).
- **Drawing Background:** The drawing tools' background button sets the canvas to a colour, or to a picture from this computer cropped to a 3:2 area.
- **Message Side:** Settings > Chat Settings chooses 2 rows (your messages on the right, others on the left, the default) or 1 row (all messages on the left).
- **Multi-Select in the Picture Viewer:** The select button, Ctrl-click or Shift-click picks several pictures and videos from the strip, and Download saves them together.
- **Drawing:** The composer's draw button opens a blank picture in the picture viewer with its annotation tools. Add to message attaches the drawing as a picture.
- **@GIF Search:** Typing `@gif` and a keyword in the composer lists matching GIFs. Enter or a click sends the highlighted one.
- **Share Message:** Share opens the forward picker. A shared message shows the sharer's avatar and the source conversation above it. Clicking the avatar opens the original message.
- **Create Quick Message From a Message:** Right-click a text message > Create quick message to prefill the quick message form with its text.
- **Forward Bank Accounts, Contact Cards and Stickers:** Bank cards, contact cards and stickers can be forwarded and keep their card format.

### Fixed

- **Compact Emoji Picker:** Emoji, stickers and GIFs chosen in the compact emoji picker are inserted instead of closing the picker first.
- **Recalls Limited to the Original Sender:** Only a recall from the message's own sender in the same conversation removes it. A plain text message can no longer recall or delete another message, and its archived files are kept.
- **Unread Count With Phone-Only Message IDs:** Clearing up to a read point and counting unread messages ignore phone-only message IDs, so the wrong rows are no longer deleted or counted.
- **Group History Requests:** Group cloud history requests send the retry flag the server expects.
- **QR Login Errors:** An empty QR code from the server shows an error instead of leaving the QR screen waiting.
- **Login Info Errors:** A 401 or 403 while checking login info ends the login with an error instead of retrying forever.
- **Group Call Setup:** Enabling group calls checks the server error code before reporting success.
- **Backup Import Failures:** A `.zbak` import that fails part way is rolled back and reported as failed instead of partially imported.
- **Recall Migration After Logout:** The recall scrub migration is no longer rerun after every logout.
- **Message Ordering:** A local message whose server timestamp arrives out of order is placed in the right position.
- **Stale Message Text:** Recalled messages and message updates refresh their rendered text instead of showing the old HTML.
- **Group Media From Unknown Senders:** Group media packets from senders that are not trusted are dropped.
- **Call Stability:** The call engine's NACK tracking is capped, video frames are dropped when the UI falls behind, and shutting down a retiring call engine no longer risks a use-after-free.
- **Sound Playback:** Playing several sounds in a row no longer freezes the interface or plays a sound twice.
- **Update Package Detection:** Detecting the installed package type no longer blocks the interface.
- **H.264 Frame Bounds:** Decoded chroma planes are bounded by the frame buffer, so a malformed crop cannot write past it.
- **Quick Message Deletion:** Deleting a quick message asks for confirmation first.
- **Composer Escape:** Esc in the message box removes only the last attached file, not every attachment.
- **Dialog Escape Order:** Esc closes the top-most dialog first.
- **Call Overlay Controls:** The top call buttons are keyboard focusable, have accessible names, and the mini window size follows the interface scale.
- **Interface Scale:** The emoji picker, pin bar and typing indicator scale with the interface.
- **Selection Limit:** Selecting more than 100 messages shows a notice.
- **Shortcut Labels:** Undo, redo, copy and quit labels come from the shortcut settings where the app reads them.
- **Toast Colors:** Undo and notice toasts follow the theme.
- **Rail Icons:** Sidebar icons stay readable with a light accent color in the System theme.
- **Pinned Conversations:** Empty pinned IDs are skipped.
- **Forwarded Location Card:** A forwarded location no longer shows an empty location card with no coordinates.
- **Quick Message Limit:** Reaching the account's quick message limit shows a readable message instead of a generic error. The limit is set by the server.
- **Quick Message Error Details:** Create, edit and delete quick message failures report the server reason.

### Changed

- **Shared Offline Loading:** Startup and backup import load profiles and conversations through the same path, so an import now also applies the My Documents name, cached labels and expired-message cleanup.
- **Sticker Lookup Queue:** Sticker lookups moved into the sticker store. Lookups that finish after logout are ignored.
- **Service Hooks:** Group admin, labels, business tools, pins and stickers share one hook base.
- **Session Preferences:** Preference changes save one key at a time instead of rewriting every session key.
- **Conversation Rows:** The sidebar conversation row is a separate component with the same look and behavior.
- **Removed Dead Code:** Unused properties, methods and signals are removed. The composer lock for a failed send, which could never trigger, is removed.
- **Special Conversation Menus:** Messages from official accounts and Zalo cards keep Copy, Forward and Select messages.
- **My Documents Pins:** My Documents has no pin option and no pinned bar.
- **Compact Composer Menu:** The compact composer's more menu lists drawing and voice recording, the same as the toolbar.
- **Forwarded Locations:** A forwarded location is sent as its title and map link, and the sent copy shows that text.

### Optimization

- **Background Work Off the Interface Thread:** Sound playback, package detection, error logging, media copies, avatar encoding, sync metadata decoding and archive stats refresh run off the interface thread.
- **Indexed Cleanup Queries:** Recall and expiry cleanup uses the partial indexes on message IDs.
- **Bounded Caches:** Poll views, broken-media records and removed-message records are capped.
- **Smaller Package:** The bundled Qt runtime no longer includes the QML design support plugin, and libgthread is not bundled.
- **QML AOT Coverage:** 99.07 % (14,552 of 14,688 entries), up from 98.98 %.

---

## [1.5.0] - 2026-12-09

### Added

- **Customizable Outgoing Call Sound & Custom Audio Files:** Added an **Outgoing call ringback** ("Nhạc chờ cuộc gọi đi") sound picker in Settings › Notifications and redesigned the three sound pickers (Message sound, Incoming call ringtone, Outgoing call ringback) into full-width single-row cards with icon badges, built-in tones, a silent **Off** option, system sounds, a browse button for custom `.wav`/`.ogg`/`.mp3`/`.flac`/`.m4a` files, and automatic live preview when selecting or switching sounds (fixes [#70](https://github.com/cpfriend1721994/zalos/issues/70)).
- **Choose New Owner Before Leaving Group:** When the group owner clicks **Leave group**, the confirmation dialog now prompts them to search and pick a successor member before transferring ownership and leaving sequentially (`leaveGroupWithOwner`).
- **Quick Composer Formatting Context Menu & Top Formatting Bar:** Right-clicking inside the chat input box (with or without selected text) now includes a Telegram-style **Formatting ›** submenu (Bold `Ctrl+B`, Italic `Ctrl+I`, Underline `Ctrl+U`, Strikethrough `Ctrl+Shift+X`, Large/Small text, Bulleted/Numbered lists, and Clear formatting `Ctrl+Shift+N`), plus `Ctrl+Shift+N` / `Ctrl+Shift+Z` shortcuts. In Compact (1-row) composer mode, enabling message formatting now displays the formatting toolbar on its own full-width row above the input bar with a close (`×`) button.
- **Bank Card Right-Click Save & Multi-Provider Map Selection:** Right-clicking a shared bank card message now offers **Save bank account** ("Lưu tài khoản ngân hàng"), opening the bank account form prefilled with the card's bank, account number, and holder name. Added a **Default map** ("Bản đồ mặc định") picker in Settings › Chat with monochrome vector icons for **Google Maps** (default), **Apple Maps**, **OpenStreetMap**, **HERE WeGo**, **Waze**, and **Vietmap**; clicking a shared location card opens coordinates in the chosen default map, while right-clicking a location message or clicking **Choose map** ("Chọn bản đồ") on the location card opens a non-overlapping map-provider picker submenu.

### Changed

- **Keep Left Groups Visible Read-Only:** Leaving a group now keeps the conversation visible in chat in read-only mode (showing "Bạn đã bị xóa khỏi nhóm" / "You were removed from the group" and the **Delete conversation** button to clear its messages) instead of immediately closing and removing it.
- **Linked Devices Badge:** Replaced the Sign out button on the current Zalos session row in Settings › Security › Linked devices with the **"This device"** ("Thiết bị này") badge.
- **Wider Font Selector:** Increased the Settings › Appearance font dropdown width by 1.5× (`240dp`, safely clamped on narrow viewports) so long font family names display clearly without excessive truncation.
- **File Message Cards & Type Badges:** Separated file bubble actions into dedicated **Download** (downloads only), **Open file** (shown once downloaded), and **Show in folder** (`folder`) buttons; expanded file cards dynamically up to the full bubble width with 2-line wrapping and a full-filename hover tooltip; fixed the swapped `m4a`/`mpg` badge colors and added coverage for common office, image/design, archive, video, audio, code/config, installer/package, database/font/CAD, and subtitle/note extensions.
- **Qt 6.12.1 LTS Runtime:** The `.deb`, `.rpm`, AppImage and build images now bundle Qt 6.12.1 LTS instead of Qt 6.11.3. QML AOT code is generated against the 6.12.1 private API.
- **FFmpeg 9.0.2 Media Backend:** The slim LGPL FFmpeg build moved from 7.1.6 to 9.0.2, the ABI that Qt 6.12.1 Multimedia loads (`libavcodec.so.63`). Sources are verified with the FFmpeg release signing key.
- **VA-API Libraries Bundled:** `libva` and `libva-drm` ship in the packages because Qt 6.12.1 Multimedia links them directly. The `.deb` and `.rpm` declare `libdrm`, which stays outside the bundle.
- **fcitx5 Input Plugin 5.1.17:** The fcitx5 Qt input-method plugin is built from fcitx5-qt 5.1.17 against Qt 6.12.1, so Vietnamese input keeps working through fcitx5.
- **License Notices Shipped:** Packages install `LICENSE`, `THIRD_PARTY_NOTICES.md` and the full texts of the bundled licenses under `/usr/share/licenses/zalos/`.
- **Package Sizes:** About 27 MB for `.deb` and `.rpm`, and 33 MB for the AppImage, with the slim FFmpeg 9.0.2 build.

### Optimization

- Reduced long-session RAM growth by pooling reusable view objects during repeated searches, typing, and list scrolling, adding a bounded SVG icon cache that clears in background, lazily creating rarely used popups/submenus and network managers, and cutting circular avatar generation to a single image allocation.
- Made conversation filtering, label tagging, and cache eviction faster by switching linear scans to binary search with cached folded names and constant-time index lookups, while trimming search caches when the app goes to background.
- Lowered startup and database overhead by avoiding redundant SHA-256 re-hashing of archived media on startup, skipping unnecessary compressed payload loads during routine reads and merges, batching message writes into single WAL transactions, and replacing heavy directory scans for input-method detection with lightweight `/proc` reads.
- Improved chat scroll smoothness and reduced GPU/CPU work by releasing offscreen rounded-image masks when hidden or recycled, quantizing viewport scroll checks, enabling delegate reuse in search and Cloud lists, short-circuiting static date formatting for older chats, bounding async image decode sizes, and compiling more QML logic ahead-of-time (`98.98%` AOT coverage).

### Fixed

- **Startup Crash Loop on Expired Legacy CDN TLS Certificates:** Fixed `MediaArchive` entering an infinite startup crash loop when downloading queued legacy CDN URLs with expired SSL certificates by persisting pre-flight attempt backoff before initiating requests, processing newest media first, and adding a per-host TLS failure circuit breaker (fixes [#69](https://github.com/cpfriend1721994/zalos/issues/69)). Also fixed 11 async use-after-free and cross-thread crash risks during shutdown across network, profile, group, and update callbacks.
- **Profile Birthday Updating to `01/01/1970`:** Converted user-entered `dd/MM/yyyy` birthdays to the `yyyy-MM-dd` format required by Zalo's `/api/social/profile/update` endpoint, validated dates before submission, and stopped displaying `01/01/1970` for unset birthdays.
- **Unseen Reaction Jump Button Rendering Monochrome Text Icon:** Forced `ChatReactionJumpButton` to render reaction icons using the bundled color emoji font (`ThemeManager.emojiFontFamily`) with `Text.QtRendering` (while keeping `@` mention jumps styled with the UI font), and preserved non-ASCII custom emoji reactions in `reactionEmoji()`.
- **Transient Failures on Newly Uploaded Mobile Photos:** Added automatic backoff retries (2s / 5s / 10s) for recently received photos/albums and a click-to-retry action on failed chat media placeholders.
- **Silent Leave Checkbox Text Overflow:** Enabled word wrapping and dynamic height on `ZCheckBox` so "Rời nhóm trong im lặng (không thông báo cho thành viên khác)" stays cleanly inside the leave-group confirmation dialog.
- **Action & Status Icons Across Views:** Replaced the video-camcorder glyph on group and profile avatar edit buttons with a photo camera (`photo_camera`), fixed `user_check` (previously duplicating `user_add`), added dedicated `flag`, `cake`, `group`, `priority_high`, `keyboard`, `stop`, and `vertical_align_top` glyphs, and aligned 22 mismatched icons across chat, pin/context menus, profile, contacts, Kiki, image annotation, call tray minimize, sound preview stop, and settings.
- **Media Viewer Video Retry:** Fixed `ImageViewer.retryCurrentMedia()` calling `loadVideo()` without `root.currentUrl`, restoring video reload on retry.
- **Navigation Bar Settings Row Alignment:** Moved "Show chat count on each label" ("Hiện số hội thoại trên mỗi thẻ") out of the nested label-style card in Settings › Navigation bar so its left and right edges align with other settings rows.
- **Bank Account Save Auto-Prefill & Echo Revert:** Fixed clicking **Save account** from chat text opening an empty form on first open (preserving multi-line detection and delayed bank-directory refresh), and fixed sent bank cards briefly showing full details then reverting to the default placeholder when the server echo arrived (`binBank: 0` and fallback description previously overwrote local card metadata).
- **Consistent Loading States, Media Placeholders & Visual Polish:** Fixed misleading empty or default-value flashes while async data loads across conversations, chat history, pinned-image previews, user profiles, Contacts (sent requests, group invites, friend suggestions), My Documents, group settings, forward/create-group/quick-message/shared-media lists, Business Tools, and Labels; eliminated the 150ms avatar fade-in flash, added lazy loading spinners for photos, link previews, map tiles, screenshots, polls, group joins, and linked devices, added sticker placeholders, and standardized loading ellipsis (`…`). Also fixed parent-child submenus (**Label ›** in the sidebar and **Formatting ›** in the chat composer) overlapping their parent menu on open or resize, and unified theme contrast tokens, Z-kit controls (`ZModalScrim`, `ZIconButton`, `ZTextField`, `SettingsSectionTitle`), high-scale (`125%`–`150%`) popup/card dimensions, and text wrapping across modals, chat cards, and Settings tabs.
- **Two-Way Read-State Sync:** Reading a conversation on your phone now clears its unread badge in Zalos even when that chat has not been opened yet in the current session, closes its pending desktop notification, and a "seen" receipt that fails to reach the server is retried instead of being marked as sent.
- **First-Open Conversation Draft Restore:** Fixed opening a conversation with a saved draft for the first time after app launch not populating the chat input bar until the conversation was opened a second time (lazy-loaded `ChatArea` now initializes `draftConvId` and restores the draft on completion).
- **Bank Account Sharing Modal & Chat Bank Cards:** Redesigned **Bank accounts** into two focused views — opening from the composer menu shows only saved bank account cards (5–7 rows with smooth scrolling, flat white-plate bank logos, and a dedicated **Show QR** button opening a zoomed QR popup with copyable account number) with a bottom **Add bank account** button and a centered loading state while syncing, while creating/editing or saving from chat text opens the form with a **Back** (`←`) button — and updated chat bank cards to show the holder name in parentheses beside the bank name (`Bank (HOLDER)`) with dynamic width up to the full bubble width.
- **Filter Menu Stays Aligned After Scale Changes:** The type filter menu is repositioned whenever its width or height changes while open, so it stays right-aligned to its button after the interface scale changes.
- **libXext Missing From Media Plugin:** Qt Multimedia FFmpeg plugin needs `libXext`. The AppImage now bundles it, and the `.deb` and `.rpm` declare it as a dependency, so media playback works on systems without it.
- **Bundled LGPL Notice:** The LGPL-3.0 notice in the Qt library folder was a placeholder that linked to an outdated Qt path. It is now the full LGPL-3.0 text.

---

## [1.4.5] - 2026-12-08

### Added

- **5% Interface Scale Slider:** Settings › Appearance now offers a continuous slider from `80%` to `150%` in `5%` increments (with clickable milestones, zoom buttons, arrow keys, and mouse-wheel adjustment inside Settings, plus `Ctrl++`/`Ctrl+-`/`Ctrl+0` and `Ctrl+Scroll` anywhere) (related to [#67](https://github.com/cpfriend1721994/zalos/issues/67), thanks [@runguyenhuu](https://github.com/runguyenhuu)).
- **Navigation Bar Settings & Label Tag Themes:** Separated navigation-bar toggles into a dedicated **Settings › Navigation bar** tab (with shortcuts at the top, followed by the **Labels** toggle that reveals four compact single-row label styles — **Classic**, **Squircle**, **Ring**, and **Frosted** — plus content icon options and an optional chat-count badge that adapt to Light, Dark, High-Contrast, and System themes).
- **Smart Name, Phone & Username Search:** Redesigned the sidebar search chips and **Find & add people** modal with an automatic mode that filters friends and shared-group contacts by name in real time, offers one-click Zalo lookup for phone numbers (with or without a leading `0`, `+84`, or separators) and `@username` queries directly from the sidebar or modal, and shows clear hourly rate-limit feedback.
- **Screenshot Studio & Zalos Window Capture:** Added direct Zalos window capture (`Ctrl+Shift+S`), chat-area-only capture, screen-region capture (with or without Zalos), and a preview studio with info blur/mosaic redaction, crop, rounded styled-frame toggle, undo/reset, copy to clipboard, add to composer draft, save, and send.
- **2-Way Priority & Other Inbox Sync:** Added a **Split Priority & Other inbox** toggle in Settings › Chat synced 2-way with mobile (`archivedChatStatus`), an unread count badge on the **Other** ("Khác") tab, and instant optimistic archive/unarchive updates with automatic rollback on failure.
- **Image Viewer Retry & Video Thumbnail Cache:** Added a **Retry** button on failed image/video loads in the media viewer and a bounded disk PNG cache (`video_thumbs`) for video thumbnails.
- **Friend Request Notifications & Badges:** Incoming friend requests show a desktop notification (with quick open/accept actions), an in-app toast, a badge on Contacts in the navigation rail, and a pending-request banner inside Contacts (toggleable in Settings › Notifications). Opening Friend requests clears the navigation rail badge and returns the Contacts request count to normal text until new requests arrive.

### Changed

- **Visual Message Box Style Picker & Chat Settings Order:** Settings › Chat now places **Message box** (with **Compact (1 row)** and **Classic (toolbar)** live-themed preview cards) at the top, **Default quick emoji** in the middle, and **Chat background** at the bottom.
- **Redesigned Security Settings & Linked Devices:** Redesigned **Settings › Security** with structured status cards, progressive passcode controls, and a quick **Lock now** button, and moved **Linked devices** from About into Security — highlighting **Zalos** as the current device with direct **Sign out** and showing platform and status for other linked devices.

### Fixed

- **System & Dark Theme Button/Selection Contrast:** Fixed unreadable black text on disabled/system buttons (such as "Set passcode" / "Đặt mã" in Security) and selected dropdown rows (such as Interface scale and sound pickers) by verifying dark/light palette polarity, reading KDE `[Colors:Button]`, and enforcing WCAG contrast on system links, tonal text, and selection text.
- **Friend Accepted System Notices:** Messages such as "Bạn vừa kết bạn với …" (`msginfo.actionlist` and friend-accepted notices) now render centered as system notices instead of chat bubbles or link cards.
- **Friend Requests "Received" Tab Layout:** Stopped alphabetical section letters from overlapping the "Received" ("Đã nhận") tab bar and invite rows, scaled sub-tab chips cleanly, and showed the true received invite count.
- **Photo Forward & Backup URL Leak:** Forwarding/sharing backed-up or older photos now checks the local media archive first instead of falling back to sending raw CDN URLs as text, and caption/backup/sync parsers strip bare image/CDN URLs and leaked phone/desktop local file paths (such as `/storage/emulated/0/...`) so links and device paths no longer appear under photos.
- **In-App `.deb` Update Verification:** `.deb` release packages now use `.ubuntu24.04` instead of `~ubuntu24.04` so the filename matches `SHA256SUMS` after upload to GitHub Releases, fixing in-app `.deb` update verification (fixes [#68](https://github.com/cpfriend1721994/zalos/issues/68), thanks [@midori-suzune](https://github.com/midori-suzune)).

---

## [1.4.4] - 2026-12-07

### Changed

- **Recalled Messages Follow The Language:** a recalled message, its quote and its line in the conversation list show "Message recalled" or "Message deleted" in the language you chose, also in messages loaded before the change. The "You:" prefix in the conversation list follows the language too.
- **Chat Status Follows The Language:** the status line in the chat header (for example "Active now" or "Last seen 5 minutes ago") changes language as soon as you switch, without opening the chat again.
- **Faster Contacts and Phone Import:** the contact list no longer rebuilds when nothing changed, a phone history import looks up existing copies once per conversation instead of once per message, and large group read lists merge without repeated scans.
- **Friend Request Tabs Show Counts:** the Received, Sent, Group invites and Recommended tabs show how many items each holds, and the "Received requests (n)" heading on the left is gone, since the tabs now show the counts.
- **Sound Settings On One Row:** "Message sound" and "Incoming call ringtone" in Settings › Notifications sit side by side in a wide window, and stack when the window is narrow.
- **Buttons Match Across Settings:** the "Start sync", "Cancel", "Close", "Cancel", "Save" and "Create group" buttons use the same button style, height and hover as the rest of the app.
- **Start Sync Beside The Text:** the "Start sync" button in Settings › Sync sits on the same row as the description, centred vertically. In a narrow window it moves below the text.
- **Auto-Save Media Order:** the auto-save switches in Settings › Sync follow the order of the backup card (Photos, Videos, Files, Voice), and the voice switch is labelled "Tin thoại".

### Fixed

- **Bank Logos On A White Plate:** the bank logo on a bank transfer card and in the bar above the message box sits on a white rounded plate, so it stays readable in dark mode.
- **Emoji Picker Opens On The Right:** the emoji picker opens at the right edge of the chat, as in the compact composer, instead of the left edge.
- **Tools Menu Stays In Place:** the "⋯" tools menu keeps its distance above the message box when you hover it, type more lines or zoom, instead of jumping to another corner.
- **Stranger Call Notice In Vietnamese:** "… doesn't want to receive calls from strangers." and the matching message notice show in Vietnamese when the app language is Vietnamese.
- **Group Calls In The Chat Look Like Calls:** the group call start and "Group call ended" entries show as call cards like one-to-one calls, with the time and the call back button, instead of plain text or a link card.
- **System Theme Button Colour:** in the System theme, primary buttons use the button colour of the desktop theme, and fall back to the accent colour when the desktop provides none.
- **Special Notices In Vietnamese:** Zalo's special notices, such as "… doesn't want to receive calls from strangers." and the birthday and card fallbacks, show in Vietnamese when the app language is Vietnamese and a known text exists. Other English text from Zalo is kept as Zalo sent it.
- **Internal Names Hidden:** special messages no longer show Zalo's internal names, such as "sendBubbleMessage" or "sendGroupCallMessage", as their text; the description is shown instead.
- **Menus Open On Hover:** the label filter, conversation filter, account and zBusiness menus open when the pointer rests on their button, and close shortly after the pointer leaves both the button and the menu. Clicking still opens them.
- **Filter Menus Stay In The Window:** the label and conversation filter menus stay inside the window and open upwards when there is no room below.
- **zBusiness Tools Corners:** the top corners of the zBusiness tools window are rounded again; its header and tab bar no longer paint square corners over the rounding.
- **Label And Type Filter In One Menu:** hovering the label button or the conversation filter button opens the same menu, which shows the labels or the conversation filters for the button you hover. The menu keeps the same gap from the top and from the right edge.
- **Storage Section Order:** call recordings sit above the temporary cache, and each block in Data & storage starts with a short note.
- **Contacts Category Switch Fix:** switching the contact category (for example to Friend requests) no longer closes the app.
- **Like Reaction Color:** the default like reaction shows the colored thumbs-up emoji in the composer and the quick-react button again.
- **System Theme Buttons:** in the system theme, every button type takes its fill, border, hover, text and disabled colors from the system palette; danger buttons keep the Zalos red because the system palette has no warning or error role.
- **Filter Tabs Keep Their Size:** the conversation tabs (All, Unread, Other, Direct) keep the normal font size and spacing; when they do not fit the row scrolls, and the label and conversation filter buttons no longer show a down arrow.
- **Message Box Setting In Chat:** the classic message box switch moved from Appearance to the Chat settings tab.
- **Menu Gap Matches Everywhere:** the label and filter menu, the composer tool menu and the emoji, sticker and GIF picker keep one 10 dp gap from their anchor and from the window edge. In the classic message box the emoji picker opens at the left corner.
- **Label Submenu In Chat Menu:** the conversation right-click menu shows Label as one row; hovering or clicking it opens the label list beside the menu.
- **Friend Requests Without Reload:** the empty friend request list no longer shows a Reload button, since requests refresh on their own.
- **Sound Preview Icon:** the message and ringtone pickers in Notifications show a speaker button right after the sound list; it switches to a stop icon while the sound plays.
- **Poll Voters Page Redesign:** the voters view groups people under each option with a count pill and a share bar, shows avatars with names, marks your own vote with a "Bạn" tag and keeps an empty-state line for options nobody picked.
- **Emoji Search Placeholder Fits:** the emoji search hint stays inside the picker at 125 % and 150 % zoom instead of running past its right edge.
- **Type Filter Button Highlight:** the conversation filter button lights up only while its own menu is open, not while the label menu is open from the label button.
- **Reaction Bar Stays Still:** the quick reaction bar keeps its buttons while the pointer moves over it and clicks, instead of rebuilding them on every hover.
- **Filter Menu Fits Long Labels:** the merged label and conversation filter menu grows to fit the longest label, also at 125 % and 150 % zoom, instead of cutting the text with an ellipsis.
- **Filter Menu Same Width:** the label and conversation filter lists share one menu width, wide enough for the longest label or filter text, and the menu's right edge lines up with the filter button.
- **Filter Tooltips Stay Visible:** hovering the label or filter button shows its name above the button, also while the menu is open.
- **Clear And Delete Buttons:** "Clear archive", "Clear now" and "Clear all" in Storage, the clear buttons in cache details, "Clear all" for composer drafts, "Delete conversation" and group invite deletion use the filled red style, so the destructive action is easy to spot.
- **Send Buttons:** the bank card send button and "Message" on a shared contact card use the filled blue style.

---

## [1.4.3] - 2026-12-06

### Added

- **Bank Accounts:** Composer ➜ "⋯" ➜ "Send bank transfer details" opens your saved bank accounts. Add an account with a bank picker (searchable, with bank logos), account number and holder name; edit or delete any account (delete asks first); send one to the open conversation with one click.
- **Fill In Bank Details Automatically:** paste a message such as "Vietcombank 0123456789012 NGUYEN VAN A" into the Bank accounts window and the bank, number and holder are filled in. The same check works on any message: right-click a message that contains an account number ➜ "Save bank account from message".
- **Bank QR Codes:** a bank account and a bank transfer card show a VietQR code made on this computer; click the code to enlarge it.
- **Bank Logos:** a bank transfer card and the bar above the message box show the bank's small logo, built into Zalos and drawn sharp at small sizes, so no download is needed.
- **Built-in Bank List:** Zalos knows the 76 Vietnamese banks (BIN, short name and full name) without an internet connection, and uses them to recognise bank names in text.
- **Bank Details In Text:** typing an account number with a bank name, such as "ACB 9489627", shows a bar above the message box with the bank, the number, and the buttons "Gửi thẻ" (send card) and "Lưu tài khoản" (save account). The bar grows with the text.
- **More Banks Recognised:** bank names, short names and common nicknames are recognised in pasted or typed text; amounts such as "1.000.000" and phone numbers are not taken for account numbers.
- **Hide Strangers From the Main List:** Settings › Privacy › "Hide strangers from the main list", or the tray menu's "Hide strangers", keeps chats with people you haven't added out of the main list. They still appear in search and under the Strangers filter, and friends are not affected. Off by default; unread counts and notifications are unchanged. (#63, thanks @nguyenphivn)
- **New Message Box:** the message box is one row by default: a tools button on the left (it opens the attach, send image and file, mention, reminder and other tools), the input in the middle, then emoji and send. It is one line high when empty and grows as you type, up to 8 lines. Settings › Appearance › "Use the classic message box" brings back the classic box with its toolbar. (#64, thanks @nguyenphivn)

### Changed

- **Navigation Bar Options In One Row:** the three navigation bar options in Settings › Appearance sit on one line, so the section takes less space.
- **Interface Scale and Font In One Row Each:** Settings › Appearance shows "Interface scale" and "Font" as rows like General settings, with the choice on the right, so they take less space.
- **Language In General Settings:** the language choice moved from its own tab into Settings › General settings.
- **Confirm Before Blocking or Reporting:** blocking someone, reporting a message, deleting a group reminder and deleting a previous profile picture now ask first.
- **Confirm With Enter:** Enter confirms the open dialog; for a delete or report, press Ctrl+Enter so a stray Enter cannot remove anything.
- **Passcode Entered Twice:** setting or changing the app passcode asks you to type the new one again, so a typo cannot lock you out.
- **Escape Closes Overlays:** Escape closes the first-run sync prompt and the conversation info panel when it covers the chat.
- **My Documents Naming:** the section is named "Tài liệu của tôi" (My Documents) everywhere, with the matching icon.
- **Long Names Are Shortened:** long conversation names, sender names and call member names end with "…" instead of running past their space.
- **Readable Urgency Labels:** "Quan trọng" text on the amber label is now dark, so it is easier to read.
- **Resend Failed Messages:** a text message that failed to send shows a "Resend" link next to "Failed".
- **Forward Waits for Confirmation:** "Sent" appears only after Zalo confirms the forward; clicking a row no longer forwards by accident, only the Send button does.
- **Profile Edits Stay Until Saved:** "Save changes" shows "Saving..." and closes the editor only after Zalo accepts the change; if saving fails your edits stay on screen.
- **Keyboard Reaches Icon Buttons:** Tab moves to the icon buttons, which show a focus outline and respond to Enter and Space.
- **Screen Readers Name the Sidebar Buttons:** each button in the left navigation bar is announced by its name (for example "Messages" or "Contacts") and whether it is selected.
- **Enter Opens the First Person:** pressing Enter in the sidebar search opens the first matching person.
- **Call Shortcuts:** during a call, Ctrl+Alt+A answers, Ctrl+Alt+D declines, Ctrl+Shift+M mutes or unmutes, Ctrl+Shift+C turns the camera on or off, and Ctrl+Alt+H ends the call. All five are listed in the Keyboard shortcuts window and can be changed there.
- **Bank Card Layout:** a bank transfer message shows the QR code on the left. On the right, the BIN sits at the top left and the bank logo at the top right, then the bank's short name (the full name appears on hover), the account number with a copy icon beside it, and the holder. Bank transfer messages no longer show the sender's avatar.
- **Bank Transfer Preview In Sidebar:** the conversation list shows only the bank name and account number for a bank transfer, without "[Bank transfer]" or "You:".
- **Labelled Bank Fields:** each field in the bank accounts window has a title, so it is clear what to enter.
- **Consistent Empty States:** empty lists across the app use the same empty-state design, with the same icon, title and text style.
- **Smaller Packages:** the JPEG XL image plugin only reads images now, about 2 MB smaller unpacked.

### Performance

- **Fewer Photo Decodes in Runs:** a run of photos sent together decodes only the photos on screen; hidden photos in the run are no longer loaded.
- **GIFs Pause Off-Screen:** animated GIFs stop animating when scrolled out of view.
- **Lighter Message Rows:** the group "seen by" avatars on your messages no longer rebuild on every update.
- **Faster Chats and Lists:** older history pages merge without copying the whole chat, conversation updates refilter only the changed chats, unknown senders are checked once per switch, the call video starts only when a video is shown, and icons and tooltips are created when needed (download progress refreshes every 5 %), and the quick message, reminder, message menu, reaction and seen-by windows open on first use.
- **Lighter Message Rows and Inputs:** the group "seen by" row, the video player in the photo viewer and the text field right-click menu are created only when they are needed.
- **Faster Realtime Events:** large realtime events are read on a background thread before they reach the interface.
- **Smaller Sidebar Previews:** a long last message keeps only its first 200 characters for the sidebar.
- **Location Map Loads Less:** the map only loads the tiles that are visible.
- **Group Call Tiles Update in Place:** when someone turns their camera on or off, only their tile changes; the other video tiles keep playing.
- **Faster Saves:** saving conversations and profiles reuses prepared database statements.
- **Smoother Calls:** incoming call video frames and their control messages are read without repeatedly moving the rest of the buffer.
- **Faster Conversation List:** updating a conversation (its name, mute, typing or draft) no longer scans the whole list, so it stays fast with many chats.
- **Smoother Scrolling in Busy Chats:** saving media details for new and older messages no longer scans the whole conversation, removing short freezes while scrolling. (#59, thanks @nguyenphivn)

### Fixed

- **Drafts Show In The Message Box After Sign-In:** a draft you left in a conversation shows in the message box again after you sign in; before, the sidebar kept the draft while the box stayed empty.

- **Saved Bank Accounts Show Their Details:** the saved bank accounts list could show empty numbers and names, because it read different field names from the ones Zalo sends.
- **Bank Card Sent Once:** a bank card you send shows once in the chat, not twice, until you restart Zalos.
- **Notification and Ringtone Sound Lists:** Settings › Notifications showed only the Preview button for "Message sound" and "Incoming call ringtone", with no list to pick a sound from; the lists are visible again.
- **Group History Pages From This Computer:** when Zalo cannot return a group's older messages, scrolling up keeps loading older messages saved on this computer instead of stopping at the latest 200. Cloud history for that group stays off until you sign in again. (#60, #61, thanks @nguyenphivn)

---

## [1.4.2] - 2026-12-05

### Added

- **Record Calls:** during a one-to-one or group call, audio or video, the record button saves the call's sound (your voice and the others') as a WAV file in your Music folder under "Zalos/CallRecordings". The recording stays on this computer; nothing is sent to the other people, and Zalos does not tell them. Settings › Data & storage has an "Open folder" button for it.
- **Choose Who Joins a Group Call:** the group video call button opens a list of the group's members with search; pick up to 7 people (everyone is ticked when the group fits) and press "Video call".
- **Wave Hello to New Members:** when someone joins or is added to a group while Zalos is open, the notice shows a "👋 Wave hello" button that sends "@name 👋" to the group, mentioning them.

### Fixed

- **Group Call Camera Shows to Everyone:** a camera turned on while a group call connects stayed hidden from the other people, who saw an empty tile; it now shows.
- **Group Calls Stay in the Chat:** a group video call left no entry in the chat, and the entries disappeared after restarting Zalos; they now stay, like one-to-one calls.
- **Starts Inside Firejail:** the AppImage, `.deb` and `.rpm` closed right after launch when run with Firejail (`firejail --appimage`) or with `QML_DISABLE_DISK_CACHE` set, because those turn off the precompiled interface that the packages rely on; Zalos now keeps it on and opens normally.
- **Importing a Zalo PC Backup Leaves Your Data Alone:** preparing a `.zl.zip` import briefly opened Zalos's own message database from a background task before switching to the import file, which could slow or drop a save happening at the same moment; the import now works only on its own file.
- **"Opened Elsewhere" Stays Paused:** after Zalo was opened in another browser or computer, Zalos reconnected on its own when the network came back or the computer woke up, signing the other one out; it now stays paused until you sign in again.
- **Unread Counts Keep Syncing:** unread counts could stop matching your other devices for the rest of the session after a reconnect or a contact update arrived during a sync; they now keep syncing.
- **Group History Always Loads:** opening a group or My Documents at the moment Zalos refreshed account data could leave the chat without its older messages until you signed out; the history now loads.
- **Restart Applies Graphics Changes:** "Restart now" after turning hardware acceleration on (or choosing Vulkan or OpenGL) kept using the old renderer, and the automatic switch to a safe renderer after a graphics error did not take effect; Zalos now restarts with the new setting.
- **Saved Media Not Given Up on Quit:** quitting or signing out while a photo, video or file was being saved for offline use counted as a failed download, and after three times that item was never saved; it now resumes on the next start.
- **Scheduled Messages Kept on Sign-Out:** signing out while a scheduled message was being sent erased all your other scheduled messages; they are now kept.
- **Dependency Check:** `--check-deps` reported two interface modules as missing on the AppImage, `.deb` and `.rpm` and failed, and from the AppImage in a terminal it printed nothing; it now checks only what Zalos uses and prints its report.
- **Search Shortcut While Locked:** Ctrl+K moved the cursor into the chat search behind the lock screen, so the passcode you typed next went into the search box; the shortcut now waits until Zalos is unlocked and no dialog is open.
- **Shared Files and Links Show Plain Names:** in Conversation info, file and link titles sent by others were read as formatted text, so a title with markup could change how it looked or load a remote picture; they are now shown as plain text.
- **Esc in the Photo Viewer:** with a reply or chat search open, Esc in the photo viewer cancelled the reply or closed the search instead of the photo; it now closes the photo, and Esc closes the screen picker during a call.
- **Real Online Status in Profiles:** another person's profile always showed the green "active" dot while connected; it now shows only when they are actually online.
- **Clearer Group Call Error:** a failed group call showed a raw technical error; it now says to check your connection and try again.
- **One-to-One Calls Connect With Sound and Video:** a one-to-one call could connect but play no sound or video from the other person, because Zalos ignored the call encryption key the server sends for these calls; it now uses that key.
- **Spinner Follows the Theme:** loading spinners kept their old colour after switching theme or accent colour.
- **Forwarding Several Messages:** the forward dialog labelled several selected messages "Contact card:"; it now says "Message content:".
- **Drawing Colour Highlight:** the colour you picked for drawing on a photo is now highlighted in the colour row.
- **Safer Destructive Actions:** unfriending, reporting someone, upgrading a group to a Community and deleting a catalog, product or auto-reply now ask you to confirm first.
- **Reminder Dates Checked:** a reminder with an invalid or past date no longer quietly becomes one hour from now; Add stays disabled until the date and time are valid.
- **Sound Preview Per Picker:** "Preview" in one sound picker no longer stops or replaces the preview from another.
- **Esc Closes What You See:** Esc in a poll or while editing your profile status now cancels that edit or asks before leaving the poll, instead of closing the whole window.
- **Real Chat Layout Breakpoints:** the search and More buttons and the composer's compact layout now follow the chat area's real width, so they no longer disappear or overlap when Conversation info is open.
- **Mark as Read Frees Memory:** "Mark as read" from the sidebar kept up to 200 messages in memory for each chat until sign-out; it now releases them like other chats.
- **Lock Screen Passcode Focus:** after a passcode lockout ends, the passcode field takes focus again so you can type straight away.
- **Smaller Fixes:** the "Save as" name keeps `#` and other symbols, the mention button tooltip is correct, the two call buttons are labelled differently, the Contacts invitation tabs show their own titles and empty states, editing a label and cancelling keeps the saved name, the swipe-back gesture fires once per swipe, and the device list no longer shows raw IDs.

### Changed & Improved

- **Group Calls Out of Beta:** starting group video calls is no longer marked beta. Incoming group calls are not verified against live group calls yet.
- **Phone History Sync Out of Beta:** phone history sync (v1, with automatic v2 fallback) is no longer marked beta.
- **Reaction Notifications and Read Sync Limits Documented:** reactions notify only while Zalos is running and the window is unfocused; sending that you saw a reaction is best-effort and not verified live; read state syncs for one-to-one and group chats, but not for Official Accounts and sub-chats.
- **Group Call Grid Shows Everyone:** the group call grid has a tile for each member, with their name and avatar when the camera is off, a camera-off icon, and a screen icon on a shared screen.
- **KDE Accent Without a Custom Colour:** with "Follow system" theme, Zalos now takes the accent from the KDE selection colour when no custom accent is set, instead of always using its own blue.
- **Link Previews and Downloads Stay Off Your Local Network:** link previews and downloads no longer contact devices on your local network: addresses such as 192.168.x.x, 127.0.0.1 or localhost are refused, names that resolve to them are refused, and redirects to them are refused too.
- **Group Calls Say When They Aren't Encrypted:** a group call that Zalo does not encrypt now shows "This group call is not encrypted" while it runs.
- **Group Calls Are Video Calls:** the voice call button is gone from groups in the chat header and Contacts, as in the Zalo phone app; the video button starts the group call.
- **Group Calls Retry When Zalo Says This Version Can't:** when Zalo refuses a group call with "The current version does not support group call", Zalos asks Zalo to allow group calls for this sign-in, as the Zalo PC app is allowed, and tries once more. Group calls stay in beta.
- **Calls Use Only Public Addresses:** call media is sent only to public servers and peers; a private-network or local address supplied by the server or another participant is ignored.

---

## [1.4.1] - 2026-12-04

### Added

- **Open Zalo Links in Zalos:** `zalo://` links and `zalo.me` links for a phone number, a username, a conversation, a group invite or "create group" now open the matching chat, profile or group in Zalos, including when Zalos is already running or still signing in. `zalo.me/<phone number>` links in chats open the profile instead of the browser.
- **Zalo Light & Zalo Dark Styles:** Settings › Appearance now offers a style under the Zalo Light and Zalo Dark themes. Zalo Light has Standard, Soft (warm ivory background, gentler on the eyes) and High contrast; Zalo Dark has Standard, Pitch black (true black background for night use) and High contrast. Standard keeps the original colors, each theme remembers its own style, and the theme previews show the chosen style. The choice is hidden under System Theme, which keeps following the desktop.

### Changed & Improved

- **Smaller JPEG XL Support:** the `.jxl` photo decoder is now a single plugin file in the AppImage, `.deb` and `.rpm`; the separate libjxl and Little CMS 2 libraries are no longer shipped, and `.jxl` photos open as before.
- **Login QR Code Without a Bundled Generator:** the QR code on the login screen and the link preview are now drawn by an encoder written in this project instead of a bundled third-party library. It produces medium error-correction byte-mode codes, which is what login needs.
- **More of the Interface Compiled Ahead of Time:** about 93% of the interface logic now runs as compiled code instead of being interpreted (up from about 91.6%), so chat, contacts and settings respond faster; the build now fails below 93%.
- **Startup Time in the Log:** the log records how long Zalos took to show its first frame, to compare startup speed between versions.
- **Smaller Bundled Qt:** the AppImage, .deb and .rpm no longer ship the unused QtCore QML module.
- **One Look for Every Menu:** all menus — chat list, filters and labels, messages, chat header, composer, pinned messages, account, screenshot, zBusiness, text editing, drop-down lists and the group member menu in Conversation info — now share the same frame, rows, icons and dividers, and widen to fit their longest item so labels are no longer cut off. "Xem trong đoạn chat" is now "Xem trong chat".
- **Language Setting Matches Interface Scale:** Settings › Language now picks Tiếng Việt or English with the same pill buttons as Interface scale.
- **Interface Controls Drawn by Zalos:** scroll bars, pop-up panels, tooltips, sliders, progress and busy indicators are now drawn by Zalos in the app theme instead of Qt's default style, so they look the same on every desktop; scroll bars appear only while you scroll and only when there is something to scroll; the AppImage is about 0.5 MB smaller.
- **System Theme Preview Shows Your Desktop:** in Settings › Appearance, the "Theo hệ thống" card now shows the colours Zalos will actually use with your desktop's current light or dark mode, colours and accent, instead of a fixed half-light, half-dark picture, and updates when you change the desktop theme.

### Fixed

- **Link Card Preview:** link cards in chat no longer fail with a script error when loading their preview image.
- **Add Members to a Group:** the "Add member" button in a group chat, its header and Conversation info did nothing; it now opens a friend picker that hides people already in the group.
- **AppImage Starts on Minimal Systems:** on systems without the X keyboard library `libxcb-xkb` (such as a clean Ubuntu 22.04), the AppImage closed right after launch without showing a window; it now ships that library with its keyboard fallback.
- **Remove Members from a Group:** "Remove from group" in Conversation info did nothing. It now removes the member, the member list refreshes right away, and a failure (such as missing permission) shows a clear message.
- **Clearer GIF Icon:** the GIF button in the message composer looked broken at its small size; it is now a solid GIF badge with thicker letters.
- **Photo & Video Viewer Toolbar Follows Interface Scale:** above 100% interface scale, the viewer's top toolbar and drawing toolbar no longer cut off their buttons, and the video seek bar grows with the scale.
- **Printing Pictures:** "Print picture" (Ctrl+P) in the photo viewer claimed it had sent the picture even when nothing reached a printer. It now opens the system print dialog so you can choose a printer, prints the picture fitted to the page (with your drawings and notes), and tells you when no printer is set up or printing fails. Its button now shows a printer icon.
- **Phone Sync Brings Every Conversation and Waits for You:** syncing from the phone no longer skips conversations whose newest message was already on this computer, so their older messages now come across. You have 10 minutes instead of 3 to tap Allow on the phone the first time. When the phone sends messages but not the details needed to read them, Zalos retries that part once and then stops with a clear message, or keeps what finished as a partial sync you can continue, instead of the wrong "did not send a backup within 30 minutes" ([#55](https://github.com/cpfriend1721994/zalos/issues/55), thanks to [@nguyenphivn](https://github.com/nguyenphivn) for PR [#56](https://github.com/cpfriend1721994/zalos/pull/56)).
- **Phone Sync Copes with Slow Phones and Network Drops:** while the phone is still sending messages, Zalos waits up to 3 minutes for the details it needs to read them instead of giving up that part after 1 minute. When the network drops for more than 2 minutes during a phone sync, the conversations already finished are kept as a partial sync you can continue with Sync again, instead of the whole sync failing.
- **No Flash When Opening a Chat in Dark Theme:** clicking a chat in the chat list briefly flashed light grey on the chat you left and the one you opened; the highlight now fades smoothly. The same fix applies to the categories in Contacts and the buttons on the left navigation bar.
- **Zalo Emoji Match Zalo:** the Zalo tab of the emoji picker showed some emoji twice and many faces that did not match Zalo (for example `:b` is heart eyes, `;d` thinking, `:-h` angry, `b-)` a big grin and `/-flag` the Vietnamese flag). Every Zalo emoji now appears once with its closest look, the sunglasses laughing face `:))` is back, and picking one sends the Zalo code so people on Zalo see Zalo's own picture; Zalo codes in received messages show the same way.

## [1.4.0] - 2026-12-03

### Added

- **Reaction Bar on Hover:** hovering the quick-reaction button on a message for a moment shows a row of reactions above it, like Zalo PC; click one to react. Clicking the button itself still sends your default reaction ([#49](https://github.com/cpfriend1721994/zalos/issues/49)).
- **Choose the Interface Font:** Settings › Appearance › Font keeps Zalos's built-in Noto Sans by default, and can follow the desktop font or use any installed font that displays Vietnamese; each font is listed once (bold, light and condensed variants fold into their family), previewed in its own typeface, and the change applies right away across every screen.

### Changed & Improved

- **Qt 6.11.3, C++20 & Snap `core26`:** raised the minimum Qt version to Qt 6.11.3 and the C++ standard to C++20 across Zalos and `zcall-cpp`, removed legacy Qt 6.4 fallbacks (`ZBoundLoader`), and moved the Snap package to `core26` (Ubuntu 26.04) while preserving Ubuntu 22.04 AppImage compatibility.
- **Bundled Qt 6.11.3:** the `.deb`, `.rpm` and AppImage now ship Qt 6.11.3 instead of Qt 6.8.3, which no longer receives open-source fixes, bringing a year and a half of security and bug fixes to image decoding, networking and the interface. Packages still run on the same distributions: the AppImage on Ubuntu 22.04, Debian 12 and newer, the `.deb` on Ubuntu 24.04 and newer. The Snap keeps Ubuntu 26.04's Qt 6.10.
- **Newer Media Libraries:** FFmpeg 7.1.6, and a JPEG XL decoder built from libjxl 0.13.0 with Brotli 1.2.1 and Highway 1.4.0 inside it (KDE kimageformats 6.24) instead of Ubuntu 24.04's libjxl 0.7, so `.jxl` photos from chats go through an up-to-date decoder.
- **Modular Core & Faster Parallel Tests:** split `ZaloSession` into core, REST API and realtime units, centralized shared `QSettings` access in `AppSettings`, extracted `SettingsAboutTab`, isolated the 5 system test suites to run in parallel, and added `scripts/bump-version.sh` with a release-gate version check.
- **Compile Once & Smaller Building Blocks:** the app and its tests now link one shared `zalos_app` library and QML plugin, so the C++ and QML are compiled once instead of twice (about 20 % less build CPU) and test-only `ZALOS_TESTING` builds are gone; Settings is split into one file per tab plus shared rows, the chat screen's quick messages, reminder and message menu and each message card (contact, link, bank, location, voice, call) live in their own files; window and dialog state moved to `ZaloClient.ui`, Zalo Business tools to `ZaloClient.business`, poll code to its own unit, every remaining direct `QSettings` use in `ZaloClient`/`ThemeManager` goes through `AppSettings`, and the chat test suite is split into `chat` and `social` suites that run in parallel.
- **Faster Chat List Updates:** a new message, opening a chat or a renamed contact now moves or refreshes only that chat's row instead of filtering and re-sorting the whole chat list.
- **Lighter Chat Screen:** the chat's "more" menus, the text size and color pickers and the delete confirmations are created the first time you open them instead of with every chat screen.
- **Voice Messages Start Sooner:** Zalos reads only the start of a voice message to recognize it before playing.
- **Quicker First Action After a Break:** when you return to Zalos after a while, it reconnects to Zalo in the background so your next message or action doesn't wait for the connection.
- **Smaller Packages:** the JPEG XL decoder is about 1.1 MB smaller, the local database driver is 0.2 MB smaller and keeps only the full-text search Zalos uses, the emoji font is 124 KB smaller with pixel-identical emoji, two unused Qt modules (Shapes, XmlListModel) are no longer shipped, and packages built with Qt 6.10 or newer carry only the compiled interface instead of its source text.
- **Faster Media Bookkeeping:** matching downloaded photos and files to the messages you send now uses indexed lookups.

### Fixed

- **Snap Icons and Install:** the Snap bundles Qt's SVG plugins, so the app logo and SVG icons show up, and its Qt package list uses the Ubuntu 26.04 names, so the `core26` Snap builds again.
- **Recalled Messages Leave No Trace:** when a message is recalled, Zalos keeps only what it needs to identify it and drops its text, photo and file links from this computer. Messages recalled before this update are cleaned once on the next start, and backups no longer carry words from recalled, deleted or expired messages in the search index ([#45](https://github.com/cpfriend1721994/zalos/issues/45)).
- **Replies Don't Quote Recalled Messages:** if the message you are replying to is recalled, deleted or expires while you type, the reply bar closes and the reply is sent without the quote ([#46](https://github.com/cpfriend1721994/zalos/issues/46)).
- **Auto-Saved Media Follows Removed Messages:** a photo or file that was still downloading when its message was recalled, deleted or expired is discarded instead of being saved, and is not downloaded again. Messages deleted from another device also remove their saved media ([#47](https://github.com/cpfriend1721994/zalos/issues/47)).
- **Shared Media Saved Under the Right Chat:** when the same photo or file appears in two chats before it finishes downloading, it is saved under the chat it ends up belonging to, so deleting either chat removes the right files ([#48](https://github.com/cpfriend1721994/zalos/issues/48)).
- **Oversized Media Downloads Stop Earlier:** auto-saved downloads that exceed the configured size limit abort as soon as the server reports `Content-Length` headers instead of reading up to the limit first.
- **One-Line Chat Previews:** a last message with line breaks no longer spills over the chats below it in the chat list or the forward dialog, and Zalo PC imports store a one-line preview ([#50](https://github.com/cpfriend1721994/zalos/issues/50)).
- **Text Cursor Over Input Boxes:** the search box and the message box show the text cursor across their whole area, and clicking anywhere in the search box puts the cursor in it ([#52](https://github.com/cpfriend1721994/zalos/issues/52)).
- **Centered Quick Emoji:** the emoji in Settings' default quick emoji picker sit in the middle of their circles instead of riding high.
- **Welcome Slides at Large Scale:** the illustrations on the welcome screen grow with the interface scale, so at 125% and 150% icons such as the privacy slide's eye, lock and shield stay inside their card.
- **Dark Theme Radio Buttons:** selected radio buttons in Zalo Dark use the same blue as checkboxes and switches instead of a lighter blue.
- **Chat List Tabs Stay on One Line:** with a wide font or a large interface scale, the All · Unread · Other · Direct tabs shrink to fit, so the label and type filters stay on the same line instead of dropping below.
- **Zalo PC Backup Export Uses Far Less Memory:** exporting a `.zl.zip` backup of a large account no longer keeps every message it has read in memory, which on an account with about 740,000 messages pushed Zalos to about 3.8 GB that was never released; media references keep only the few fields needed to name the files ([#54](https://github.com/cpfriend1721994/zalos/issues/54)).
- **Zalo PC Backup Export Shows Real Progress:** the progress bar moves while messages and media are prepared and while the backup is written, and the file is saved to the drive in steps, so writing to a USB stick no longer looks frozen and then jumps to 100% ([#54](https://github.com/cpfriend1721994/zalos/issues/54)).
- **Safer Backup Import:** links to files on this computer inside an imported backup are dropped, so forwarding an imported message can never upload an unrelated file from your computer.
- **Text From Others Shown as Typed:** names, poll options, bank card details, profile fields and other text from other people are always shown as plain text and never interpreted as formatting.
- **Notification Buttons Respect the Lock:** buttons on Zalos notifications only react to the desktop's notification service; while Zalos is locked, "Answer" brings up the lock screen instead of picking up the call, and "Mark as read" waits until you unlock.
- **Login Cookies Stay on Zalo:** your session cookies are sent only to Zalo's own servers, not to the image and file servers that host media.
- **Temporary Files:** cleaning up temporary files only touches files that belong to you.
- **Large Pictures Don't Spike Memory:** very large PNG, WebP or GIF pictures are decoded one at a time, since Qt 6.11 decodes them at full size before shrinking them.

## [1.3.6] - 2026-12-02

### Added

- **Right-Click Search Results:** right-click a message in search results to open it, reply to it, forward it or copy it. Reply and forward work when the message is in the conversation you have open; open the message first for any other conversation. Right-click a person or group in search results for the same menu as in the conversation list.
- **Right-Click Text Menus:** right-click a text box (search, composer, login and dialog fields) for a Telegram-style menu with Undo, Redo, Cut, Copy, Paste, Delete and Select All, each showing its keyboard shortcut. Cut and Copy are hidden in password fields.
- **Media Keys for Voice Messages:** a voice message that is playing can be paused, resumed, moved within and stopped from the keyboard media keys or the desktop's media widget. A paused voice message keeps its place and shows the play icon.
- **Reply With Ctrl+Up / Ctrl+Down:** Ctrl+Up jumps to the previous message you can reply to and Ctrl+Down to the next one; past the newest message it cancels the reply. The shortcuts are listed in the keyboard shortcuts window.
- **Zalo PC Backups:** Settings → Sync & backup can import Zalo PC `.zl.zip` backups and export one Zalo PC can open, for the account you are signed in with. Zalos asks before it fetches the backup key from Zalo, because Zalo may record it as a Zalo PC sign-in. Messages already on this computer, for example from phone sync, are not added twice; when their photos or files can no longer be downloaded, the copies from the backup are attached to them instead, and a later sync keeps those copies. Messages Zalo PC cannot read and attachments no longer on this computer are skipped and counted, and hidden chats are never exported. Opening imported videos inside Zalo PC is not yet confirmed ([#38](https://github.com/cpfriend1721994/zalos/issues/38), [#41](https://github.com/cpfriend1721994/zalos/issues/41), thanks to [@nguyenphivn](https://github.com/nguyenphivn) for PR [#39](https://github.com/cpfriend1721994/zalos/pull/39)).

### Changed & Improved

- **Long Labels Wrap:** at 125% and 150% interface size, long labels in Settings (theme options, chat background, storage, About and the update check), Contacts, Conversation info and the Kiki assistant view wrap onto a second line instead of being cut off with "...".
- **Drop-downs Fit Their Text:** drop-down lists grow to fit their longest option.
- **JPEG XL Photos Open:** the .deb, .rpm and AppImage packages include a JPEG XL decoder, so `.jxl` photos from Zalo display instead of showing a failure message ([#42](https://github.com/cpfriend1721994/zalos/issues/42), thanks [@nguyenphivn](https://github.com/nguyenphivn)).
- **Menus Share One Style:** chat actions, sidebar menus, the navigation rail and the text menus use the same surface, padding and close behaviour, so they look and dismiss the same way.
- **Tray Badge Follows Muting:** the unread badge on the tray icon is red for new messages and mentions, and grey when every unread chat is muted and nobody mentioned you, like Telegram.
- **Sign-In Follows Zalo Web:** at sign-in Zalos reads the current Zalo Web API version, and QR sign-in uses Zalo's current flow, including the second scan some accounts are asked for.
- **Grouped Keyboard Shortcuts:** the keyboard shortcuts window sorts shortcuts into Conversations, Editing, Composer and Interface & app cards, in two columns on wide windows and one on narrow ones. The text editing shortcuts (Undo, Redo, Cut, Copy, Paste, Select All) are listed too.
- **Menus Follow Zoom:** right-click and "More" menus scale their spacing and rounded corners with the interface size, like the rest of the window.
- **Close Buttons Explained:** the close (X) buttons of dialogs, the reply bar, in-chat search and pinned messages show what they do on hover and are announced by screen readers.
- **Quoted Messages Found More Often:** tapping a quote finds the original message even when it was saved under a different ID, such as a message that came from phone sync or a backup.
- **Backups Use Less Disk:** importing or exporting a backup no longer keeps extra copies of every attachment and checks for free space first. Hidden chats are left out of `.zbak` exports too, and backup messages follow the app language.
- **Smaller Packages:** the AppImage, .deb and .rpm no longer carry libraries and display plugins Zalos never loads.
- **Faster Builds and Packaging:** precompiled QML headers, a shared core library, faster linking with `mold`, prebuilt bundled Opus (and system Opus on Nix), parallel multi-threaded .deb/AppImage/RPM packaging, Ninja for Snap builds and native x86_64-to-ARM64 cross-compilation cut build and packaging times across x86_64 and ARM64.

### Fixed

- **Catch Up Missed Messages After Reopening:** Zalos now remembers where your message feed left off per account across restarts (and clears it on sign-out), so messages sent on your phone while Zalos was closed are fetched when you open the app again ([#43](https://github.com/cpfriend1721994/zalos/issues/43), thanks [@binhanpigrim764](https://github.com/binhanpigrim764)).
- **Sync Prompt Returns After Sign-In:** if this computer has no older messages stored after you sign in, Zalos offers to sync messages from your phone again, even if you synced before. "Don't ask again" still hides it.
- **No Sync Button In Group Chats:** empty group chats no longer show the "Sync messages from phone" button.
- **Welcome Buttons No Longer Overlap:** "Keyboard shortcuts", "Sync from your phone" and "Customize appearance" move to a new row at larger interface sizes instead of sitting on top of each other.
- **Sidebar Tabs Stay Whole:** when the window is too narrow for the conversation tabs and the label and filter buttons side by side, the buttons move to a row below so every tab stays visible at any zoom.
- **Header Follows Zoom:** the chat header and its avatar resize with the interface zoom, so the member count no longer spills below the header after zooming.
- **Filter Menu Fits Its Text:** the conversation filter menu is sized to its longest row, so "Mark as read" is no longer cut off.
- **Backup Section Stays in View:** opening Settings at "Backup & transfer" on a short window keeps the export and import buttons on screen, even when the page is still settling as Settings opens. Thanks to [@nguyenphivn](https://github.com/nguyenphivn) for PR [#44](https://github.com/cpfriend1721994/zalos/pull/44).
- **Notification Sound Row Stays In Window:** on narrow windows the sound pickers wrap the "Preview" button and long sound names onto their own lines instead of running past the settings window.
- **Labels Wrap With Wide System Fonts:** the passcode field hint, the "Hardware acceleration (GPU)" row in About and the QR sign-in heading wrap onto a second line instead of being cut off when the system font is wide.
- **Unreadable Media Says So:** a photo or video that cannot be opened shows "Couldn't open this photo" or "Couldn't open this video" instead of "expired" ([#42](https://github.com/cpfriend1721994/zalos/issues/42), thanks [@nguyenphivn](https://github.com/nguyenphivn)).
- **Downloads Never Saved Half-Written:** a file whose last write fails (for example when the disk is full) is retried instead of being kept as if it were complete; synced phone history batches get the same check.

---

## [1.3.5] - 2026-12-01

### Added

- **Add Friend From a Profile:** a profile of someone who is not yet your friend shows a "Kết bạn" button that sends a friend request with the standard greeting; it changes to "Đã gửi lời mời" once Zalo has accepted the request.
- **Sticker and GIF Buttons:** the composer toolbar now has Emoji, Sticker and GIF buttons side by side; Sticker and GIF open their tab directly, like Zalo PC ([#29](https://github.com/cpfriend1721994/zalos/issues/29)).
- **Choose How Zalos Draws:** with "Tăng tốc phần cứng (GPU)" on, Settings › Cài đặt chung › "Cách vẽ giao diện" offers Tự động / OpenGL / Vulkan. The option appears only after a separate check confirms the machine has a working Vulkan GPU (graphics queue, swapchain and the window system's surface support); the same check runs at startup whenever Zalos is about to use Vulkan, and if Vulkan is missing Zalos switches back to normal mode without the GPU and says so ([#31](https://github.com/cpfriend1721994/zalos/issues/31)).

### Changed & Improved

- **OpenGL by Default on Wayland:** with hardware acceleration on, the automatic choice uses OpenGL in Wayland sessions instead of Vulkan, avoiding a Mesa Vulkan crash seen on AMD GPUs ([#31](https://github.com/cpfriend1721994/zalos/issues/31)).
- **Smoother Free-Spin Scrolling:** fast mouse-wheel spins (such as free-spin wheels) keep their momentum instead of stopping short on every step ([#32](https://github.com/cpfriend1721994/zalos/issues/32)).
- **Realtime Connection Diagnostics:** when the live connection to Zalo drops or fails, the socket error and close code are written to the log (`--debug` terminal or `logs/zalos.log`), so connection problems can be traced ([#35](https://github.com/cpfriend1721994/zalos/issues/35)).
- **Clearer Quick Reaction Button:** the quick-reaction button on a message stays grey until you point at it, so it no longer looks like you have already reacted ([#28](https://github.com/cpfriend1721994/zalos/issues/28)).
- **GNOME & GTK3/GTK4 Integration:** in "Theo hệ thống" mode, GTK desktops (GNOME, XFCE, Cinnamon, MATE, Budgie, Pantheon) use an Adwaita light/dark palette preset and read `@define-color` overrides from `~/.config/gtk-{4,3}.0/gtk.css` alongside system accent colours; font detection and live config watching now also read `~/.config/gtk-{4,3}.0/settings.ini`; native Wayland frames prefer the `adwaita` decoration plugin on GTK desktops, and "Dùng khung cửa sổ của Zalos" mirrors the desktop's `button-layout` (left/right side and visible buttons) ([#33](https://github.com/cpfriend1721994/zalos/issues/33)).
- **Cleaner Profile Actions Layout:** the user profile modal now places all primary actions on one compact row right below the status card (`Kết bạn` + `Nhắn tin` + icon-only `Chia sẻ danh thiếp`/`Thêm vào nhóm` for strangers, `Nhắn tin` + icon-only call/share/group buttons for friends, or `Chỉnh sửa thông tin` + share icon for your own profile) and groups moderation actions (`Báo cáo`, `Chặn`/`Bỏ chặn`, `Xóa bạn`) into a single compact horizontal row at the bottom.
- **Smoother Scrolling With the System Theme:** on GNOME and other GTK desktops, "Theo hệ thống" no longer rebuilds the desktop palette for every colour Zalos draws, so long chats and the chat list scroll more smoothly.
- **Faster Catch-Up After Being Offline:** large batches of messages arriving at reconnect are decrypted off the main window thread; auto-save skips media types you turned off, writes each batch of incoming messages in one go, copies already-cached media in the background and refreshes its totals in batches instead of after every file; its in-memory index uses far less memory and no longer checks every saved file at sign-in.
- **Lighter Photos and Stickers:** chat photos, stickers and rounded images are decoded closer to the size they are shown (HiDPI screens no longer decode them twice as large), using less memory.
- **Lighter Screen Sharing:** an unchanged screen is no longer re-encoded on every capture tick on X11.
- **Quicker Startup With Vulkan:** the Vulkan check result is remembered until the graphics driver changes, instead of running at every launch.
- **Jumping to Old Messages Loads Less:** jumping to a quoted or searched message loads at most 1,500 messages in between.

### Security

- **Safe Backup Import:** a crafted backup file can no longer write or delete files outside Zalos's own folder; imported data is integrity-checked and extraction has size limits.
- **No Local Files From Shared Media Links:** links in a conversation's shared media list are filtered like message links, so a peer cannot point them at files on your computer; files copied out of Zalos stay readable only by you.
- **Names Shown as Plain Text:** names, group names, callers and link titles are always shown as plain text, so they cannot load images from other servers or change how the window looks.
- **Private Temporary and App Files:** pasted images, screenshots, print jobs and forwarded files are staged in Zalos's private folder instead of the shared `/tmp`, and every file Zalos creates is readable only by you.
- **Risky Files Open Their Folder:** files that can run programs (`.desktop`, `.exe`, `.jar`, `.sh`, …) open their folder instead of being launched directly.
- **Hardening:** the single-instance socket lives in your runtime folder, phone history sync and backups have size limits, helper programs no longer inherit the AppImage's private libraries or window activation token, the updater stages the new AppImage safely and only trusts its own AppImage path, browser sign-in import ignores look-alike domains, and an unused text-recognition stub was removed.

### Fixed

- **Sticker Cache Keeps Recent Stickers:** when the sticker info cache is full, the oldest entry is dropped instead of an arbitrary one.
- **Chat Layout Matches the List at Scaled Sizes:** the compact chat layout now switches at the same window size as the chat list when the interface is scaled, so the two no longer disagree between 720 and 900 px wide windows at 125%.
- **Group Info No Longer Spills Down:** the member list in a group's info panel shows 5 members with "Xem tất cả" to expand, instead of 30 rows that pushed the sections below far down.
- **@Mention List Scrolls:** the mention picker lists up to 50 matching members (instead of 8) and scrolls with the mouse wheel and the arrow keys, keeping the highlighted name in view.
- **Light Theme Hover No Longer Flashes:** conversation rows fade to the hover colour without a grey flash in the light theme; the same fix applies to the folder circles in the dark theme.
- **Graphics Crashes Fall Back Safely:** if Zalos crashes while drawing with the graphics card (Vulkan or OpenGL), the next launch switches back to normal mode without the GPU and says so; only real crashes on the drawing thread count, so being closed or killed never turns the graphics card off. The startup log now also shows the drawing method Qt actually uses ([#31](https://github.com/cpfriend1721994/zalos/issues/31)).
- **Pinned Chats No Longer Flash Grey:** pointing at a pinned conversation in the light theme fades straight to the hover colour ([#28](https://github.com/cpfriend1721994/zalos/issues/28)).
- **Album Photos No Longer Shift After Scrolling:** photo messages keep their height once the image loads instead of resizing a few times, and the chat prepares more messages ahead, so the first scroll through an album-heavy group is smoother ([#32](https://github.com/cpfriend1721994/zalos/issues/32)).
- **Light Theme Contrast:** buttons, drop-down lists and text fields on grey cards (for example "Đổi…" next to the download folder) now have a white fill and a clearer border; expired photo placeholders stand out from the chat background; date pills in the chat are easier to read.
- **Default Quick Emoji Centred:** the emoji in Settings › Trò chuyện's default quick-emoji circles sits centred.
- **No Replayed Events After Reconnect:** WebSocket queue pulls resume from the last observed action cursor across reconnects instead of restarting from the beginning of the queue.
- **Scheduled Messages Do Not Resend After a Crash:** in-flight scheduled messages are saved as sending and marked failed on next launch if the app closed mid-send, so you can check before retrying instead of sending a duplicate.
- **Mutual Groups Fit the Profile:** the "Nhóm chung" list on a profile shows 3 groups, and "Xem thêm" opens up to 5 rows that scroll beyond that, at every interface scale, so the last row no longer runs into the buttons below.
- **Quick Message Suggestions No Longer Overlap:** the `/` suggestion list shows each quick message on one line, so multi-line quick messages no longer spill over the rows below ([#36](https://github.com/cpfriend1721994/zalos/issues/36)).

---

## [1.3.4] - 2026-11-30

### Added
- **Update Banner:** a new version shows a small banner at the top of the chat list (like Zalo PC) instead of a short toast: "Cập nhật" downloads, verifies and installs it in the app (AppImage, .deb, .rpm) or "Tải về" opens the release page, "Xem thay đổi" shows the release notes, and "Để sau" hides it for this version for 3 days. Download progress, "Khởi động lại" when installed and errors with a retry stay in the same banner, and the first launch after an update offers "Có gì mới". Snap and Flatpak installs are left to their store.
- **Zalos Window Frame:** Settings › Giao diện › "Dùng khung cửa sổ của Zalos" (off by default) replaces the system frame with Zalos's own title bar, in the style of Telegram Desktop: drag to move, double-click to maximize, minimize/maximize/close buttons and resizable edges. It applies after a restart.
- **Live Interface Scaling with 110%:** Settings › Giao diện › "Tỉ lệ giao diện" adds **110%** (defaulting to **100%**), applies `80% / 90% / 100% / 110% / 125% / 150%` live without restarting ([#25](https://github.com/cpfriend1721994/zalos/issues/25)), and supports Chrome-style zoom controls (`Ctrl++` / `Ctrl+=`, `Ctrl+-`, `Ctrl+0`, and `Ctrl+Scroll`) with a live scale notice. Scaling is applied inside the app with integer-rounded dimensions, fonts, icons and avatars so imagery stays crisp on fractional scales, and the Settings navigation rail automatically sizes to keep tab labels unclipped across scales.
- **Auto-Saved Local Media Archive:** photos, voice messages, videos and files arriving live or via Sync are queued and saved automatically into an account-scoped local archive in `AppDataLocation` via cookie-less HTTPS requests to official Zalo CDN hosts (with cache rescue, configurable per-type toggles and MB size cap in Settings › Đồng bộ & sao lưu, archive management in Settings › Dữ liệu & bộ nhớ, recall/expiry/user-delete cleanup, and an opt-in delete checkbox on logout that defaults to keeping saved media) ([#23](https://github.com/cpfriend1721994/zalos/issues/23)).
- **Data Export & Import (`.zbak`):** Settings › Đồng bộ & sao lưu can now estimate, stream-export (with category selection, progress and cancel) and checksum-verified import/merge message history and archived media back into the matching account without overwriting existing items ([#23](https://github.com/cpfriend1721994/zalos/issues/23)).

### Changed & Improved
- **Linked Devices Refresh by Themselves:** Settings › Về ứng dụng › "Thiết bị liên kết" loads the list on its own each time you open it and reuses it for 2 minutes instead of asking Zalo again, so the "Làm mới" button is gone; while it loads the list shows "Đang tải danh sách thiết bị…", and a failed load is retried the next time you open it.

### Fixed
- **Short Freezes While Using the App:** the window no longer stalls for a moment every few minutes, shortly after closing a dialog such as Settings or a profile, or every 15 minutes when the friend list is refreshed. Memory is now given back to the system only while Zalos is hidden in the tray, closing a dialog no longer throws away what is already drawn on screen, and the periodic refresh only saves and redraws friends whose name or photo actually changed.
- **fcitx5 Input Method:** the .deb and AppImage packages now include the fcitx5 input plugin for Qt, so Vietnamese typing on KDE/fcitx5 goes through fcitx5 directly instead of its IBus compatibility layer ([#27](https://github.com/cpfriend1721994/zalos/issues/27)).
- **Smoother App:** sending a GIF and receiving phone history no longer freeze the window, startup with many groups is faster, pictures use less memory, animations stop when they are not on screen, and jumping to a very old message shows a notice instead of freezing.
- **Watched Video Cache Accounting & Pruning:** `cache/videos` is now tracked, displayed, clearable and pruned under Settings › Dữ liệu & bộ nhớ via `StorageManager` ([#23](https://github.com/cpfriend1721994/zalos/issues/23)).
- **System Dark Theme Layer Separation & Contrast:** in "Theo hệ thống" mode with dark/near-black desktop palettes (e.g. `#0F0F12`), surface layers (rail, chat background, sidebar, input field and bubbles) now separate perceptually in OKLab instead of multiplying dark RGB channels toward black, and subtle controls, placeholders, badges and secondary text meet WCAG contrast minimums across Light, Dark and System themes ([#25](https://github.com/cpfriend1721994/zalos/issues/25)).
- **High-Scale Layout and Icon Spacing (125% / 150%):** scaled icon wrappers, avatar slots, group member rows, quick-action circles, and delegate heights across the conversation info panel, chat views, and modals with `Theme.dp(...)` so icons and avatars no longer crowd or overlap at 125% and 150% UI scale.
- **Crisp Light Borders & Smooth Settings Frame:** replaced 4-sided borders on the chat header, in-chat search bar, and conversation info panel with single 1 px edge hairlines, lightened the Zalo Light border/divider contrast to match Dark mode weight, and drew `SettingsModal`'s rounded 1 px border above inner panes so the left nav rail no longer notches the title bar edge.
- **Settings Theme Preview & Default Emoji Alignment:** matched the "Theo hệ thống" preview card's rounded frame, inset rail, and chat panes cleanly to the Light and Dark cards with no corner bleed when selected, and centered the "Biểu tượng cảm xúc mặc định" glyphs inside their circular buttons.
- **Missing Title Bar on GNOME Wayland:** bundled Qt now includes the `wayland-decoration-client` plugins (`libadwaita.so`, `libbradient.so`), restoring the title bar, minimize/maximize/close buttons and window resizing on GNOME Wayland (CachyOS GNOME, Ubuntu 24.04 / 26.04 / 26.10, [#26](https://github.com/cpfriend1721994/zalos/issues/26)).
- **Group Avatars in Profiles:** mutual groups and the "Thêm vào nhóm" list show the same member photo collage as the chat list for groups without their own photo.
- **Group Calls (beta):** sound and video from other members are no longer dropped, your camera reaches the others in encrypted group calls, audio no longer makes the call think the network is losing video, and each invited person shows up once with their name instead of extra "calling" tiles. Group calls still need a check with real accounts.
- **Clear Search Button:** the search box above the chat list (and the group search in "Thêm vào nhóm") shows a ✕ while you type; it clears the search and leaves search mode in one click.
- **Snap Fails to Start:** the Snap package could not find its own Qt libraries (`libQt6QuickTemplates2.so.6`) and quit at launch.
- **Start With System in Snap:** "Khởi động cùng hệ thống" now works in the Snap package.
- **Chat List Labels and Badges:** the label background always covers the whole label text instead of being squeezed by long previews; long labels are shortened with "…" (at most 96 px) and shown as plain text, and the @ and unread badges keep their size next to long previews ([#24](https://github.com/cpfriend1721994/zalos/issues/24)).

## [1.3.3] - 2026-11-28

### Added
- **Phone-Style Layout for Narrow Windows:** Zalos fits screen tiles such as a quarter (480×1040) or an eighth (480×520) of a 1080p screen, and the minimum window size drops from 480×440 to 360×420. With one-column layout, an open chat fills the whole window (the navigation rail hides and the back arrow returns to the list), conversation info opens full window with a back arrow, and Settings opens full window in narrow or short windows.
- **Back to the Chat List in Narrow Windows:** in the one-column layout, Esc (when no dialog or menu is open), the mouse Back button and a two-finger swipe on the touchpad close the full-window conversation info, then return to the chat list.
- **Forgot Passcode:** the lock screen has a "Quên mã khóa?" button that, after confirmation, removes the passcode, signs out and deletes the messages saved on this computer.
- **Automatic Update Checks:** Settings › About replaces the "Kiểm tra cập nhật" button with "Tự động kiểm tra cập nhật" (Off, Every launch, Daily by default, Weekly) and shows when it last checked. A new version is announced once; AppImage, .deb and .rpm installs can also turn on "Tự động tải và cài bản mới". A failed check is retried later.
- **Select Several Messages:** "Chọn nhiều tin nhắn" in the message menu enters a selection mode to copy, forward or delete (for you) up to 100 messages at once.
- **Photo Albums:** sending two or more photos together posts them as one Zalo album, and incoming albums are grouped by their album id instead of by time.
- **GIF Tab:** the emoji and sticker panel has a GIF tab with trending GIFs and search, served by Zalo.
- **Important and Urgent Messages:** the bell button in the composer marks a message as Quan trọng or Khẩn cấp; marked messages, sent or received, show a coloured label.
- **Delete for Everyone in Groups:** group owners and admins can delete a member's message for everyone, after confirmation.
- **Mark as Read:** the chat list menu has "Đánh dấu đã đọc", and the filter menu has "Đánh dấu tất cả đã đọc" (with confirmation); "Đánh dấu đã đọc" in the system tray menu marks every chat as read when there are unread messages.
- **Mentions:** conversations with an unread mention show an `@` badge, and an `@` button in the chat jumps to each unread mention.
- **Undo Deleting a Conversation:** deleting a conversation hides it at once and shows "Hoàn tác" for 5 seconds before it is deleted on the server.
- **More Menus in the Chat Header and Composer:** in narrow windows, add member / create group and conversation info move into a `⋯` menu in the chat header (search too below 420 px). Below 480 px, the composer keeps sticker, image, file and voice buttons and moves screenshot, mention, contact card, poll, schedule, quick message, formatting and expand into a `⋯` menu.
- **Keyboard Shortcuts Sheet:** `Ctrl+/` or "Phím tắt" in the account menu lists every keyboard shortcut, including the ones you changed in `shortcuts-custom.json`.
- **Result List for Search in a Chat:** when searching inside a conversation, an eye button next to the up/down arrows opens the list of all matches (newest first, with sender, avatar, text and time, the current one highlighted), like the message results of the main search; clicking a match jumps to it.
- **Floating Date While Scrolling:** scrolling up through a chat shows the day of the messages at the top ("Hôm nay", "Hôm qua" or the date), which fades out shortly after you stop.

### Changed & Improved
- **Faster Chat Lists and Messages:** message merging reuses the open conversation's index, and the chat list and contact list update through one shared routine that moves rows instead of searching for them.
- **Faster Database Startup and Deletes:** the database checks each table's columns once instead of up to 15 times at startup, and deleting a conversation, message or expired messages runs in a single transaction.
- **Lighter Call Media Path:** video and audio packet protection avoids extra copies and reallocations, incoming video frames are reassembled into one pre-sized buffer, each message from the call engine is parsed once, outgoing camera frames are written without an extra copy, and oversized video frames from the call engine are skipped correctly.
- **Smoother Message List:** recycled message rows no longer replay their fade-in while you scroll fast, a row builds its context-menu data and full-time tooltip only when you right-click or hover, the "seen by" avatars are prepared only in group chats, and the big-emoji size of each message is worked out once and reused.
- **Less Work in the Background:** the call timer, GIF and sticker animations, loading spinners and the QR placeholder pause while the window is hidden or minimised, the screen-share picker previews load off the main thread, the image viewer's thumbnail strip reuses its items, recent stickers are no longer re-read from settings on every look, and shared photos and files of conversations unloaded from memory are released with them.
- **Short Windows:** below 600 px of height, conversation rows are 60 px with 40 px avatars, and the composer input grows to 4 lines instead of 8.
- **Two-Line Composer:** the message box is always at least two lines tall and grows as you type, up to 8 lines (4 in short windows).
- **Wider Bubbles in Narrow Chats:** message bubbles keep a fixed gap on the opposite side instead of a flat 70 % width, so narrow chats wrap less.
- **Video Call Split View:** "Chia đôi" stacks the two videos top and bottom when the window is taller than wide, and the self preview scales with the window.
- **Sharp Rendering at Interface Scale:** icons, avatars, badges and rounded image masks use mipmapped vector/DPR-scaled rendering; online/offline status dots draw their ring and fill as a single concentric antialiased vector image so they stay round and centered at fractional scales (90%, 125%); and `:v` is redrawn as a 3D glossy vector matching the original `:v`, rendered 1:1 at the exact physical pixel size for every inline and large size across 80%–150% scale and HiDPI displays without jagged edges or downscaling blur.
- **Proportional Emoji & `:v` Scaling:** inline Unicode emoji (`16 / 19 / 23 px`) and vector `:v` (`14 / 17 / 20 px`) are visually balanced to equal diameter across small, normal, and large message text, standalone messages of 1–3 emojis enlarge without a bubble (`44 / 36 / 32 px` emoji, `40 / 33 / 29 px` `:v`), and color emoji fallback applies consistently across the emoji picker, reactions, and Settings.
- **Settings Layout:** the download folder, avatar cache limit and avatar clean-up settings use the same card rows as the other settings, and the storage tab's downloaded files entry follows the chosen download folder.
- **Dialogs in Narrow Windows:** confirmation dialogs shrink to fit the window instead of overflowing.
- **Voice Messages:** voice messages have a seek bar, a 1× / 1.5× / 2× speed chip and show the playing position; the next voice message in the chat plays automatically.
- **Pick Up Where You Left Off:** reopening a chat during the same session returns to the message you were reading when there are no new unread messages.
- **Drag and Drop Into the Composer:** dropped files and photos go to the attachment tray for review instead of being sent at once, and dropped text is inserted into the message.
- **File Downloads:** file cards show download progress and a Downloaded state with a button to show the file in its folder; "Lưu thành…" in the message menu saves files and videos anywhere, and Settings › General can change the download folder.
- **Stable Media Sizes:** photos and videos reserve their final size from the size the sender declared, so the message list no longer jumps while thumbnails load.
- **Tray Shows Offline State:** the tray icon turns grey with an "Offline" tooltip when the connection has been lost for a few seconds, and the light/dark mode toggle was removed from the tray menu (theme mode remains in Settings › Appearance).
- **Clear Reply Quotes:** quotes of photos, videos, files, stickers, voice messages, contact cards, locations and calls show labels such as `[Hình ảnh]`, `[Video]` or `[Tập tin] name` instead of raw links, JSON or internal text; an empty quote is filled from the original message when it is loaded.
- **Server Info Fallback:** when the server info request fails, Zalos retries it once in the newer Zalo Web format (all parameters signed, maintenance and bucket fields included) before the usual retries.
- **Login Screen:** the Zalos logo sits next to the name, the QR card shows an animated placeholder while the code loads, and the app version appears under the card.
- **Welcome Screen:** the slides describe what Zalos actually does (group calls marked as beta, what syncs with your phone, drag-and-drop files, `/` for quick messages), two new slides cover privacy (anti-peeking, passcode, hidden chats) and keyboard shortcuts, and buttons open the shortcuts list, phone sync and appearance settings.
- **Account Menu:** the menu opens with your avatar, name and phone number; clicking them opens your profile.
- **Conversation Info Buttons:** the quick action buttons share the panel width and keep two-line labels aligned, so none of them runs off the edge.
- **Empty Lists:** the chat list, Contacts, Create group and Forward show an icon, a title and a hint (and a Reload button where useful) instead of a plain line of text.
- **Consistent Text Sizes:** all text follows one size scale; a few titles that used 17 px (chat header name, Settings, phone sync prompt) now use 16 px like the other dialogs.
- **Screen Readers:** icon buttons, menu items, checkboxes and conversation info buttons announce their names to screen readers such as Orca.
- **Consistent Text Fields:** search and text boxes in Contacts, Profile, the info panel, Kiki and the schedule dialog use the same Zalos field style in light and dark mode.
- **README and Website:** install instructions no longer list Flatpak (Zalos is not on Flathub yet), the download commands always fetch the latest release for your machine's architecture, package sizes are updated (about 21 MB for .deb/.rpm, 26 MB for the AppImage), the Snap notes say OpenH264 is bundled, and the feature lists no longer claim end-to-end encryption.
- **Message Actions Match Each Message Type:** reactions, reply, forward, copy, pin and selection only appear where Zalo supports them. Calls, polls, greeting cards, bank transfer cards, Zalo notices and system lines no longer show a reaction button, hover actions or a right-click menu; stickers, voice messages and contact cards can be replied to but not reacted to or forwarded (forwarding sent only a plain-text copy); locations can be replied to and forwarded. Unsent messages no longer offer forward. When forwarding a selection, messages that can't be forwarded are skipped with a notice.
- **Scroll Bars Everywhere:** every scrolling list or panel has a scroll bar on its right edge that you can drag, like the message list: the chat list, search results, Contacts, Cloud, the Settings tab list, labels, reactions and "seen by" lists, the sticker and GIF panels, Business tools, the call device picker and others.
- **Search Results in Tabs:** the main search shows three tabs above the results, Trò chuyện, Liên hệ & nhóm and Tin nhắn, each with its count. Clicking a tab shows only that list; the tab opens on the first list that has results.
- **Same Highlight When Opening a Found Message:** opening a message from the main search now shows it like search inside a chat (centred with a blue outline, kept while the search results are open), and every jump to a message (search results, the arrows, quotes, pins, reactions) blinks the message once instead of keeping it highlighted for almost two seconds.

### Fixed
- **Sync Status No Longer Flickers:** while messages from the phone are being imported, the sync status keeps showing the import instead of switching back and forth with the receiving step several times a second.
- **Phone Sync v2 End to End:** phone history over the realtime socket imports the whole history: 64-bit message ids decode correctly, messages without a global id are imported once with a stable id (and hide reactions, recall and reply), sessions are released one at a time so the phone finishes, conversation ids are decrypted for users and groups, and later syncs fetch only new messages from per-conversation checkpoints. A sync that the phone stops answering ends as a partial success you can continue (thanks @nguyenphivn, #21).
- **Server Privacy Settings Sync:** Settings › Privacy reads and saves your account settings through the current settings service, and the green online dot on your own avatar follows "Show online status" (thanks @duynguyenvp, #22).
- **Cancelled Screenshot Sent Anyway:** cancelling the system screenshot dialog no longer captures and sends the whole screen.
- **Settings Split Across Two Files:** all settings now live in one file; existing values from the old file are moved over once on first start (so the sound language and other preferences are read correctly).
- **Sign-Out Leftovers:** signing out clears the state added in this release (scroll anchors, download progress, GIF results, pending attachments, urgency and mention markers) and the phone sync state is fully reset on failure.
- **Screenshot Temporary Files:** leftover screenshot files are removed with the other temporary files.
- **Sticker Search:** each sticker search now finishes once and releases its resources.
- **Avatar Loading Race:** cancelling an avatar load can no longer let a late decode report the image twice.
- **Phone Sync Cleanup:** an unreachable message-batch branch in phone history sync was removed.
- **Late Replies After Sign-Out:** group details, shared media, pinned messages and labels that arrive after you sign out or switch accounts are ignored instead of being written into the next session.
- **Recalled Messages in Notifications:** the desktop notification of a message that is recalled is closed.
- **Dock Badge and Notification Grouping in Flatpak and AppImage:** the unread badge and notifications use the app's actual desktop file name.
- **Start With the System in Flatpak:** the option uses the system background permission and reports when it isn't granted instead of showing "on" without effect.
- **Anti-Peeking in the Chat List:** with anti-peeking on, message previews in the chat list are hidden until you hover a conversation.
- **Muted Chats Still Notifying:** mute settings sent with prefixed ids (`group_…`, `g…`, `u…`), other id fields, numbers as text or millisecond start times are read correctly, and an error or unreadable mute reply no longer unmutes every chat.
- **App Lock Skipped After Sleep:** with auto-lock on, Zalos locks when the computer goes to sleep, since the idle timer does not count suspended time.
- **App Lock During Calls:** the idle auto-lock waits until an active call ends.
- **Passcode Attempts Reset on Restart:** failed attempts and the waiting time are kept across restarts.
- **Esc and Shortcuts With Dialogs Open:** Esc closes Settings, group, label, poll, forward and business dialogs again, and app shortcuts no longer act behind an open dialog (a regression in 1.3.2).
- **Distorted Default Emoji:** the default quick emoji buttons in Settings › Chat render without the distortion of native text rendering, and each emoji sits centred in its circle.
- **32-bit ARM Build:** bundled libopus intrinsics are disabled on 32-bit ARM so the call audio engine builds there.
- **Phone History Import:** contact lookups during phone sync go one batch at a time like Zalo PC, so group messages no longer get the wrong sender, and the expiring-message check uses its index instead of scanning every message (#19, #20, thanks @nguyenphivn).
- **Zalos Name Everywhere:** the startup screen says "Zalos" instead of "Zalo", the welcome screen greets you to Zalos instead of "Zalo PC", Settings › About describes Zalos as an unofficial Zalo client, and the tray shows "Người dùng Zalo" for a caller without a name.

### Security
- **Message Links Never Reach Local Files:** links, photos and files received from other people can no longer point at files on your computer. Before this fix, a crafted message could make Zalos upload a local file (including the saved sign-in session) when you forwarded it, or copy and open a local program when you clicked it. Your own messages keep working as before.
- **Safer Link Opening:** message links, link cards, locations and pins open only web, mail and phone links. Other link types (network shares, app handlers) are refused.
- **Sign-In Cookies Over HTTPS Only:** Zalo session cookies are sent only over encrypted connections; plain `http://` Zalo addresses are upgraded to HTTPS first, and redirects to unencrypted addresses are stopped.
- **Call Video Hardening:** oversized video frames from the other side of a call are dropped instead of being able to corrupt memory in Zalos, camera size requests are capped at 1920 px, and group calls track at most 64 video streams.
- **Private Call Connection Keys:** the keys that connect Zalos to its call engine no longer appear in the process list visible to other users of the same computer, and each connection slot accepts only one client.
- **Update Verification Required:** in-app updates refuse to install when the release has no checksum file, and packages are downloaded into a private folder instead of Downloads before installation.

## [1.3.2] - 2026-11-26

### Added
- **Chat Settings & Default Quick Emoji:** Added a dedicated Settings › Chat Settings section holding chat background options and a configurable default quick emoji (default: Like `👍`), updating both the composer quick-send button and the hover quick-react button under each message.
- **System Tray Notifications Toggle & Settings Shortcut:** Added `Notifications` (toggle) and `Settings` entries to the system tray menu.
- **Interface Scale:** Added `80%`, `90%`, `100%`, `125%`, and `150%` UI scale options under Settings › Appearance (with restart banner and clean isolation from launched external browsers/file dialogs).
- **Multi-Monitor & Wayland Portal Screen Sharing:** sharing your screen in a 1-1 video call now starts immediately when only one monitor is connected; with multiple monitors on X11 (or `grim` fallback), a screen picker shows previews, monitor names, resolutions, and an "All monitors" stitched option. On Wayland, Zalos uses the system ScreenCast portal and loads `libpipewire-0.3.so.0` at runtime (falling back to helper tools when unavailable, with no new hard dependency).

### Changed & Improved
- **Bundled libopus 1.6.1 for Calls:** the call audio engine (`zalos-call-audio`) now links its own libopus 1.6.1 instead of loading the system copy or a private fallback, so voice calls use the same codec build on every install. `zalos --check-deps` reports `libopus 1.6.1`. Packagers who need the distribution's libopus can configure with `-DZALOS_SYSTEM_OPUS=ON`.
- **No Separate libopus Package:** `.deb`, `.rpm`, AppImage, Snap and Nix builds no longer recommend, bundle or require a libopus package.
- **Zstandard Linked at Build Time:** Sync v2 phone history decompression links `libzstd` when Zalos is built instead of loading it at runtime, removing the runtime fallback path.
- **Single SQLite Copy:** the local database uses the SQLite built into Qt's `QSQLITE` driver, upgraded to SQLite 3.54.1 (with FTS5). This includes the WAL-reset corruption fix (3.51.3+) that the previous 3.49.1 driver lacked. Packages no longer ship or depend on a system `libsqlite3`.
- **Polls in Chat:** pick an option directly on the poll card and press "Bình chọn" there, without opening details. The vote dialog's confirm button is also "Bình chọn". An empty vote is no longer sent; Zalos asks you to choose an option first.
- **Less Debug Logging:** debug log files written during poll and call troubleshooting are removed. Phone history sync traces stay in `logs/errors.log` and `mobile-sync.log`.
- **Sync v2 Decoding:** zstd batches are always decoded by the streaming decoder, so batches with several frames of declared size no longer fail.
- **Tray Status Updates Live:** the system tray availability follows the tray host as it appears or disappears, and the window no longer waits on the tray host while it is checked.
- **Toast Above Call Bar:** notifications no longer cover the call control bar while the call overlay is expanded.
- **Group Link Retry:** when the group link cannot be loaded, the manage panel shows an error with a retry button instead of "link disabled".
- **Confirmed Changes Only:** profile, friend, group name and forward actions report success only after the server confirms them; while offline they are refused with a message.
- **Storage Tab Loads in Background:** the storage tab shows a loading state and fills in usage when it is ready.
- **Faster Startup With Older Cache:** cached chats parsed by an older version are migrated in small steps, so startup no longer freezes.

### Fixed
- **Poll Votes Not Recorded:** choosing an option and pressing "Bình chọn" now sends the selected option; options are read by id even when the server uses another field name; a reused poll card no longer keeps selections from another poll.
- **Poll Vote Button Stays Locked:** after you vote, the "Bình chọn" / "Đổi lựa chọn" button in the poll card and in the poll dialog stays disabled until your selection differs from your saved vote, including after returning to the chat. Changing a selection works again in both places.
- **Older Messages Stuck Loading:** a stale history reply no longer leaves the loading flag set, so older messages can load again.
- **Unread Counts Reset:** unread counts of conversations whose messages are not loaded are kept on read-point sync.
- **Messages Marked Seen While Hidden:** messages arriving while the window is hidden in the tray are counted as unread; seen is sent once the window is visible again.
- **Group Read-Only After Re-add:** a group locked after you were removed becomes writable again when you are added back.
- **Duplicate Messages on Timeout:** send requests are not re-sent after a timeout that may have reached the server; connection-level failures still retry.
- **Session Lost on Proxy Errors:** a proxy or captive-portal error during session restore no longer deletes the saved session.
- **Auto Gain Stuck in Calls:** the microphone auto-gain no longer stays blocked after the first quiet window.
- **Grouped Messages After Polls:** a message after a poll, system notice or e-card shows its avatar and name again.
- **Text Formatting After Restart:** bold, italic, colour and size on plain messages come back after restarting the app.
- **Empty Chat Shown While Loading:** the "no messages" placeholder no longer appears while history loads, and its text is translated.
- **Video File Download Button:** the download button on a video file card downloads the file instead of opening the viewer.
- **Group Confirm Labels:** disband, transfer, block, leave and remove confirmations use specific button labels.
- **Sent Friend Requests:** a failed refresh keeps the existing list.
- **Malformed Packets:** a failed HMAC computation is rejected instead of reading past the buffer; the camera stop path no longer races with its encode thread.
- **Call Bridge Bounds:** an out-of-range UI frame size from the call engine is rejected instead of stalling the parser.
- **Photo Grouping Refresh:** when a message text changes, the neighbouring photos and stickers in the open chat regroup right away.
- **Search After Chat Rename:** renaming a chat re-applies the active search and stranger filter, so the list matches the new name.
- **Headset Plugged In During Calls:** plugging in or removing a microphone or speaker during a call refreshes the device list without reopening the device menu.
- **Group Input Lock After Role Change:** the message box lock of a group updates when admin or deputy rights change in group settings.
- **Storage Cleanup Off the UI Thread:** changing the avatar limit or max age runs cleanup in the background.
- **Notification Sounds:** starting a new sound waits for the previous player to exit; the "Yours" folder label follows the app language.
- **Image Decoding Limit:** the image allocation limit is set once at startup instead of from worker threads.
- **Phone History Worker Safety:** the sync worker hands results to the app thread without holding a raw pointer across threads.
- **Faster Phone History Import:** message lookups by client message id now use their SQLite partial indexes (the query repeats `cli_msg_id <> ''`), so saving each synced message no longer scans the whole conversation and large phone history imports no longer slow down quadratically (#13, thanks @nguyenphivn).
- **Phone History Sync from iOS:** Sync v2 batches compressed as zstd frames without a content size (sent by iOS) are now decompressed with a bounded streaming decoder (64 MiB cap, concatenated frames supported, truncated or trailing data rejected) instead of failing (#15 & #16, thanks @nguyenphivn).
- **Quick Message Form:** the keyword and text fields clear after saving or cancelling, and fill with the right entry when you edit another one.
- **Unfriended Users Removed:** a user removed from friends stays out of the friend list after restart.
- **Read Sync Not Starved:** read-point sync runs during a steady stream of incoming messages instead of waiting for a quiet moment.
- **Composer Lock After Deputy Change:** the "only admins can send" state updates at once when you are made or removed as deputy admin of an open group.
- **Alias Change in Group Chat:** changing a friend's alias updates sender names in an open group chat at once.
- **Pinned Poll Edits:** the poll card in a chat refreshes when a pinned poll is edited.
- **Stranger Name Retry:** a stranger's name lookup that failed is retried the next time the chat is opened.
- **Blocked List Over 100:** the blocked list loads every page, not only the first 100 entries.
- **Reminders Stable:** reminders no longer reload when an unrelated conversation changes.
- **Voice Note Re-record:** recording again right after a voice note no longer loses the first clip.
- **Mic Recovers After Unplug:** the call microphone recovers after being unplugged and plugged back in, without ending the call.
- **Call Packets From Unknown Sources:** relay and peer-to-peer call packets from unexpected sources are ignored, and replayed packets are dropped.
- **Smoother Call Volume:** the call volume slider applies changes without lag or out-of-order values.
- **Screen Share Unavailable:** when the screen cannot be captured, screen share shows "unavailable" instead of sharing the Zalos window.
- **Offline Store Warnings:** closing the offline store no longer logs duplicate connection warnings.
- **Album Spacing:** spacing between items in long media albums is consistent.
- **Screenshot Keeps Maximized / Fullscreen Window:** capturing a screenshot with the Zalos window visible no longer shrinks a maximized or fullscreen window back to the default size; restoring from minimized and hiding via shortcut also preserve the window state.
- **Video Calls & Video Playback Without Hardware Acceleration:** local camera preview, remote call video, screen-share preview, and in-app video playback now render via a native software video surface when hardware acceleration is off instead of showing a blank screen.

## [1.3.1] - 2026-11-25

### Added
- **Group Polls in Phone History:** group polls from the phone history sync are imported into the chat timeline.
- **Middle-Click Autoscroll:** press the middle mouse button over a list (chat, conversation list, contacts, settings) to scroll: hold and drag (farther = faster) or click once to scroll until the next click, `Esc` or a wheel scroll.

### Changed & Improved
- **Faster Scrolling:** mouse wheel notches move about 1.7× further (at least 5 lines), and touchpad scrolling is scaled to match.
- **Linked Devices in About:** Settings › About refreshes the linked device list every time the tab opens, and the section is labelled "Linked devices".

### Fixed
- **Text Messages Missing After Phone Sync:** text messages from phone history were skipped during sync; they are now imported.
- **Recalled Messages After Phone Sync:** messages recalled on the phone are now shown as recalled instead of as normal messages.
- **Expired Photo and Video Placeholders:** when several photos or videos have expired next to each other, each placeholder shows its icon above the text again, and the play button no longer covers "Video expired".
- **Hover Actions on Expired Media:** the reply, forward and more toolbar appears when hovering expired photos and videos, including grouped photos.
- **Reactions Reappearing After Removal:** a removed reaction no longer comes back when the same older reaction events arrive again during the session.
- **Late Call Reply Attaching to a New Call:** a delayed call-setup reply from a cancelled call is ignored when it carries a different call ID.
- **App Restart Duplicate Instance & Status Bar Icon:** Restarting Zalos (such as when toggling hardware acceleration in Settings) now forces a clean exit instead of hiding the old instance to the system tray, and unregisters the outgoing tray SNI D-Bus service before launching the replacement process so two app instances and duplicate status bar icons no longer appear.

## [1.3.0] - 2026-11-24

### Added
- **Full zBusiness Tools Integration:** Added Zalo server REST endpoints in `ZaloSession` (`/api/social/friend/get-bizacc`, `/api/prodcatalog/catalog/{list,create,update,delete,register}`, `/api/prodcatalog/product/{list,create,update,mdelete}`, `/api/autoreply/{list,create,update,delete}`) and wired `BusinessToolsModal` to display live business profile details (category, address, contact info, public catalog link), manage product catalogs & items (create, edit, delete, share to chat), and manage auto-reply rules (create, toggle enable/disable, edit scope/content, delete).
- **Location Map Previews Like Zalo PC:** Upgraded shared location messages (`chat.location.new`) with an interactive 156 px map preview card showing server thumbnails or zoom-15 OpenStreetMap tiles (with local disk/RAM caching and OSM `User-Agent`), topped with a centered Zalo-style sender avatar pin and click-to-open Google Maps link.
- **SQLite Label Cache:** Persists label definitions (`labels_cache`) in `ZaloOfflineStore` meta storage so navigation-rail folders and conversation label badges appear immediately at startup before the live refresh completes.

- **Reaction Notifications & Unseen Reaction Button:** when someone reacts to your message you now get a desktop notification ("… đã bày tỏ cảm xúc …", can be turned off in Settings › Notifications), and the chat shows a reaction button above "jump to latest" that takes you through each message with unseen reactions, oldest first; seen state syncs to Zalo on a best-effort basis.

### Fixed
- **Interface Font:** when the desktop font is not installed (e.g. KDE set to "Ubuntu" without the font), Zalos no longer picks its emoji font as the UI font. It now uses the desktop font only if it is installed and supports Vietnamese, otherwise Noto Sans (system copy, or a bundled OFL copy), and repairs previously cached wrong choices.
- **Links Open in the Browser:** links are opened with a clean environment so the browser or `kde-open` no longer crashes on the bundled Qt libraries; when no default browser exists, the link is copied and a notice explains it. Bare links such as `vt.tiktok.com/…` or `fb.watch/…`, links in shared link cards, system notices, pinned messages, profiles, polls, reminders, zBusiness texts, friend requests and Kiki are now clickable, and styled links are no longer cut in half.
- **zBusiness Product Catalogs (error 113):** catalogs are loaded 20 per page like Zalo PC instead of one oversized request.
- **Link Safety Check No Longer Blocks Opening:** a slow link safety check delays opening by at most 2.5 seconds instead of holding the link until the request times out.
- **Emoji Rendering & Bundled CBDT Fallback:** Removed `QtRendering` overrides in `ChatMessageRow` to use `NativeTextRendering` on bundled Qt 6.8.3 LTS, and bundled a compact ASCII-stripped `26px` CBDT color emoji fallback (`ZalosEmoji-CBDT.ttf`, `3.0 MiB`) registered via `QFont::insertSubstitution` so color emojis render reliably even on distros shipping vector-only `Noto-COLRv1.ttf`.
- **Call Hangup Completion, Outgoing Call Messages & Clean Engine Shutdown:** Fixed `ZrtcMedia::stop()` timer use-after-free crash (`QPointer<QTimer>` + `stopTimer()`), flushed `IpcLink::emitFrame()`/`ElectronCallUi::close()` immediately, and added `CallBridge` HTTP fallback for `/api/voicecall/endcall` & `cancel` so ending a call never leaves the remote peer stuck on "unstable connection". Fixed missing outgoing call history bubbles (`CallBridge::callFinished` now passes `isVideo` and emits a fallback on watchdog/exit; `ZaloClient::callFinished` syncs the latest server page via `requestOldMessages(isGroup, {})` instead of `loadOlderMessages()`; `MessageModel::mergeMessages` replaces nearby `local-call-*` placeholders in-place; `ZaloClient::toMessageItem` handles `recommened.calling` and `recommened.receivecall`). Fixed `zalos-call` `SIGTERM` pipe deadlock (`pipe2(O_NONBLOCK | O_CLOEXEC)`), added Linux `PR_SET_PDEATHSIG` to `zalos-call` and `zalos-call-audio`, made `ZrtcMedia::~ZrtcMedia()` reap `zalos-call-audio` synchronously (`stopAudio(true)`), and made `CallBridge::shutdown()` wait after `kill()` so child call processes exit cleanly. Also fixed call hangup/remote end-call gating (`CallBridge::handleVoipControl` applies the 60 s `ts` staleness guard only to incoming requests and arms a `1500 ms` hangup watchdog; `EngineCore` handles null `"0"` `callId`, `"endcall"`, and idle `hangup`; `ZaloSession::handleControls` parses stringified `content`) and ensured desktop/sound notifications for subsequent messages resume immediately once a call leaves ringing phases.
- **In-App Playback for Uploaded MP4 Videos & Image Viewer Polish:** Enabled LGPL `h264`/`mp3float` decoders in bundled slim FFmpeg 7.1.5, added authenticated local video caching (`ZaloClient::prepareVideoPlayback`) so `ImageViewer` plays remote MP4/MOV/WebM/MKV video uploads in-app (including `share.file` video cards with separate Play and Download actions), and fixed `ImageViewer` annotation toolbar layout, pointer isolation, and annotated image saving.
- **Wide Panoramic Image Sizing:** `ChatMessageRow` now lets wide photos expand up to the active bubble width (max `560px`, down to `48px` minimum height, `PreserveAspectFit`, `640×1280` decode target) instead of clipping horizontally at `360px`.
- **Desktop System Theme & Font Synchronization:** Fixed `ThemeManager` dark-mode black `QPalette::PlaceholderText` making input placeholders and unselected radio/checkbox borders unreadable, fixed System Light white-on-white chat/input contrast, added KDE `kdeglobals` palette/font priority over GTK portal overrides (installed fonts only), and bound `ApplicationWindow.font.family` so tooltips inherit the active font cleanly.
- **Navigation Rail Labels & Functional Fixes:** Removed `scale` distortion on `LabelFolder` hover, normalized Vietnamese/emoji initials (`NFC` + `Array.from`), improved light-mode label text contrast, fixed group "Seen" avatars/labels, emoji search reactivity, Kiki "Insert to chat" draft insertion, `ImageViewer` photo↔video ordering and annotation undo, rename group target locking, Forward modal list filtering, double-click poll creation, modal `Esc` handling & lock-screen overlay cleanup, and `effectsAvailable` guards.
- **Responsive Narrow Windows (480×440+):** Sidebar flexibly shrinks to `260–368px` (compact mode below `720px`), popups stay within margins with scrolling containers, horizontal button rows wrap cleanly, and network-sourced strings render as `Text.PlainText`.

### Changed & Improved
- **Native File Dialogs & Smaller Packages:** choosing photos, files, avatars, backgrounds and save locations now opens your desktop's own file dialog through the XDG portal (with `zenity`/`kdialog` fallback and an honest notice when none is available) instead of Qt Quick Dialogs, and the bundled SQLite driver uses the system SQLite instead of carrying its own copy — about 4 MB smaller per package (AppImage 30.6 MB → 26.9 MB).
- **Faster Releases:** each architecture is compiled once on Ubuntu 24.04; the `.deb`, AppImage and `.rpm` are all packaged from that build (RPM file names are unchanged), and the Fedora base image is no longer built in CI.
- **Native D-Bus Tray & Dropped `Qt6::Widgets`:** Replaced `QSystemTrayIcon`/`QMenu`/`QApplication` with direct D-Bus `org.kde.StatusNotifierItem` (`/StatusNotifierItem`), `com.canonical.dbusmenu` (`/MenuBar`), `org.freedesktop.Notifications`, and `QGuiApplication` (plus dynamic `ZalosEmoji-CBDT.ttf` 26 px compaction), eliminating `libQt6Widgets` (~2.9 MB compressed savings across all bundles) and shrinking packages to ~22 MB (`.deb`/`.rpm`) and ~27 MB (`AppImage`).
- **Universal Bundled Qt 6.8.3 LTS + QML AOT Across All Packages:** Migrated Fedora 43, Ubuntu 24.04, `.deb` (~22 MB), `.rpm` (~22 MB), `AppImage` (~27 MB), Flatpak, Snap, and Nix builds to Qt 6.8.3 LTS with `-DZALOS_QML_AOT=ON` (~90%+ C++ compiled bindings), `-Os` Release codegen, `xz -9` compression, slim FFmpeg 7.1.5 LGPL media playback (H.264/AAC/MP3), bundled CBDT color emoji fallback, dynamic host-ICU forwarding, and zero system-Qt dependency across distros via shared `packaging/common/bundle-qt6.sh`.
- **Reliability & Responsiveness Hardening:** Buffered up to 32 pre-auth outbound WebSocket frames until `1/1` handshake completes, moved `QMediaDevices` audio/camera enumeration off the GUI thread (`CallBridge::refreshDevicesAsync`), launched non-sandboxed local files asynchronously via detached `xdg-open` (`Fs::FileUtils::openLocalPath`), scoped Sync v2 identity keys per account, bounded concurrent sticker detail lookups (≤ 4), hardened `AvatarImageProvider::decodeScaled` against corrupt image headers, fixed the heap delta measurement scope in `testComprehensiveMemoryLifecycle`, preserved URLs when forwarding rich-link messages, and added the `cpp_invariants` CTest gate.
- **Architecture & Runtime Polish:** Split `zalo_client.cpp` into focused `zalo_client_{messages,profile,social}.cpp` units with expanded PCH (and `zcall_core` PCH), optimized `imageToI420Into` in 2×2 blocks, interned SQLite message metadata strings, eliminated duplicate `Screen.devicePixelRatio` multiplications on icons/avatars/media, capped `MediaRunRole` grouping at 16 items, virtualized member/voter lists with `ListView`, and moved clipboard PNG encoding and system-sound discovery off the GUI thread.

## [1.2.10] - 2026-11-23

### Fixed
- **Stuck on "Connecting to server…" (WebSocket error 501):** on Qt 6.4 (the AppImage's bundled Qt, the Ubuntu 24.04 `.deb` and the Snap) the realtime connection was opened without a `/` path, so Zalo's server answered HTTP 501 and messages never arrived in real time. The path is now always set (#6, #8).
- **Crash with Fractional Scaling on Wayland:** rounded avatars and images no longer crash when the window moves between screens with different scale factors (#7, thanks @QinZinn).
- **AppImage Falling Back to the Bundled Qt for No Reason:** a normal exit (`--version`, `--help`, `--check-deps`, or opening Zalos while it is already running) no longer counts as a failed start, so the next launch no longer shows "system Qt … failed to start last time" and keeps using the system Qt.
- **Chat Jumping Back to the Bottom:** scrolling up while photos are loading or new messages arrive no longer pulls the chat back to the latest message.
- **One-Way or Dropped Audio After Long Ringing or Network Switch:** while a 1-1 call is ringing, Zalos now pings every candidate relay server so the server does not drop the session before the other side answers. During a call, changing Wi-Fi/VPN or losing P2P audio now switches cleanly back to the relay server (`ChangeAddress` / `P2P stop` / 25-packet relay streak / 2 s audio stall recovery), handles SRTP rollover/reset across multiple ROC candidates, deduplicates dual P2P + relay packets, and resets the audio jitter buffer on large sequence jumps.
- **Poll Loading & Quote Replies:** `group_poll` requests now fall back to the `group` service host when `zpw_service_map_v3` omits `group_poll`, and `sendQuote` normalizes missing/`"0"` `qmsgOwner` and `qmsgCliId` fields so quoted replies are not rejected.
- **Missing Images After Viewing Messages on Phone:** opening a group (or 1-1 chat) after reading a photo + text sequence on mobile no longer shows only the latest text message; Zalos now unwraps nested/stringified `chat.photo` payloads and alternate URL keys, falls back to `tt-group-cm.api.zaloapp.com` for `group_cloud_message`, chains `/api/cm/getrecentv2` into cold-storage `/api/cm/getoldv2`, syncs recent history after startup login/reconnect and with partial local caches, and upgrades previously misparsed offline photo cache rows (`kCacheParseVersion = 6`).

### Changed & Improved
- **English by Default:** a new install starts in English until a language is chosen, and the language picked on the sign-in screen is now saved.
- **AppImage Uses the System Qt Only From 6.4 to 6.12:** older or newer system Qt versions, which Zalos is not tested against, run on the bundled Qt instead.
- **Auto / Manual Microphone Gain Toggle in Calls:** the in-call device menu now shows an **Auto / Manual** pill next to the microphone volume slider (`CMD_IN_AUTO_GAIN`); dragging the slider locks manual volume, and clicking the pill re-enables automatic clipping protection.
- **Richer Phone History Sync v2 (Beta):** Sync v2 now supports two-phase conversation discovery (`ConversationChunk` followed by batched `message` queries of up to 30 conversations with fresh ephemeral keys), wakes an idle phone with command `592` when `transfer_status` reports `status 2`, and imports quoted replies, `@mentions` (including `@All`), and message TTLs from `MetaSchema`.
- **Sidebar, Message Lookup & Resource Optimizations:** `ConversationModel` pre-computes folded names and handles multi-row reorders incrementally without resetting the sidebar list; `MessageModel` adds `O(1)` active-thread row indexing and targeted poll updates; `ImageViewer` releases its video player immediately when switching back to photos; `AvatarImageProvider` and `MobileHistorySync` eliminate redundant buffer copies while bounding Sync v2 batch/log growth; and active calls throttle interface-change polling to reduce background syscalls.

## [1.2.9] - 2026-11-20

### Added
- **Polls Like Zalo PC:** every poll event (created, voted, option added, closed, shared) now appears in the chat as an info line with the actor ("A member" for anonymous polls) and a "View" link, and the poll card sits under the latest event only. The card shows the poll settings, voter count, the top options with percentage bars, your choice and voter avatars.
- **Poll Vote Dialog:** clicking a poll opens a full dialog to vote with single or multiple choices, change or remove your vote, add options (and vote for them), see who voted for each option, close the poll (creator and group admins, with confirmation) and share it to the group.
- **Full Poll Creation Settings:** pin to top, multiple choices, members can add options, hide results until voted, hide voters and a voting deadline, with Zalo's limits (question up to 200 characters, options up to 120, 2–30 options, no duplicates). The dialog only closes once the server accepts the poll.
- **Pinned Polls:** polls pinned in a group are now recognised and can be opened from the pinned item.

### Fixed
- **Read-on-Phone Sync:** chats read on the phone or another device no longer stay unread. Read points are kept per conversation, only move forward and survive restarts, so they apply even when they arrive before or with the messages they cover (typical after a network drop or at startup) and for groups that haven't loaded yet. Zalos also fetches the latest read points of unread chats (`get-last-seen`, like Zalo PC) after reconnecting, when the window is shown and every 15 minutes, and reads them from every payload shape (`clearUnreads`, `clearUnreadInfo`, `statusMap`) and from group seen events.
- **Phone History Sync Failing Right After Confirmation:** a `transfer_error` with status 2 means the phone app went to the background, not that the sync failed; Zalos now asks you to keep Zalo open on the phone and keeps waiting instead of failing with code -1.
- **Poll Voting:** votes now send your whole selection, so multiple-choice polls no longer replace your earlier choice and votes can be removed; adding an option no longer casts a second vote on single-choice polls; voting on a locked poll shows a clear message; no more placeholder poll card with a fake id after creating a poll.
- **Image/Video Viewer Memory:** closing the viewer releases the video decoder and returns freed memory to the system, and full-size photos are no longer kept in the image cache.
- **QML Warnings on Startup:** fixed "Window.window only supports types derived from Item" in the welcome carousel, sidebar clock, typing indicator and voice-recording dot, so these timers and animations really pause while the window is hidden.

### Changed & Improved
- **Fewer Required System Packages:** `.deb`/`.rpm` now only require Qt and core libraries; libopus, PulseAudio and OpenH264 became recommendations, and every format ships a private libopus copy that is used only when the system has none. The `.deb` now recommends the GStreamer plugins needed to play voice messages and videos. Browser sign-in reads the browser key over D-Bus (Secret Service/KWallet) instead of needing `secret-tool`/`kwallet-query`.
- **No Crash Without Media Codecs:** on systems without Qt Multimedia's GStreamer/FFmpeg backend (e.g. the AppImage on a minimal distro) Zalos no longer aborts: notification sounds use the system player, voice/video playback and recording explain what is missing, and calls continue audio-only.
- **AppImage Picks Its Qt More Safely:** the system Qt is used only when it has every needed plugin (platform, multimedia, SVG, SQLite, TLS); if it crashes at startup, the next launch switches to the bundled Qt automatically and retries after a system Qt update.
- **Dependency Report:** `zalos --check-deps` (or `./Zalos-*.AppImage --check-deps`) lists which Qt, codecs, OpenH264 and audio libraries are found, to help with bug reports.
- **Software Rendering by Default:** hardware acceleration (GPU) is now off by default, and existing installs are switched to software once; it can be turned back on in Settings › General.
- **Automatic Software Fallback:** if a hardware renderer (Vulkan, OpenGL or the Qt default) crashes before its first frame or reports a scene graph error, Zalos turns acceleration off, restarts on the software renderer and explains why in Settings; after a Vulkan failure, re-enabling tries OpenGL. Settings › About now shows the renderer actually in use.

## [1.2.8] - 2026-11-19

### Fixed
- **Call Hangup Ending Remote Calls:** fixed `ElectronCallUi` leaving `m_reject` armed after `accept`, which caused post-accept `hangup` actions to invoke `reject` instead of `uiHangup()` and leave the remote peer ringing/connected; also clears callbacks when transitioning past `incoming`, sends UDP `EndCall` when cancelling pre-answer outgoing calls (`ZrtcMedia::stop`), handles `CallBridge::hangup()` cleanly before `m_uiSocket` connects, flushes `sendUi()`, guards >4 MiB video frames, and omits `undefined` keys instead of serializing `null` on group end/cancel (`12437`/`12438`).
- **Group Sidebar Sender Prefix & Notifications:** fixed group chat sidebar previews (plus desktop notifications, birthday ecards, offline `sharedMedia`, and SQLite startup backfill) omitting sender names when `ZaloClient::toMessageItem()` omits cached sender strings; adds incremental `ConversationModel::setSenderPrefix()` updates when unknown members or aliases finish resolving.
- **Image Click Preview:** fixed clicking photos in chat and the Info Panel failing to open `ImageViewer` (`openViewerRequested(msgId)` delegation, `MediaSource.toSource()`, and `sharedMedia` fallback).

### Changed & Improved
- **Performance, Media & Engine Hardening:** batched SQLite writes (`fetchFriends`, `applyGroupInfo`, `handleIncomingMessages`, deduped `handleReactions`), version-cached group sync (`m_groupVersions`), debounced contact/friend refreshes, cached `groupMembers` lookups, incremental model updates, paused hidden QML animations/timers, off-thread >32 KiB API decrypt/parse, single WebSocket reconnect timer, incremental upload MD5, streaming `MobileHistorySync` chunks, 64 MiB `fetchBytes` cap, static `.webp` detection, shared `ZConfirmDialog.qml` (removing `IncomingCallPopup.qml`), verified P2P candidate promotion, `thread_local` SRTP HMAC reuse, TWCC fixes, binary H.264 IPC framing, off-thread camera encoding (`YUV420P`/`NV12`/`YUYV`/`UYVY` fast paths), single-session PulseAudio probe, and `std::nth_element` jitter compaction.
- **Documentation & Packaging Cleanup:** aligned project descriptions, updated READMEs, website, RPM/AppStream metadata, and hardened packaging/CI scripts.

## [1.2.7] - 2026-11-18

### Added & Improved
- **Phone History Sync v2 Fallback (Beta):** implemented clean-room OpenSSL 3 metadata & message decryption (`openMetadata`, `openMessage`, `generateKeyPair`, `calculateAgreement`), Protobuf partition/message parsing (`parseSyncV2Chunk`), `cmd 590`/`591` WebSocket transport, persisted `ik` + fresh `ek` per session, and automatic V1→V2 fallback when V1 rejects with code `211` or times out after `transfer_sync2` (never mixing V1 and V2 in the same session). Added `ZALOS_FORCE_SYNC_V2=1` / `--force-sync-v2` debug flag for direct V2 testing.
- **Flexible `libzstd` Support:** links system `libzstd` at build time when available (`ZALOS_HAVE_SYSTEM_ZSTD`) and falls back to runtime `QLibrary("zstd")` loading otherwise.
- **Qt 6.4 & Threading Fixes:** fixed `Overlay.overlay` (`QtQuick.Templates as T`) and typing-dots `index` references in `LoginView.qml`, `ChatArea.qml`, `AppLinkPopup.qml`, and `HiddenPinPopup.qml` for older Qt 6.4 AppImage runtimes, and fixed `AvatarImageProvider` creating `QNetworkAccessManager` off the main thread.
- **Docs, Website & Packaging CI Sync:** updated Settings, Sync prompt, READMEs, and `docs/index.html` with beta sync wording, separate APT/DNF repo and `.deb`/`.rpm` instructions, Snap, Flatpak (Testing), and concise per-package call notes; synced Snapcraft version from `CMakeLists.txt` (`override-pull`), added Flathub `x-checker-data`, and added `publish-snap` / `sync-flatpak` CI jobs.
- **1-1 Screen Sharing, Floating PiP & Call Tray Controls:** added in-call screen sharing for both X11/Xorg and Wayland (`xdg-desktop-portal` ScreenCast + `QScreen::grabWindow` fallback, aspect-preserving OpenH264 encoding), a draggable floating PiP minimize mode to keep chatting during calls, window-hide-to-tray during active calls with a live call badge/tooltip and tray menu actions (Mute, Speaker, Camera, Screen Share, Hang Up, plus safe minimize+PiP fallback on tray-less desktops), in-call Mic/Speaker/Camera device picker, Mic volume slider (`0–100%`) with live VU meter, 50/50 split layout, adaptive 720p capture, repeat-frame on camera stall, and call-end tone.
- **Animated GIF Playback & Messaging Polish:** fixed animated GIFs freezing under GPU rounded masking (`ShaderEffectSource` `live: true` in `ZRoundedImage`), restored `animatedUrl` for cached `chat.gif` / `*_gif` messages in `ZaloOfflineStore::loadMessages` and `MessageModel::mergeMessages`, added `AnimatedImage` playback in `ImageViewer`, and added rich-text indent (`ind_10`/`ind_20`), custom GIF uploads, poll option additions/sharing, bank card messages, and startup blocklist sync.
- **IME, Typing & Network Retry Hardening:** fixed Wayland `Fcitx5-Bamboo` / `Lotus` Enter-to-send with synchronous preedit flush and duplicate-commit guard, prevented old history batches from clearing active typing indicators, and added multi-host failover + single-host transient blip retries (`5xx`/timeout/429) with WebSocket reconnect & sleep/wake reachability probes.

## [1.2.6] - 2026-11-16

### Added & Improved
- **Contacts, Groups & Safety Features:** added group invite box (list, join, delete), friend recommendations, mutual groups in user profiles (compact top placement, expandable above 3), E2EE linked devices viewer in Settings, safe link scanning (`scanURL`) before opening external URLs, abuse reporting, Community group upgrade for owners, bank card REST support, `transfer_after_login` `temp_key` forwarding for mobile sync, real My Documents avatar lookup via `getUserInfo` (with updated folder+cloud fallback), accurate gold verified badges on My Documents and Official/System accounts, and **Friends only** and **Strangers only** conversation filters.
- **UI & Text Rendering Polish:** enabled multi-insert in the emoji picker without auto-closing, replaced disappearing-message chips with a compact dropdown selector, centered the conversation info title and pin-detail modal, balanced `ConversationInfoPanel` scroll padding, renamed the group management entry to **Quản lý nhóm / Manage group**, and enabled `QtRendering` for chat message text.
- **Memory & Image Decoder Hardening:** added 64-entry `richTextCache` LRU (`MessageModel`), omitted duplicate per-message sender name/avatar copies, tightened resident thread windowing (`400` msgs budget / `100` msgs per inactive thread), disabled texture caching on large chat images (`ZRoundedImage cache: false`, `cacheBuffer: 280`), tightened `cacheBuffer` on Sticker and Contacts views (`120` / `160` px), standardized QML font weights to `Normal`/`DemiBold`, enabled lazy/as-needed ELF linking (`-Wl,--as-needed -Wl,-z,lazy`), and capped image decoder allocation (`64 MB`, `16384×16384` / `64 MP`).

## [1.2.5] - 2026-11-16

### Added & Improved
- **Redesigned 2-Column Login Screen:** updated `LoginView` with a balanced two-column card layout for QR sign-in and Chromium browser-session detection, responsive narrow-window fallback, and live language toggle.
- **Convenient per-package updates & `appimage.org` zsync:** embeds `gh-releases-zsync` update info in AppImage builds (publishing `.AppImage.zsync` assets), detects runtime package type (`AppImage`, `.deb`, `.rpm`, `Nix`), verifies `SHA256SUMS` before applying updates, supports in-place atomic AppImage self-update and `pkexec` / desktop installer upgrade for `.deb`/`.rpm` from **Settings → About**.
- **Settings → About & Hardware Acceleration:** added the **About** tab (app version, Qt & platform info, active graphics renderer, GitHub Releases changelog, and update checker) plus an inline **Restart now** prompt when toggling GPU hardware acceleration.
- **Conversation Type Filter & Sidebar Polish:** added a filter dropdown next to the Label filter to switch between **All conversations**, **Group chats only**, or **Direct chats only**, widened the conversation list, and added optional Settings toggles to show/hide **zBusiness** and **Kiki** on the navigation rail.
- **Smart Mobile History Sync Prompt:** detects when signed-in group conversations have no cached messages and surfaces the phone history sync prompt automatically.
- **UI, Window & Localization Fixes:** auto-closes the Emoji/Sticker picker on outside click or toolbar re-click, restores maximized/fullscreen window state after screenshot capture, unified **Sticker** terminology across Vietnamese and English, fixed My Documents icon rendering in conversation avatars, synced GitHub Pages screenshots (`app-ui-dark.png`, `app-ui-light.png`), and made C++ update/renderer/composer status strings update live when switching languages.
- **QML AOT ≥ 90% & Quality Gates:** extracted `ChatMessageRow.qml`, enabled `pragma ComponentBehavior: Bound` in `ChatArea.qml`, raised `ZALOS_AOT_MIN` to `90%`, and expanded `qml_style_lint` & `test_system` automated gates while keeping Qt 6.4 (Ubuntu 24.04) compatibility.

## [1.2.4] - 2026-11-15

### Calls & Packaging
- **Zero external audio runtime needed for AppImage voice calls:** replaced `pactl`/`pacat` subprocesses (`pulseaudio-utils`) in `zalos-call-audio` with direct `dlopen()` of `libpulse-simple.so.0` / `libpulse.so.0` (`PulseApi`), and bundled a `libopus.so.0` fallback inside the AppImage.
- **Terminal-safe AppImage launch:** updated `AppRun` so launching the AppImage from a terminal detaches cleanly via `setsid` and keeps running when the terminal closes.
- **Updated `.deb` and `.rpm` dependencies:** replaced `pulseaudio-utils` with `libpulse0` / `pulseaudio-libs`; only OpenH264 (`libopenh264-7` / `openh264`) remains optional for camera video.

### Added & Improved
- **Unified Emoji Picker:** expanded `EmojiCatalog` to 1,000+ Unicode emojis across 9 categories, integrated Zalo emoticons (`😎` for `b-)`), recent history, and continuous scroll-all category navigation.
- **Full Zalo Reactions & Emoticon Shortcodes:** expanded message reactions (`kReactions`) from 15 to all 54 unique official Zalo reactions and expanded `MessageModel::convertEmoticons` from 23 to 86 official Zalo shortcodes.
- **Full Sticker Store & Live Search:** upgraded `StickerStore` and `EmojiPickerPopup` to expose the full official Zalo sticker catalog (honoring `exIds`/`exCateIds`, `thumbImg` & `https://` fallback), show the active pack header, load pack icons via `MediaSource`, and debounce live sticker search (300 ms).
- **Upstream Protocol Sync:** bumped Zalo Web `API_VERSION` to `695`, switched Cloud/My Documents history pagination to `/api/cm/getrecentv2` → `/api/cm/getoldv2` with `hasMore`/`isOld`/`isFiltered`/`-69` handling and `fetchGroupHistory` fallback, added lenient `me-v2` profile parsing with `fetchUserInfo` fallback and `84...` → `0...` phone normalization, and added `sendLink` → `sendText` fallback.

---

## [1.2.3] - 2026-11-15

### Packaging & Compatibility
- **Self-contained compact AppImage (~22 MB):** bundles a surgical `qt6-fallback` runtime (Qt 6.4 core, QML `Basic` style, XCB/TLS/WebP/SQLite plugins, `libharfbuzz`/`libgraphite2`) while continuing to prefer host Qt 6 when available (`AppRun`). Compresses with `zstd -22 -b 1M`, forwards host `ICU` and `libproxy.so.1` (`LIBPROXY_0.4.16`) dynamically to save ~40 MB, and avoids auto-detaching the launcher process.
- **`glibc 2.35` floor compatibility:** adds `libzalos-glibc-compat.so` (`_ZSt21ios_base_library_initv` via constructor init, `__isoc23_*`, `arc4random*`) and scrubs `GLIBC > 2.35` / `GLIBCXX > 3.4.30` / `CXXABI > 1.3.13` symbol versions so the AppImage runs on Ubuntu 22.04+ and other modern Linux distributions.
- **Metadata & license validation:** restores canonical MIT text in `LICENSE` and removes `<url type="vcs-browser">` from AppStream metainfo to pass `appstreamcli validate-tree` (`0.15.2`).

### Fixed
- **Qt 6.4 QML compatibility:** removed read-only `sourceSize.width` bindings on `AnimatedImage` (`ZRoundedImage`, `ZSticker`) and `pragma ComponentBehavior: Bound` in files with inline `Loader { sourceComponent: ... }` (`Main`, `SettingsModal`, `NavigationRail`, `ImageViewer`), resolving `Cannot instantiate bound component outside its creation context` on Qt 6.4.2.

---

## [1.2.2] - 2026-11-15

### Performance & Memory
- **System & background memory savings:** hiding to the tray now releases Qt Quick's scene graph and GPU textures
  (`setPersistentSceneGraph(false)` / `setPersistentGraphics(false)`), marks idle anonymous heap regions with
  `MADV_COLD` alongside `malloc_trim(0)`, and enables Linux KSM (`PR_SET_MEMORY_MERGE`). `AppRun` exports
  `GLIBC_TUNABLES` before loading shared libraries; startup filters runtime Qt plugins (`setupMinimalPluginPath`
  skipping `styles/` and non-essential `platformthemes/`/`imageformats/`), and `QtMultimedia`/FFmpeg loads lazily
  (`VoiceRecorder` passive `/dev/snd/pcm*c` probe, URL-loaded `ImageViewer` and `CallOverlay`).
- **Idle CPU & network discipline:** pauses animated stickers (`ZSticker`), GIF/WebP animations (`ZRoundedImage`,
  `ImageViewer`), the `WelcomeArea` carousel, the `Sidebar` 60 s clock timer, and 45 s online-presence polling while
  the window is hidden or inactive; emits `conversationStatusChanged` only when online state changes; replaces
  polling in `MessageScheduler` with a single-shot timer targeted at the next scheduled timestamp; adds exponential
  backoff with jitter (`5 s` to `60 s`) on WebSocket reconnects; debounces contact refreshes (`2 s`) and skips
  unchanged `getGroupInfo` fetches using cached group `version`.
- **Faster startup:** `ThemeManager` uses cached values immediately and queries `xdg-desktop-portal` asynchronously
  with a `5 s` timeout; `sticker-info.json` loads lazily on first lookup; `CallBridge` defers H.264 decoder/worker
  creation until a video call starts; `RenderGuard` (`guardVersion=2`) self-heals stale crash flags once, arms only
  after `SingleInstance` succeeds and the window is visible, and clears pending state cleanly on quit.
- **Smooth chat view, lists & media cache:** `ContactModel::rebuildContacts` diffs rows in place without full model
  resets (paired with a `120 ms` search debounce in `ContactsView`); `ConversationInfoPanel` virtualizes group
  members in a `ListView` sharing one context `Menu`; `mentionCandidates` filters `@mentions` in pre-cached C++
  data; `MessageModel::refreshRunsAround` updates tight `±1` run boundaries; `AvatarImageProvider` (`8 MiB`) and
  `MediaImageProvider` (`24 MiB`) use separate RAM caches; RIFF `ANIM`/`ANMF` header probing keeps static `.webp`
  photos on cached `Image`; `ConversationModel::dataChanged` emits explicit role vectors.
- **Streaming SQLite, mobile sync & background threads:** streams `ZDB4` mobile backup decryption in `64 KiB` chunks
  (`decryptDbCrossV4FileToFile`); moves mobile sync SQLite row parsing off the GUI thread and imports batches in
  500-row transactions; caches `ownerUid` in memory, splits `messageTs` / `messageTsBatch` into indexed queries,
  updates FTS5 conditionally, and wraps group reaction/seen writes in transactions in `ZaloOfflineStore`; moves
  `getfriends` decryption/parsing and full-history search off the GUI thread.

### Changed
- **Video calls & release builds:** `CameraSender` picks webcam formats closest to `640×360` (`NV12`/`YUV420P`/`YUYV`
  preferred over high-resolution `MJPEG`) with single-pass `YUYV -> I420` conversion; camera capture/encoding starts
  only after the callee answers; group calls decode only the active video stream (`src == 0`); `zalos-call` terminates
  cleanly when a call ends; native `x86_64` Release builds enable LTO (`CMAKE_INTERPROCEDURAL_OPTIMIZATION`) and tie
  `ZCALL_BUILD_TESTS` to `BUILD_TESTING`.

### Fixed
- **Clean release metadata:** removed a duplicated stray `[1.1.1]` section block from the changelog history and aligned
  startup Vulkan guard tracking with single-instance ownership.

## [1.2.1] - 2026-11-14

### Fixed
- **Mobile history sync is more reliable.** The backup download retries transient errors (HTTP 400/404/429/5xx and
  dropped connections) with backoff, honours `Retry-After`, and no longer logs the private backup URL. The download
  cookies are sent correctly even when the cookie jar holds empty `zpw_uin` / `zpw_sek` values, and Qt can no longer
  replace them. Thanks to @daiphuc for PR #3 (`fix: retry transient HTTP 400 on mobile sync backup download`).
- **Chat no longer jumps back to the newest message** when you scroll up with the scroll bar or the mouse wheel,
  including chats with many photos or links.
- **Call status is accurate.** Declined, unanswered, unreachable and server-unreachable calls show their real reason;
  a microphone or speaker failure shows a warning for the rest of the call; an engine crash shows "lost connection"
  instead of a blank screen.
- **Reconnects are faster.** The app reconnects at once after the network comes back or the computer wakes from
  suspend, and logins or requests that stall now time out instead of hanging on "Đang kết nối...".
- **Downloads and uploads stream from disk**, so large files no longer load fully into memory. Opening a downloaded
  file no longer opens another file with the same name.
- **Forwarded files keep their name and type**, and temporary files are removed after sending.
- **Ringtone** no longer restarts the external player in a loop when PipeWire is not running.
- **Theme and fonts from KDE** (`kdeglobals`) are read correctly, and changes made while Zalos runs are picked up.
- **Message list:** the "typing" indicator no longer covers the last message, and a crash when two copies of the same
  message arrived in one history page is fixed.
- **Chat info panel** in narrow windows floats over the chat instead of hiding it.
- **QR sign-in** no longer loses the confirmation while you are still approving it on your phone.

### Changed
- **My Documents** has its own button in the left bar between Messages and Contacts, with a document icon. The
  Messages button returns to your last regular chat instead of My Documents.
- **Faster and lighter UI:** the conversation list and message list update in place (no full redraw per message);
  avatars and photos decode off the interface thread; history pages are inserted at the top without resetting the
  list; unread and read-status updates touch only the rows that changed; opening the app does no full-table database
  work.
- Avatar and photo requests time out after 30 s, API requests after 45 s, and sign-in long-polls after 3 min.

## [1.2.0] - 2026-11-11

### Added
- Regression test for starting a call (`testCallStartLaunchesEngine`); the QML lint, AOT coverage and screenshot checks
  run as C++ tests in `tests/test_qml_gates.cpp`.

### Changed
- **Calls run on the C++ call engine only.** `zalos-call` (signalling, media) and `zalos-call-audio` (microphone and
  speaker, Opus) are built by default and installed to `libexec/zalos`. The Node.js engine (vendored zcall-native),
  its Python audio helper and their runtime checks are removed.
- The call engine takes its settings as arguments: `--key-file`, `--log-dir`, `--ui-port`, `--ui-token`, `--group`.
  The `ZALOS_CALL_ENGINE`, `ZALOS_CALL_AUDIO_ENGINE`, `ZALOS_CALL_ENGINE_BIN`, `ZALOS_CALL_AUDIO`, `ZALO_MAIN_JS` and
  `ZALOS_ZCALL_DIR` variables no longer have any effect. The transport key file holds the base64 key only.
- **No Python anywhere.** The browser sign-in script fallback is removed, so the native `BrowserSessionReader` is the only
  path. `scripts/file-shim.py` became `scripts/file-shim.sh`, and the packages no longer depend on `python3`.
- Removed `third_party/zcall-native`, `scripts/sync-zcall-native.sh` and the Node-based `call-vectors` compose service.
- Lower memory: heap is returned to the OS after login and every 5 minutes while open; resident messages are budgeted
  (3 000 across open threads); unbounded ID caches are capped; the sticker info cache is capped; the chat background is
  decoded at 96 px instead of a full-window blur.
- QML pages and menus are created only when shown: chat view and welcome area, settings panes (one at a time), account,
  snip and business menus, and the hidden-chat and app-link popups.
- Chat photos, link thumbnails, topic thumbnails and profile photos load through the `image://media/` provider (HTTP/1.1,
  shared cache, decode at display size).
- The app reports its real version (from `project(VERSION)`) instead of a hard-coded `1.0.0`.

### Fixed
- Crash (SIGSEGV) when starting a voice or video call: the engine process object was not created.
- Image failures log the real reason (`HTTP 404`, `decode failed`, …) instead of `avatar unavailable`.
- Contact invite rows used `model.*` inside a delegate with required roles (`ReferenceError`) and accept/decline sent an
  empty id.
- `PillButton` in the call overlay redeclared `enabled` (Qt property-cache warning).

---

## [1.1.1] - 2026-11-10

### Added
- **Native C++ browser session reader**: `BrowserSessionReader` extracts Chromium/Brave/Edge cookies directly in C++ via SQLite and Secret Service/KWallet decryption, so browser sign-in no longer spawns Python; the bundled export script remains only as a fallback when `python3` is present.
- **Group read receipts**: your own group messages show a stacked cluster of up to four reader avatars with a `+N` badge, a hover list of reader names and a "Người đã xem (N)" popup; readers are stored per message in the offline database, so they survive history syncs and app restarts.
- **In-chat system notices & call logs**: Group call finished notice card (`Cuộc gọi nhóm đã kết thúc`) and 1-1 voice/video call messages added into conversation flow with duration and status details.

### Changed
- **Direct tab ("Nhắn tôi")**: Displays unread group mentions (@me and @all) alongside direct messages; a mention flag left over on a fully read thread no longer keeps the row in the tab.

### Fixed
- **Mention cursor positioning**: Restores cursor directly after the inserted mention and space separator.
- **Call Overlay vertical alignment**: Aligns hangup CircleButton and control PillButtons vertically.
- **Create Group member list**: Correctly filters friends avoiding empty delegate items.

## [1.1.0] - 2026-11-09

### Added
- **Group voice and video calls**: the chat header's call buttons start a group call when the open thread is a group,
  driving the engine's group commands (`voicecall/group/requestcall`, `request`, `answer`, `state`, `finish`,
  `notify`, `ping`, `broadcast`, `adduser`) and showing the participant row with per-member state in `CallOverlay`.
  Contact rows offer the same group call actions.
- **My Documents**: the `send2me_id` thread is now presented under the single name **My Documents** (matching the
  server; rows cached as "Cloud của tôi", "My Cloud" or "Truyền File" are migrated once) and `CloudView` browses its
  photos, videos, files and links with instant filters.
- **Kiki Assistant view**: a navigation-rail destination backed by the server's `features.kiki_assistant` config;
  accounts without the service see an honest explanation and four local drafting templates instead of a simulated chat.
- **zBusiness tools**: business profile, product catalog (send a product card into the open thread) and auto-reply
  configuration in one dialog, reachable from the rail and the profile modal.
- **Official accounts are read-mostly**: `isOfficialOrSystemAccount()` combines persisted OA markers with folded
  `Zalo…`, `zBusiness`, `zCloud`, `ZaloPay`, `Thời Tiết` and `Medlatec` names on non-friend threads, hiding call,
  add-group and share-contact actions in the chat header, conversation info panel and profile modal.
- **Contacts quick actions**: voice call, video call and chat buttons on every contact row, including groups.
- **Screenshot shortcut**: `Ctrl+Alt+S` is now listed in Settings › Shortcuts (`app.screenshot`).

### Changed
- **Calls always use the bundled zcall-native engine**: the Settings › Calls engine picker ("Dùng bản khác…" /
  "Dùng bản đi kèm") and its persisted `calls/zcallDir` override are gone; `ZALOS_ZCALL_DIR` remains for development
  builds that need another engine folder.
- **Sidebar category tabs** (Tất cả / Chưa đọc / Khác / Nhắn tôi) replace the single header row, with the label filter
  button kept on the right.
- **Mobile history sync** verifies the advertised checksum and file size, aborts after two minutes without download
  progress, reports disk-write failures and logs host/progress details.
- **System tray badge** is larger, anti-aliased and fits three-digit counts.
- **Labels**: wording shortened from "thẻ phân loại" to "thẻ" and the English category name is now "Labels".
- **Documentation**: README and the GitHub Pages site describe the 1.1.0 feature set, download names and refreshed
  screenshots.

### Fixed
- **zBusiness catalog overflow**: product cards clip inside the tab's scroll area instead of bleeding past the dialog
  edge, and the tab strip no longer collapses its labels.
- **My Documents row in Contacts** no longer offers call or video-call buttons.

## [1.0.8] - 2026-11-08

### Added
- **Chat background blur overlay & refined layout**: Layered dynamic blur effect (`ZChatBackgroundBlur`) for custom chat
  backgrounds with customizable opacity and darkness sliders, allowing readable text and hiding low-resolution image artifacts.
  Strict layout boundary clipping ensures background visuals never bleed into navigation rails or conversation info panels.
- **Original resolution cover & avatar assets**: Full-resolution image loading for profile cover photos and avatars
  without downscaling artifacts in avatar view and background preview modes.
- **Precompiled Headers & CI build speedup**: Added `pch.h` for core headers, suppressed redundant DWARF symbol emissions
  on aarch64, and expanded parallel compilation workers to `-j5` across RPM, .deb, AppImage, and Nix packaging.
- **Pure-bash version resolver for Nix packages**: Standalone regex-based metadata resolver in `build-nix.sh` running in
  minimal environments without external utilities.

### Fixed
- **Unread message badge resurrection**: Resolved unread counter reappearing upon app restart for previously read conversations
  via dual seen dispatch (v1 `/api/message/seen` and `/api/group/seen` with exact message IDs alongside v2 `/api/message/seenv2`)
  and local fallback read cursor advancement.
- **AppImage AppStream packaging & runtime download timeouts**: Silenced AppStream upstream metadata warnings and extracted
  the type2 runtime directly from `appimagetool` to eliminate HTTP 504 gateway timeout risks.
- **VoIP call reject status handling**: Proper call teardown and event propagation for status code 160 when the callee rejects an incoming call.
- **Cookie domain scoping**: Scoped session cookie injection strictly to service endpoints (`.zalo.me`, `.zdn.vn`, `.zadn.vn`).
- **QML AOT compilation coverage**: Enforced bound component delegates across screens and popups to ensure type safety and high AOT compilation rates.

## [1.0.7] - 2026-11-07

### Added
- **Draft attachments bar & multi-file queuing**: Pasted clipboard images (`Ctrl+V`) and selected files are held in an
  interactive draft preview bar above the composer instead of sending immediately. Multiple files can be attached,
  inspected with thumbnails/chips, removed individually (`✕`), cleared with `Esc` or "Clear all", and sent together with
  message text on Enter.
- **Image viewer drawing and annotation canvas**: `ImageViewer` includes interactive drawing tools (freehand pen,
  rectangle box, arrow pointer, text note), color selector palette, undo (`Ctrl+Z`), canvas clear, annotated clipboard
  copy (`Ctrl+C`), and print media support (`Ctrl+P`).
- **Desktop and window state integration**: Restores window geometry, dimensions, and maximized state across launches;
  dynamic tray menu hide/show toggle; Unity/KDE dock unread message counter badge; portal screen grab with auto-hide window;
  and customizable chat background opacity slider (5% to 80%).
- **Call engine enhancements**: Option to accept video calls audio-only ("Answer without camera"), automatic filtering
  out of infrared/facial authentication sensors for standard webcam binding, and outgoing ringback sound effect.
- **Packaging**: ARM64 (aarch64) packaging added across RPM, .deb, and AppImage artifacts.

### Fixed
- **Photo viewer tool button rendering**: Fixed drawing tool button background scope binding to avoid solid white icon button bug.
- **Message echo status transition**: Local echo status transitions cleanly to `"sent"` when server acknowledgement is merged.
- **Zalo video call log identification**: Correctly identifies call types across wire codes (`calltype == 1`, `3`, `6`).
- **Delivered receipt updates**: WebSocket `cmd = 502/522` events mark delivered receipts in real time.

## [1.0.6] - 2026-11-07

### Added
- **Text emoticons render as emoji**: Zalo shortcodes such as `:v`, `:)`, `=))`, `:D` and `:P` are converted inside
  `linkify` with token boundaries, so clocks (`12:30`), URLs (`http://`, `:8080/v`) and identifiers in message text
  are left untouched.

### Fixed
- **Duplicate messages after a mobile-history resync**: `MessageModel::mergeMessages` now reconciles incoming rows by
  their non-zero `cliMsgId` (not only `local-…` echoes), so a phone-imported message whose `msgId` was missing
  (`msgId == cliMsgId`) is replaced in place by the server copy instead of showing twice. `ZaloOfflineStore::saveMessage`
  deletes any sibling row of the same conversation with the same `cli_msg_id`, and the one-shot
  `dedup_cli_version=1` migration purges rows already duplicated in `offline.db`.
- **Photo viewer no longer needs a media backend**: `ImageViewer` creates its `MediaPlayer` on demand, only when a
  video is opened. Viewing a picture (chat photo, avatar, cover, chat background) never initialises `QtMultimedia`, so
  the Qt 6.4 GStreamer backend can no longer crash on systems without `gstreamer1.0-plugins-base`.

### Changed
- **Minified GitHub Pages deployment**: the site is built from the readable `docs/` source into `_site/`
  (`scripts/minify-pages.sh` + `packaging/pages/Dockerfile.pages`, `html-minifier-terser`) and deployed from there;
  the workflow now also triggers on the minifier sources.
- **Documentation**: refreshed sign-in copy, stated that the portable AppImage is published for x86_64 (ARM64 users
  are pointed to `.deb`, RPM or Nix), and kept the real `~ubuntu24.04` asset names in the `.deb` examples.

## [1.0.5] - 2026-11-06

### Added
- **In-app video playback (`ImageViewer`)**: clicking a video message or shared video tile now opens the built-in
  `ImageViewer` with a `QtMultimedia` `MediaPlayer` + `VideoOutput` and play/pause/seek controls instead of handing
  the remote URL to an external browser.
- **Full-resolution avatar, cover & background preview**: clicking any user/group avatar (`UserProfileModal`,
  `ConversationInfoPanel`), profile cover banner, or custom chat background thumbnail in `SettingsModal` opens it in
  the in-app `ImageViewer`.
- **Click-to-copy phone number**: clicking a user's phone number in `UserProfileModal` copies it to the clipboard and
  shows a localized confirmation toast.
- **Background memory trim when hidden to tray (`ZaloClient::trimMemoryForBackground`)**: 30 seconds after the main
  window is hidden to the system tray, Zalos evicts cold resident conversations down to the active thread, clears the
  in-RAM avatar LRU cache, `QPixmapCache`, QML component/JS heaps, releases scene-graph GPU textures
  (`QQuickWindow::releaseResources()`), and returns freed heap pages to the OS via `malloc_trim(0)`.

### Fixed
- **Emulated `aarch64` Nix CI OOM crash (`exit code 137` / `SIGKILL`) & compiler warning**: disabled QML AOT C++
  code generation on `aarch64` in `default.nix` (matching RPM, `.deb` and AppImage, cutting 46 heavy `_qml.cpp`
  translation units under QEMU), capped emulated parallel compile jobs to `-j2` (`cores = 2` in `nix.conf`,
  `zalos.spec`, `build-deb.sh` and `build-appimage.sh`), and checked the return value of `std::freopen(..., stderr)`
  in `main.cpp` to silence `-Wunused-result` under `_FORTIFY_SOURCE=3`.
- **Duplicate CI workflow triggers**: removed `branches: [ main ]` and `pull_request` triggers from `ci.yml` so
  normal pushes to `main` no longer queue redundant skipped CD runs, and scoped `base-images.yml` `push` to
  `branches: [ main ]` so pushing a `v*` release tag never triggers a duplicate base-image build.
- **Mobile history sync cleanup & 64-bit ID resolution**: called `delete_snapshot_mobile_msg` (`cleanMobileSync`)
  immediately after decrypting a mobile backup archive to remove temporary snapshots on Zalo's servers, and extended
  `/api/znoise` plain-to-noised UID resolution to 64-bit `MentionData::uid` and `quote.ownerId` fields so `@mentions`
  and quoted replies imported from phone backups remain clickable.
- **Clickable sender names & mentions after mobile sync**: added on-demand `fetchGroupMembersInfo` fallback in
  `ZaloClient::viewProfile` and a `"Người dùng Zalo"` / `"Zalo user"` sender-name fallback in `ChatArea.qml` so
  clicking sender headers, `@mentions` or quoted messages always opens the profile modal even before group rosters
  finish resolving.
- **Avatar-mode chat background reactivity**: connected `currentConversationChanged` to
  `currentConversationBackgroundChanged` and resolved fallback conversation avatars in `selectConversation`, fixing a
  bug where the `"Theo ảnh đại diện"` (`"avatar"`) chat background did not update when switching conversations.

### Performance
- **Single-buffer `MessageModel` (zero dual-buffering & zero CoW detach)**: the active conversation now lives
  exclusively in `m_items` while open and swaps into/out of `m_store` via `std::move` on conversation switch,
  eliminating duplicate `QVector<MessageItem>` storage and copy-on-write detachments on every message mutation.
- **Zero-RAM `m_rawMessages` duplication when `offline.db` is active**: incoming messages write their compressed raw
  JSON directly to SQLite without keeping a duplicate `QJsonObject` in `m_rawMessages` RAM; rare operations (pin,
  forward, quote) read `raw_json` on demand from `offline.db`.
- **Scaled-on-decode images (`AvatarImageProvider::decodeScaled`)**: local files, disk-cached files and network buffers
  now use `QImageReader::setScaledSize` during decode instead of allocating a full-resolution 2K/4K `RGBA8888` buffer
  before downscaling.
- **Lazy `ConversationInfoPanel` instantiation**: wrapped `ConversationInfoPanel` in a `Loader` bound to
  `ZaloClient.showConversationInfo` in `ChatArea.qml` so its 1,200-line QML subtree is only created when the right
  sidebar is open and destroyed when closed.

## [1.0.4] - 2026-11-06

First published multi-architecture release (supersedes the unpublished `v1.0.1`–`v1.0.3` tags). Ships the full
native Qt6 C++17/QML client for `x86_64` and `aarch64` across AppImage, `.deb`, RPM and Nix, along with call
engine, file upload, attachment naming, mute sync, and build/packaging improvements over `v1.0.3`.

### Fixed (since v1.0.3)
- **1-1 outgoing video calls (`zcall-native` `2b93852`)**: preserved the caller's `camReported` state across
  `_camMic()` and re-sent camera status 2 s after `cmd 408` (`connect`), fixing a bug where the callee's phone
  displayed our camera as off for the entire call even while H.264 video frames were streaming.
- **Fast file & voice upload race (`file_done`)**: buffered early WebSocket `601` `act_type: "file_done"` events
  (`m_earlyFileDone`, 120 s TTL) so small single-chunk files or voice notes whose `file_done` push arrives a few
  milliseconds before the final HTTP `asyncfile/upload` response never miss their waiter or time out.
- **Attachment filenames & extensions (`share.file`)**: appended `params.fileExt` when `content.title` omits the
  file extension and avoided saving files as `"renewMedia"` when served through `/renewMedia` URLs, ensuring file
  type badges and `~/Downloads/Zalos/` desktop opens work reliably.
- **Bidirectional mute state sync (`getmute` & realtime `mute`)**: reconciled `m_mutedIds` against the full
  `/api/social/profile/getmute` snapshot (respecting server `systemTime` and `muteMode` `2`/`3` indefinite mutes)
  so unmuting a conversation on mobile clears the mute indicator on Zalos after reconnect/resync.
- **Nix `aarch64` packaging under QEMU**: disabled the Nix syscall sandbox when `ZALOS_EMULATED=1` (fixes
  `unable to load seccomp BPF program: Invalid argument` on emulated ARM64 builds) and skipped duplicate
  `nix flake update` runs under emulation.

### Performance
- **Faster offline start-up**: the cached conversation list is loaded in a single batched model update
  (one sort/reset instead of one per conversation), and the pre-`QApplication` input-method D-Bus probe issues
  at most one `ListNames` query instead of up to four sequential `dbus-send` calls.
- **Smoother message-list scrolling**: each `MessageItem` caches its local calendar day (`dayCache`), so the
  grouping and date-separator roles no longer repeat timezone-aware `QDateTime` conversions on every row, per frame.
- **Smaller binaries & faster multi-arch builds**: enabled `-fvisibility=hidden`, `-fvisibility-inlines-hidden`,
  `-ffunction-sections -fdata-sections` and `-Wl,--gc-sections`; shared a single `zalos_test_core` `OBJECT` library
  across `test_e2e` and `test_system` (−38 % compile steps); disabled redundant RPM debuginfo/SRPM extraction; and
  reused a single Ubuntu 24.04 Release build for both `.deb` and `AppImage` (−50 % Ubuntu compile time on `x86_64`
  and `aarch64`).

### Changed
- Release CI packages without host bind mounts: the source is baked into a throwaway image (`Dockerfile.app`)
  and artifacts are copied out with `docker cp`, so packaging works on runners whose Docker daemon cannot
  see the job checkout (fixes the exit 127 failure in `v1.0.3`).
- Redesigned the project documentation site (`https://cpfriend1721994.github.io/zalos/`) with native Light/Dark
  themes, real application screenshots, architecture deep-dive, and per-distro installation tabs.
- Repointed all metadata, homepages, download links and docs to `github.com/cpfriend1721994/zalos` and updated the
  AppStream component id to `io.github.cpfriend1721994.zalos`.

## [1.0.0] - 2026-10-31

### Added
- Native Zalo desktop client for Linux — light on memory and quick to start.
- Wayland and X11 support, with native window controls (including on GNOME Wayland).
- Automatic light/dark theme that follows the system colour scheme.
- Messaging: one-to-one and group chats, animated stickers, emoji, reactions, replies, forwards,
  pinned messages, labels, and full-history search.
- Voice and video calls.
- System tray icon with an unread-count badge.
- Offline access to your conversation history.
- Vietnamese interface.
- Packaging for `.deb`, `.rpm`, Arch, AppImage and Nix.
