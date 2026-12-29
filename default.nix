{ pkgs ? import <nixpkgs> {} }:

pkgs.stdenv.mkDerivation rec {
  pname = "zalos";
  version = "1.8.1";

  src = pkgs.lib.cleanSourceWith {
    src = pkgs.lib.fileset.toSource {
      root = ./.;
      fileset = pkgs.lib.fileset.unions [ ./CMakeLists.txt ./LICENSE ./THIRD_PARTY_NOTICES.md ./licenses ./src ./engines ./third_party ./assets ./tests ];
    };
    filter = path: type:
      let
        base = baseNameOf (toString path);
        privateDirs = [ "build" "build-appimage" "dist" ".git" ".cache" ".config" ".local" ".flatpak-builder" ".agents" "__pycache__" ];
      in
      !(type == "directory" && (builtins.elem base privateDirs || pkgs.lib.hasPrefix "build-" base || pkgs.lib.hasPrefix "dist-" base)) &&
      !(type == "regular" && (base == "zsess.json" || base == "AGENTS.md" || base == "CLAUDE.md" || base == "GEMINI.md" || pkgs.lib.hasSuffix ".png" base && pkgs.lib.hasPrefix "zalos_" base)) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".AppImage" base) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".deb" base) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".rpm" base) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".flatpak" base) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".tar.gz" base) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".zsync" base) &&
      !(type == "regular" && pkgs.lib.hasSuffix ".session.json" base);
  };

  nativeBuildInputs = with pkgs; [
    cmake
    ninja
    mold
    pkg-config
    qt6.wrapQtAppsHook
  ];

  buildInputs = with pkgs; [
    qt6.qtbase
    qt6.qtdeclarative
    qt6.qtsvg
    qt6.qtimageformats
    qt6.qtwayland
    ffmpeg
    zlib
    openssl
    xz
    zstd
    openh264
    libopus
    yyjson
  ];

  qtWrapperArgs = [
    "--set-default ZALOS_OPENH264 ${pkgs.openh264}/lib/libopenh264.so"
    "--set-default ZALOS_FFMPEG_ROOT ${pkgs.lib.getLib pkgs.ffmpeg}"
    "--prefix PATH : ${pkgs.lib.makeBinPath [ pkgs.pulseaudio ]}"
    "--prefix LD_LIBRARY_PATH : ${pkgs.lib.makeLibraryPath [ pkgs.libpulseaudio pkgs.curl pkgs.ffmpeg ]}"
  ];

  cmakeFlags = [
    "-DCMAKE_BUILD_TYPE=Release"
    "-DBUILD_TESTING=OFF"
    "-DZALOS_QML_AOT=ON"
    "-DZALOS_SYSTEM_OPUS=ON"
    "-DZALOS_SYSTEM_YYJSON=ON"
  ];

  meta = with pkgs.lib; {
    description = "Native Qt6 (C++/QML) messaging client for Zalo on Linux";
    homepage = "https://github.com/cpfriend1721994/zalos";
    license = with licenses; [ mit bsd2 bsd3 asl20 ofl lgpl21Plus lgpl3Only ];
    platforms = platforms.linux;
    mainProgram = "zalos";
  };
}

