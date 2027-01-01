<div align="center">

<img src="assets/icons/zalos.svg" width="128" alt="Zalos logo">

# Zalos

**Ứng dụng Zalo Desktop native cho Linux — thuần Qt 6, hiệu năng cao & siêu nhẹ**

[![CI/CD Pipeline](https://github.com/cpfriend1721994/zalos/actions/workflows/ci.yml/badge.svg)](https://github.com/cpfriend1721994/zalos/actions/workflows/ci.yml)
[![AppImageHub](https://img.shields.io/badge/AppImageHub-Zalos-1E88E5?logo=appimage&logoColor=white)](https://appimage.github.io/Zalos/)
[![zalos](https://snapcraft.io/zalos/badge.svg)](https://snapcraft.io/zalos)
[![Latest Release](https://img.shields.io/github/v/release/cpfriend1721994/zalos?color=blue)](https://github.com/cpfriend1721994/zalos/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/cpfriend1721994/zalos/total?color=success)](https://github.com/cpfriend1721994/zalos/releases)
[![GitHub Stars](https://img.shields.io/github/stars/cpfriend1721994/zalos?style=flat&color=yellow)](https://github.com/cpfriend1721994/zalos/stargazers)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Wayland%20%7C%20X11-purple.svg)](#-tính-năng)
[![Architecture](https://img.shields.io/badge/Arch-x86__64%20%7C%20aarch64-teal.svg)](#-cài-đặt)
[![Packaging](https://img.shields.io/badge/Packaging-deb%20%7C%20RPM%20%7C%20Arch%20%7C%20Snap%20%7C%20AppImage%20%7C%20Nix-orange.svg)](#-cài-đặt)

<a href="https://snapcraft.io/zalos"><img src="https://snapcraft.io/en/light/install.svg" alt="Get it from the Snap Store" width="182" height="56" /></a>
<a href="https://unikorn.vn/p/zalos?ref=embed-zalos" target="_blank"><img src="https://unikorn.vn/api/widgets/badge/zalos?theme=light" alt="Zalos trên Unikorn.vn" width="224" height="56" /></a>

[English](README.md) | [Tiếng Việt](README.vi.md) | [Trang chủ](https://zalos.pages.dev/)

</div>

---

## 📖 Giới thiệu

**Zalos** là ứng dụng mã nguồn mở dành cho Zalo trên Linux, được xây dựng bằng C++20 và Qt 6 QML, kết hợp giữa **hiệu năng cao** (high performance) và **dung lượng siêu nhẹ** (ultra-lightweight):

- **Độc lập & Gọn nhẹ:** Gói cài đặt nhỏ (`~27 MB` `.deb` / `.rpm`, `~32 MB` `.pkg.tar.zst`, `~37 MB` `AppImage`) kèm sẵn runtime Qt 6.12.1 LTS biên dịch QML AOT, không cần Qt hệ thống trên mọi distro, cùng mức RAM tối giản chỉ **~40–65 MB** (tiết kiệm hơn 90% bộ nhớ so với 450–1.800+ MB của bản Electron).
- **Hiệu năng cao (High performance):** Khởi động tức thì dưới 0,5 giây, giao diện QML biên dịch trước thành mã máy C++ (`-DZALOS_QML_AOT=ON`), hiển thị đủ emoji màu (font Twemoji màu tích hợp) và xử lý ảnh bo góc mượt mà, giải mã mã hóa đa luồng C++ và phát đa phương tiện FFmpeg 9.1 LGPL tối giản (H.264/AAC/MP3) tích hợp sẵn.
- **Tự nhiên trên Linux:** Chạy mượt mà trên cả Wayland và X11, tự động đồng bộ giao diện sáng/tối theo hệ thống (kể cả các loại nút, cả trạng thái vô hiệu hóa), tích hợp khay hệ thống và hỗ trợ bộ gõ tiếng Việt Fcitx5 / IBus.

### ⚡ So sánh hiệu năng & tài nguyên thực tế

| Tiêu chí kỹ thuật | Zalos (C++20 / Qt 6 QML) | Zalo PC / Electron Wrapper |
|---|---|---|
| **Bộ nhớ RAM hoạt động** | **~40 – 65 MB** (tự giải phóng, nhẹ hơn 90%) | 450 – 1.800+ MB (nhiều tiến trình Chromium) |
| **Dung lượng gói cài đặt** | **~27 MB (`.deb` / `.rpm`) · ~32 MB (`.pkg.tar.zst`) · ~37 MB (AppImage), gồm sẵn Qt 6.12.1** | > 150 – 250 MB (kèm nguyên trình duyệt) |
| **Tốc độ khởi động nguội** | **< 0,5s** (mở tức thì trong chớp mắt) | 3 – 8s (chờ tải runtime Node/Chromium) |
| **Kết xuất đồ họa UI** | **Qt Quick Native (mặc định phần mềm, tùy chọn GPU)** | Web DOM / Chromium compositor |
| **Kiến trúc mã nguồn** | **C++20 & QML thuần native** | Electron / Node.js + Web wrapper |

---

## ✨ Tính năng

- **Hiệu năng cao & QML AOT** — khởi động tức thì (<0,5s), giao diện 60 FPS biên dịch AOT trên Qt 6.12.1 đóng gói sẵn (~27–37 MB, không cần Qt hệ thống), hỗ trợ sẵn emoji màu và chỉ chiếm ~40–65 MB RAM.
- **Wayland & X11** — chạy trên cả hai, nút điều khiển cửa sổ chuẩn trên GNOME và KDE. Mặc định kết xuất bằng phần mềm cho ổn định; có thể bật tăng tốc phần cứng (GPU) trong Cài đặt (chọn OpenGL hoặc Vulkan; khi máy không dùng được Vulkan, Cài đặt cho biết lý do) và Zalos tự quay về chế độ phần mềm nếu driver đồ họa lỗi.
- **Tự đổi giao diện sáng/tối, màu nhấn, tỷ lệ & phông chữ** — bám theo màu của desktop theo thời gian thực trên cả GNOME và KDE; chọn màu nhấn bất kỳ; chỉnh tỷ lệ giao diện từ `80%` đến `150%` theo bước `5%`; mặc định dùng phông Noto Sans có sẵn trong Zalos, hoặc chọn theo phông của desktop (tự cập nhật) hay bất kỳ phông nào đã cài có hiển thị được tiếng Việt.
- **Nhắn tin** — chat đơn và nhóm, Sticker & ảnh GIF động, emoji, 54 cảm xúc Zalo, định dạng chữ (kèm thụt lề), trả lời, chuyển tiếp,
  thẻ ngân hàng, xem trước bản đồ vị trí kèm ghim avatar, hiển thị đủ chiều ngang ảnh rộng, ghim tin nhắn, nhãn hội thoại (nạp tức thì từ cache), bộ lọc phân loại hội thoại (Tất cả / Nhóm / Cá nhân / Bạn bè / Người lạ), tùy chọn ẩn người lạ khỏi danh sách chính, và tìm kiếm toàn bộ lịch sử (kèm `from:`, `in:`, `has:`, `before:`, `after:`);
  kéo chuột để chọn và sao chép một phần tin nhắn, Ctrl/Shift+nhấp để chọn tới 100 tin, chuyển tiếp hoặc lưu cả album một lần, xem và vẽ lên ảnh trước khi gửi, gửi và nhận cả thư mục, thu hồi cùng lúc tới 50 tin của bạn, tạm dừng, tua và chuyển tin nhắn thoại thành văn bản;
  trạng thái đã đọc được đồng bộ với điện thoại và các thiết bị khác (xem **Trạng thái đã đọc** bên dưới để biết phần chưa đồng bộ).
- **Dịch tin nhắn** — dịch tin nhắn, chú thích ảnh và liên kết sang 12 ngôn ngữ từ menu chuột phải; bản dịch chỉ hiện trên máy bạn. Nội dung được gửi đến Google và chỉ khi bạn đồng ý.
- **Hẹn giờ gửi tin** — lưu trên máy này và tự gửi khi Zalos đang mở hoặc chạy dưới khay.
- **Trung tâm thông báo** — lời mời kết bạn, cuộc gọi nhỡ, cảm xúc chưa xem và nhắc hẹn của hội thoại đang mở trong một danh sách.
- **Bình chọn như Zalo PC** — thẻ bình chọn và dòng hoạt động ngay trong chat, cửa sổ bình chọn đầy đủ (chọn một/nhiều, đổi hoặc bỏ bình chọn,
  thêm phương án, xem ai đã chọn), đủ thiết lập khi tạo (ghim, thời hạn, ẩn kết quả, ẩn người bình chọn) và khóa bình chọn cho người tạo/quản trị viên.
- **Đồng bộ lịch sử điện thoại thông minh** — tự nhận diện khi nhóm chưa có tin nhắn sau đăng nhập để gợi ý đồng bộ mã hóa từ điện thoại; việc nhập chỉ đưa lịch sử vào máy tính này. Chưa được kiểm chứng với tài khoản Zalo thực tế.
- **Sao lưu & khôi phục** — xuất và khôi phục hội thoại bằng tệp sao lưu Zalos (`.zbak`), chạy nền. Có thể trao đổi bản sao lưu `.zl.zip` với Zalo PC nhưng chưa được kiểm chứng với tài khoản Zalo thực tế.
- **Gọi thoại và gọi video** — gọi thoại/video 1-1 với mã hóa video OpenH264, chia sẻ màn hình (X11 & Wayland), thu nhỏ nổi PiP để vừa gọi vừa chat, chọn Micro/Loa/Camera + thanh âm lượng & nút chuyển độ lợi Micro Tự động/Thủ công, khử tiếng ồn tùy chọn, từ chối kèm tin nhắn nhanh, cùng cơ chế giữ kết nối khi đổ chuông lâu và tự chuyển mạng P2P/relay; gọi nhóm bắt đầu bằng cuộc gọi video từ khung chat hoặc Danh bạ: chọn tối đa 7 thành viên, mời thêm người khi đang chủ trì, bố cục Lưới hoặc Người nói hiện camera và biểu tượng chia sẻ màn hình, và bạn có thể chia sẻ màn hình của mình. Việc nhận cuộc gọi nhóm chưa được kiểm chứng với tài khoản Zalo thực tế. Có thể ghi âm cuộc gọi (chỉ âm thanh, lưu thành tệp WAV trên máy này; không gửi cho người khác).
- **My Documents** — luồng lưu trữ cá nhân với bộ lọc nhanh ảnh, video, tệp và liên kết.
- **Tiện ích máy tính** — chụp màn hình đa chế độ (`Ctrl+Alt+S` vùng màn hình, có thể bật để dùng ở mọi ứng dụng, `Ctrl+Shift+S` cửa sổ Zalos, chụp vùng cửa sổ Zalos, chụp khung chat, che mờ thông tin, cắt ảnh, khung bo góc), lối mở Trợ lý Kiki trên trình duyệt khi Zalo bật Kiki cho tài khoản (có thể ẩn/hiện) và công cụ zBusiness trực tiếp (tra cứu hồ sơ chỉ đọc, danh mục và sản phẩm đồng bộ máy chủ, quy tắc trả lời tự động và tin nhắn nhanh).
- **Danh bạ & nhóm** — 1 cú nhấp gọi thoại, gọi video, nhắn tin trên mỗi liên hệ; thông báo và huy hiệu khi có lời mời kết bạn mới; quản lý lời mời nhóm, gợi ý kết bạn, trang "Hôm nay" với sinh nhật và tìm kiếm gần đây, xem nhóm chung trong hồ sơ và nâng cấp nhóm lên Cộng đồng.
- **Màn hình cảm ứng** — trên màn hình cảm ứng: nhấn giữ tin nhắn để mở menu, chạm để hiện thao tác, vuốt sang phải để trả lời, vuốt dòng hội thoại để ghim, tắt thông báo hoặc lưu trữ, chụm hoặc chạm đúp để phóng to ảnh, và menu dạng bảng dưới khi cửa sổ hẹp. Hành vi chuột không đổi. Đã kiểm thử bằng sự kiện cảm ứng giả lập; chưa kiểm chứng trên màn hình cảm ứng thật.
- **Mã QR cá nhân** — hiển thị, sao chép hoặc lưu mã QR của bạn từ hồ sơ, mở liên kết QR cá nhân của người khác để tìm họ, và xem Tài khoản OA, Người lạ và Tài khoản đã xóa ở các tab danh bạ riêng.
- **Quyền riêng tư** — khóa ứng dụng bằng mã, chống nhìn lén (`Ctrl+Shift+H`), ẩn trò chuyện sau mã PIN, tùy chọn ẩn trạng thái đã xem và đang soạn tin, và phiên đăng nhập được mã hóa bằng khóa cất trong kho khóa của desktop (nếu không có kho khóa, Zalos hiện thông báo và chỉ tài khoản của bạn đọc được tệp).
- **An toàn & thiết bị** — kiểm tra liên kết an toàn (`scanURL`) và cảnh báo khi Zalo đánh dấu link không an toàn (kiểm tra chậm không chặn mở link quá 2,5 giây), báo cáo vi phạm từ tin nhắn/hồ sơ và xem thiết bị liên kết trong Cài đặt.
- **Cảm xúc (Reactions)** — thông báo khi có người bày tỏ cảm xúc với tin nhắn của bạn (tắt được trong Cài đặt), và nút trên khung chat để lần lượt đi tới các tin có cảm xúc chưa xem, từ cũ đến mới.
  - Thông báo chỉ hiện khi Zalos đang chạy và cửa sổ không ở tiêu điểm; cảm xúc nhận khi Zalos đã đóng sẽ không có thông báo.
  - Việc báo cho máy chủ rằng bạn đã xem cảm xúc là best-effort và chưa được kiểm chứng với tài khoản Zalo thực tế.
- **Trạng thái đã đọc** — gửi xác nhận đã đọc cho chat 1-1 và nhóm; điểm đã đọc từ điện thoại và các thiết bị khác được áp dụng theo từng hội thoại và giữ nguyên sau khi khởi động lại.
  - Chưa đồng bộ: trạng thái đã đọc của Official Account và chat phụ, các mục này bị bỏ qua.
- **Hộp thoại chọn tệp gốc** — chọn ảnh, tệp, ảnh đại diện, ảnh nền và nơi lưu mở hộp thoại của chính desktop qua XDG portal (dự phòng `zenity`/`kdialog`).
- **Khay hệ thống** — hiển thị số tin chưa đọc, huy hiệu trạng thái gọi và menu điều khiển cuộc gọi (tắt mic, loa, camera, chia sẻ màn hình, kết thúc) kèm cơ chế tự thu nhỏ khi desktop không hỗ trợ khay.
- **Lịch sử ngoại tuyến** — xem lại hội thoại cả khi không có kết nối.
- **Cập nhật trong ứng dụng** — kiểm tra phát hành từ GitHub kèm đối chiếu SHA-256 (tự cập nhật AppImage + `gh-releases-zsync`, cài qua `pkexec`/trình cài hệ thống cho `.deb`/`.rpm`).
- **Proxy hệ thống** — dùng proxy đã đặt trong desktop hoặc biến môi trường (âm thanh và hình ảnh cuộc gọi không đi qua proxy).
- **Giao diện song ngữ** — chuyển đổi tức thì giữa Tiếng Việt và Tiếng Anh.

> **Miễn trừ trách nhiệm:** Zalos là một dự án cộng đồng mã nguồn mở, **không** liên kết, không được chứng thực hay
> tài trợ bởi Công ty VNG hoặc Zalo. Mọi thương hiệu và logo thuộc về chủ sở hữu tương ứng.

---

## 📥 Cài đặt

Phiên bản hiện tại: **v1.8.4**.

Chọn gói theo bản phân phối của bạn. Mỗi bản phát hành được build trên bản phân phối **cũ nhất** mà nó hỗ trợ.
Trước mỗi bản phát hành, kiểm tra cài đặt sạch được chạy cục bộ trong container trên bản cũ nhất và mới nhất (kể cả cài tối giản không kèm gói tùy chọn). CI build và phát hành các gói.

### Bảng ma trận cài đặt (Install Matrix)

| Cách cài đặt | Hệ điều hành hỗ trợ | Kiến trúc | Tự cập nhật | Gọi thoại | Gọi video (Camera) |
|---|---|---|---|---|---|
| [**Kho APT**](#ubuntu--debian--kho-apt-khuyên-dùng) *(khuyên dùng)* | Ubuntu 24.04+, Mint 22+, Pop!_OS 24.04+, Zorin OS 18+ | `amd64` / `arm64` | ✅ `apt upgrade` | ✅ Dùng luôn | ✅ đề xuất sẵn (`libopenh264-7` / `-8`) |
| [**Kho DNF**](#fedora--kho-dnf-khuyên-dùng) *(khuyên dùng)* | Fedora 43+ | `x86_64` / `aarch64` | ✅ `dnf upgrade` | ✅ Dùng luôn | ✅ đề xuất sẵn (`openh264`) |
| [**Kho Pacman**](#arch-linux--kho-pacman-khuyên-dùng) *(khuyên dùng)* | Arch Linux, EndeavourOS, CachyOS, Manjaro | `x86_64` / `aarch64` | ✅ `pacman -Syu` | ✅ Dùng luôn | ➕ `sudo pacman -S openh264` |
| [File `.deb` lẻ](#ubuntu-2404-file-deb-lẻ) | Ubuntu 24.04+ và phái sinh (Mint 22+, Pop!_OS 24.04+, Zorin OS 18+) | `amd64` / `arm64` | 🔄 Báo trong app | ✅ Dùng luôn | ✅ đề xuất sẵn (`libopenh264-7` / `-8`) |
| [File `.rpm` lẻ](#fedora-43-file-rpm-lẻ) | Fedora 43+ | `x86_64` / `aarch64` | 🔄 Báo trong app | ✅ Dùng luôn | ✅ đề xuất sẵn (`openh264`) |
| [File `.pkg.tar.zst` lẻ](#arch-linux-file-pkgtarzst-lẻ) | Arch Linux, EndeavourOS, CachyOS, Manjaro | `x86_64` / `aarch64` | 🔄 Báo trong app | ✅ Dùng luôn | ➕ `sudo pacman -S openh264` |
| [**Snap**](#snap) | Ubuntu & distro có `snapd` | `amd64` / `arm64` / `armhf` / `riscv64` | ✅ Snap Store | ✅ Dùng luôn | ✅ Đóng gói sẵn (`libopenh264-8`); cấp quyền camera |
| [**Nix Flake**](#nixos--nix) | NixOS / Nix | `x86_64` / `aarch64` | 🔄 `nix profile upgrade` | ✅ Dùng luôn | ✅ Đóng gói sẵn |
| [**AppImage**](#appimage-di-động-glibc--235) | Mọi distro hiện đại (`glibc ≥ 2.35`: Ubuntu 22.04+, Debian 12+, Fedora, Arch, openSUSE Tumbleweed) | `x86_64` / `aarch64` | ✅ `zsync` / trong app | ✅ Dùng luôn *(desktop)* | ➕ `libopenh264-6` / `-7` / `-8` hoặc `openh264` |

### Ubuntu / Debian — Kho APT (khuyên dùng)
```bash
curl -fsSL https://cpfriend1721994.github.io/zalos/zalos.gpg | sudo gpg --dearmor -o /usr/share/keyrings/zalos.gpg
echo "deb [signed-by=/usr/share/keyrings/zalos.gpg] https://cpfriend1721994.github.io/zalos/apt stable main" | sudo tee /etc/apt/sources.list.d/zalos.list
sudo apt update && sudo apt install -y zalos
```

### Fedora — Kho DNF (khuyên dùng)
```bash
sudo curl -fsSL https://cpfriend1721994.github.io/zalos/zalos.repo -o /etc/yum.repos.d/zalos.repo
sudo dnf install -y zalos
```

### Arch Linux — Kho Pacman (khuyên dùng)
```bash
curl -fsSL https://cpfriend1721994.github.io/zalos/zalos.gpg -o /tmp/zalos.gpg
FPR=$(gpg --show-keys --with-colons /tmp/zalos.gpg | awk -F: '/^fpr:/ { print $10; exit }')
sudo pacman-key --add /tmp/zalos.gpg && sudo pacman-key --lsign-key "$FPR" && rm -f /tmp/zalos.gpg
printf '\n[zalos]\nServer = https://cpfriend1721994.github.io/zalos/arch/$arch\n' | sudo tee -a /etc/pacman.conf
sudo pacman -Sy zalos
```

### Ubuntu 24.04+ (file `.deb` lẻ)
```bash
ARCH=$(dpkg --print-architecture)
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*${ARCH}\.deb" | head -1)
wget -O zalos.deb "$URL"
sudo apt install ./zalos.deb
```

### Fedora 43+ (file `.rpm` lẻ)
```bash
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*fc43\.$(uname -m)\.rpm" | head -1)
sudo dnf install "$URL"
```

### Arch Linux (file `.pkg.tar.zst` lẻ)
```bash
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*$(uname -m)\.pkg\.tar\.zst" | head -1)
curl -fL -o zalos.pkg.tar.zst "$URL"
sudo pacman -U zalos.pkg.tar.zst
```

### Snap
Hỗ trợ các kiến trúc `amd64`, `arm64`, `armhf` và `riscv64`. Dung lượng tải ~110–123 MB vì Snap mang theo nhiều thư viện hệ thống hơn; bản `riscv64` có thể ra chậm hơn.

```bash
sudo snap install zalos
# Cấp quyền camera & micro cho cuộc gọi nếu chưa tự kết nối:
sudo snap connect zalos:camera
sudo snap connect zalos:audio-record
```

### NixOS / Nix
```bash
nix run github:cpfriend1721994/zalos
nix profile install github:cpfriend1721994/zalos
```

### AppImage (di động, glibc ≥ 2.35)
```bash
ARCH=$(uname -m)
URL=$(curl -fsSL https://api.github.com/repos/cpfriend1721994/zalos/releases/latest | grep -o "https://[^\"]*-${ARCH}\.AppImage" | head -1)
wget -O Zalos.AppImage "$URL"
chmod +x Zalos.AppImage
./Zalos.AppImage
```
AppImage (~37 MB) đóng gói sẵn runtime Qt 6.12.1 LTS biên dịch QML AOT, font emoji màu fallback và FFmpeg 9.1 LGPL tối giản — hoàn toàn không cần Qt hệ thống (chạy trơn tru trên Ubuntu 22.04+, Debian 12+, Fedora, openSUSE, Arch với `glibc ≥ 2.35`).

Ghi chú thêm về cách dùng AppImage (sandbox Firejail, cập nhật bằng AppImageUpdate, tích hợp menu qua appimaged) có tại trang AppImage hub: https://appimage.github.io/Zalos/


### Tự build từ mã nguồn (các bản phân phối khác)
Với các bản phân phối chưa có gói native dựng sẵn, bạn có thể dùng **Snap** hoặc **AppImage** di động ở trên, hoặc **tự build từ mã nguồn**:

Quá trình build chạy trong container, nên chỉ cần `docker` (hoặc `podman`) kèm Compose và Git.

```bash
git clone https://github.com/cpfriend1721994/zalos.git
cd zalos

docker compose run --rm build
docker compose run --rm test
docker compose run --rm gui-check
docker compose run --rm package-appimage
```

Tệp AppImage được ghi vào `dist/`. Các gói `.deb`, `.rpm`, `.pkg.tar.zst`, Snap và Nix do CI build khi đẩy tag phiên bản. Xem [CONTRIBUTING.md](CONTRIBUTING.md) để biết quy trình đóng góp.


---

## 🧩 Thành phần bên thứ ba

* Qt 6.12.1 LTS ([LGPLv3](https://www.gnu.org/licenses/lgpl-3.0.html)): đóng gói sẵn trong AppImage, `.deb`, `.rpm` và `.pkg.tar.zst`; mã nguồn tại https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/ (xem [Qt và FFmpeg: thay thế thư viện](#qt-và-ffmpeg-thay-thế-thư-viện))
* FFmpeg 9.1 bản rút gọn ([LGPL](https://ffmpeg.org/legal.html)): nạp lúc cần để giải mã giọng nói/video và ghi âm AAC; mã nguồn tại https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
* miniaudio 0.11.26 ([MIT-0 / Public Domain](https://github.com/mackron/miniaudio/blob/master/LICENSE)): thư viện header phát và thu âm thanh (`third_party/miniaudio/`)
* OpenSSL 3 ([Apache License 2.0](https://www.openssl.org/source/license.html)): thư viện hệ thống, nạp lúc chạy
* zlib ([zlib License](https://zlib.net/zlib_license.html)): thư viện hệ thống
* libcurl ([curl License](https://curl.se/docs/copyright.html)): tải ảnh, tệp và bản xem trước liên kết; thư viện hệ thống, nạp lúc chạy (Snap có sẵn)
* SQLite 3.55.0 ([public domain](https://sqlite.org/copyright.html)): cơ sở dữ liệu tin nhắn cục bộ, nhúng tĩnh trong `zalos`, có FTS5 để tìm kiếm (bỏ FTS3/FTS4, R*Tree và Geopoly)
* XZ Utils / liblzma ([public domain](https://tukaani.org/xz/)): thư viện hệ thống
* Zstandard ([BSD 3-Clause](https://github.com/facebook/zstd/blob/dev/LICENSE)): thư viện hệ thống, giải nén dữ liệu đồng bộ lịch sử từ điện thoại và nén dữ liệu tin nhắn ngoại tuyến
* Opus 1.6.1 ([BSD 3-Clause](https://opus-codec.org/license/)): âm thanh cuộc gọi, đóng gói sẵn trong `zalos-call-audio` (`engines/zcall-cpp/third_party/opus`)
* mimalloc 3.7.3 ([MIT](https://github.com/microsoft/mimalloc/blob/main/LICENSE)): trình cấp phát bộ nhớ, nhúng tĩnh vào `zalos` (`third_party/mimalloc/`)
* yyjson 0.13.0 ([MIT](https://github.com/ibireme/yyjson/blob/master/LICENSE)): bộ đọc JSON tốc độ cao cho sao lưu hàng loạt và manifest (`third_party/yyjson/`)
* ankerl::unordered_dense 5.5.0 ([MIT](https://github.com/martinus/unordered_dense/blob/main/LICENSE)): bảng băm phẳng cho chỉ mục nội bộ của các model (`third_party/unordered_dense/`)
* libjxl 0.13.0 ([BSD 3-Clause](https://github.com/libjxl/libjxl/blob/main/LICENSE)): đọc ảnh JPEG XL (`.jxl`); liên kết tĩnh vào plugin `kimg_jxl`
* KDE kimageformats 6.33.0, plugin JPEG XL `kimg_jxl` ([BSD 2-Clause](https://invent.kde.org/frameworks/kimageformats)): build với Qt 6.12.1, do Qt nạp khi đọc ảnh; là file thư viện JPEG XL duy nhất trong AppImage, `.deb`, `.rpm` và `.pkg.tar.zst`
* Thư viện phụ thuộc của libjxl: Highway ([Apache 2.0](https://github.com/google/highway/blob/master/LICENSE)), Brotli ([MIT](https://github.com/google/brotli/blob/master/LICENSE)), skcms ([BSD 3-Clause](https://github.com/google/skcms/blob/master/LICENSE)); Highway 1.4.0, Brotli 1.2.1 và skcms được build gộp vào plugin
* OpenH264 ([BSD 2-Clause](https://github.com/cisco/openh264/blob/master/LICENSE)): video cuộc gọi; không đóng gói trong `.deb`, `.rpm`, `.pkg.tar.zst` hay AppImage (dùng bản của hệ thống), còn Snap có sẵn `libopenh264-8`
* libpulse ([LGPL 2.1 trở lên](https://gitlab.freedesktop.org/pulseaudio/pulseaudio/-/blob/master/LICENSE)): thu và phát âm thanh, nạp động lúc chạy qua `miniaudio` (dự phòng ALSA) và bộ xử lý cuộc gọi
* Noto Sans ([SIL Open Font License 1.1](https://openfontlicense.org/)): font giao diện, `assets/fonts/`
* Twemoji ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)): hình emoji của font emoji màu dự phòng `assets/fonts/TwemojiMozilla.ttf` (Twemoji 17.0.3 từ jdecked/twemoji, COLR v0 dựng bằng công cụ twemoji-colr của Mozilla)
* ICU 73 (`libicu*.so.73`, do Qt 6.12.1 đóng gói): [Unicode-3.0 / giấy phép ICU](https://www.unicode.org/license.txt)
* libxcb, xcb-util và libXext (MIT): đi kèm Qt; gói `x86_64` kèm GLib 2.90.3 (`libglib-2.0`, `libgthread-2.0`, LGPL-2.1 trở lên)
* Danh sách đầy đủ thành phần bên thứ ba, phiên bản và toàn văn giấy phép: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) (bản tiếng Anh). Toàn văn giấy phép được cài vào `/usr/share/licenses/zalos/`.

### Qt và FFmpeg: thay thế thư viện

Qt 6.12.1 và FFmpeg 9.1 là thư viện LGPL. Đây là các file thư viện dùng chung riêng biệt, nên bạn có thể thay bằng bản tự build của đúng phiên bản (Qt 6.12.x, FFmpeg ABI 9). Mã QML biên dịch AOT phụ thuộc phiên bản minor của Qt, nên bản thay thế phải là Qt 6.12.x.

* `.deb`: thư viện nằm ở `/usr/lib/zalos/qt6/lib/`, plugin ở `/usr/lib/zalos/qt6/plugins/` (cần quyền root để ghi)
* `.rpm`: thư viện nằm ở `/usr/lib64/zalos/qt6/lib/`
* `.pkg.tar.zst` (Arch): thư viện nằm ở `/usr/lib/zalos/qt6/lib/`
* AppImage: chạy `./Zalos-<phiên-bản>-x86_64.AppImage --appimage-extract`, thay các file trong `squashfs-root/usr/lib/qt6-fallback/lib/`, rồi khởi động bằng `squashfs-root/AppRun`

Mã nguồn: [Qt 6.12.1](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/) và [FFmpeg 9.1](https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz).

## 🤝 Đóng góp

Rất hoan nghênh đóng góp. Vui lòng đọc [Hướng dẫn đóng góp](CONTRIBUTING.md) và
[Quy tắc ứng xử](CODE_OF_CONDUCT.md) trước khi mở pull request.

---

## 📄 Giấy phép

Phát hành theo **Giấy phép MIT**. Xem [LICENSE](LICENSE).
