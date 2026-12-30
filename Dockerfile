# syntax=docker/dockerfile:1
ARG FEDORA_VERSION=44
FROM docker.io/library/fedora:${FEDORA_VERSION}

ARG TARGETARCH

LABEL maintainer="Zalos Developers"
LABEL description="Containerized Qt 6.12.1 development and packaging environment (Fedora 44 base) for Zalos"

ENV QT_QPA_PLATFORM=offscreen

RUN --mount=type=cache,target=/var/cache/libdnf5,sharing=locked \
    --mount=type=cache,target=/var/cache/dnf,sharing=locked \
    dnf install -y \
    --setopt=install_weak_deps=False \
    --setopt=tsflags=nodocs \
    --setopt=keepcache=1 \
    gcc-c++ \
    make \
    cmake \
    ninja-build \
    mold \
    git \
    curl \
    tar \
    gzip \
    xz \
    file \
    binutils \
    patchelf \
    python3 \
    python3-pip \
    p7zip \
    pkgconf-pkg-config \
    mesa-libGL-devel \
    mesa-libEGL-devel \
    libxkbcommon-devel \
    libxkbcommon-x11-devel \
    wayland-devel \
    dbus-devel \
    fontconfig-devel \
    freetype-devel \
    libxcb-devel \
    xcb-util-cursor \
    xcb-util-wm \
    xcb-util-image \
    xcb-util-keysyms \
    xcb-util-renderutil \
    openh264-devel \
    openssl-devel \
    xz-devel \
    zlib-ng-compat-devel \
    libzstd-devel \
    pulseaudio-libs \
    libva \
    libXrandr \
    rpm-build \
    rpmdevtools \
    desktop-file-utils \
    librsvg2-tools \
    xorg-x11-server-Xvfb \
    dbus-daemon \
    dejavu-sans-fonts \
    dejavu-sans-mono-fonts \
    dejavu-serif-fonts \
    mesa-dri-drivers

RUN pip3 install --no-cache-dir aqtinstall==3.3.0 \
    && ARCH_EFF="${TARGETARCH:-$(uname -m)}" \
    && if [ "${ARCH_EFF}" = "arm64" ] || [ "${ARCH_EFF}" = "aarch64" ]; then \
         aqt install-qt linux_arm64 desktop 6.12.1 linux_gcc_arm64 -O /opt/qt \
           -m qtimageformats qtshadertools; \
       else \
         aqt install-qt linux desktop 6.12.1 linux_gcc_64 -O /opt/qt \
           -m qtimageformats qtshadertools; \
       fi \
    && ln -sfn /opt/qt/6.12.1/gcc_* /opt/qt6

RUN curl -fsSL https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz -o /tmp/ffmpeg.tar.xz \
    && echo "1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433  /tmp/ffmpeg.tar.xz" | sha256sum -c - \
    && mkdir -p /tmp/ff-src && tar -xf /tmp/ffmpeg.tar.xz -C /tmp/ff-src --strip-components=1 \
    && cd /tmp/ff-src \
    && ./configure --prefix=/tmp/ff-out \
        --disable-everything --disable-programs --disable-doc \
        --disable-avdevice --disable-avfilter \
        --disable-x86asm --disable-autodetect --enable-zlib \
        --enable-shared --disable-static --enable-small \
        --enable-swresample --enable-swscale \
        --enable-protocol=file,pipe,data \
        --enable-demuxer=mov,matroska,ogg,wav,mp3,aac,flac,image2 \
        --enable-muxer=mp4,ipod,ogg,wav,adts \
        --enable-decoder=aac,opus,vorbis,mp3,mp3float,flac,pcm_s16le,pcm_f32le,pcm_s16be,pcm_u8,h264,vp8,vp9,mjpeg,png,webp \
        --enable-encoder=aac,opus,pcm_s16le \
        --enable-parser=aac,opus,vorbis,mpegaudio,h264,vp8,vp9,mjpeg \
        --enable-bsf=aac_adtstoasc \
    && make -j"$(nproc)" && make install-libs install-headers \
    && mkdir -p /opt/ffmpeg/include /opt/ffmpeg/lib \
    && cp -a /tmp/ff-out/include/* /opt/ffmpeg/include/ \
    && cp -a /tmp/ff-out/lib/libav*.so* /tmp/ff-out/lib/libsw*.so* /opt/ffmpeg/lib/ \
    && ! LD_LIBRARY_PATH=/opt/ffmpeg/lib ldd -r /opt/ffmpeg/lib/libavcodec.so.63 2>&1 | grep -qE "not found|undefined symbol" \
    && ! LD_LIBRARY_PATH=/opt/ffmpeg/lib ldd -r /opt/ffmpeg/lib/libavformat.so.63 2>&1 | grep -qE "not found|undefined symbol" \
    && rm -rf /tmp/ffmpeg.tar.xz /tmp/ff-src /tmp/ff-out

RUN pip3 uninstall -y aqtinstall

COPY engines/zcall-cpp/third_party/opus /tmp/opus-src
RUN cmake -G Ninja -S /tmp/opus-src -B /tmp/opus-build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DOPUS_BUILD_SHARED_LIBRARY=OFF \
        -DOPUS_BUILD_PROGRAMS=OFF \
        -DOPUS_BUILD_TESTING=OFF \
        -DOPUS_INSTALL_PKG_CONFIG_MODULE=OFF \
        -DOPUS_INSTALL_CMAKE_CONFIG_MODULE=OFF \
        -DOPUS_DRED=OFF \
        -DOPUS_OSCE=OFF \
    && cmake --build /tmp/opus-build --parallel "$(nproc)" \
    && install -D -m 0644 /tmp/opus-build/libopus.a /opt/opus/libopus.a \
    && rm -rf /tmp/opus-src /tmp/opus-build

COPY packaging/common/build-libjxl.sh /tmp/build-libjxl.sh
COPY packaging/common/kimageformats-jxl-decode-only.patch /tmp/kimageformats-jxl-decode-only.patch
RUN curl -fsSL https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-linux-x86_64.tar.gz -o /tmp/cmake.tar.gz \
    && echo "5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf  /tmp/cmake.tar.gz" | sha256sum -c - \
    && mkdir -p /opt/cmake331 && tar -xzf /tmp/cmake.tar.gz -C /opt/cmake331 --strip-components=1 \
    && rm -f /tmp/cmake.tar.gz
RUN bash /tmp/build-libjxl.sh \
    && export PATH=/opt/cmake331/bin:$PATH \
    && curl -fsSL https://download.kde.org/stable/frameworks/6.33/extra-cmake-modules-6.33.0.tar.xz -o /tmp/ecm.tar.xz \
    && echo "fac715dbed88a9faa8ca0c43d7c2fc83d748707a5038178c472ed469cef6fd12  /tmp/ecm.tar.xz" | sha256sum -c - \
    && tar -xJf /tmp/ecm.tar.xz -C /tmp \
    && cmake -G Ninja -S /tmp/extra-cmake-modules-6.33.0 -B /tmp/ecm-build -DCMAKE_INSTALL_PREFIX=/opt/kde6 -DBUILD_TESTING=OFF -DBUILD_HTML_DOCS=OFF -DBUILD_MAN_DOCS=OFF -DBUILD_QTHELP_DOCS=OFF \
    && cmake --install /tmp/ecm-build \
    && curl -fsSL https://download.kde.org/stable/frameworks/6.33/kimageformats-6.33.0.tar.xz -o /tmp/kimageformats.tar.xz \
    && echo "e6d25e98bf638b709671d1668daf117b6217ea653147f863954edef1f93a1f03  /tmp/kimageformats.tar.xz" | sha256sum -c - \
    && tar -xJf /tmp/kimageformats.tar.xz -C /tmp \
    && patch -d /tmp/kimageformats-6.33.0 -p1 < /tmp/kimageformats-jxl-decode-only.patch \
    && PKG_CONFIG_PATH=/opt/jxl/lib/pkgconfig:/opt/jxl-deps/lib/pkgconfig cmake -G Ninja -S /tmp/kimageformats-6.33.0 -B /tmp/kif-build -DCMAKE_PREFIX_PATH="/opt/qt6;/opt/kde6" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DKIMAGEFORMATS_JXL=ON -DCMAKE_MODULE_LINKER_FLAGS="-Wl,--gc-sections -Wl,--as-needed" -DCMAKE_SHARED_LINKER_FLAGS="-Wl,--gc-sections -Wl,--as-needed" \
    && cmake --build /tmp/kif-build --target kimg_jxl --parallel "$(nproc)" \
    && JXL_PLUGIN="$(find /tmp/kif-build -name kimg_jxl.so -type f | head -n 1)" \
    && test -n "${JXL_PLUGIN}" \
    && ! LD_LIBRARY_PATH=/opt/qt6/lib ldd "${JXL_PLUGIN}" | grep -q 'not found' \
    && install -m 0755 "${JXL_PLUGIN}" /opt/qt6/plugins/imageformats/kimg_jxl.so \
    && ! LD_LIBRARY_PATH=/opt/qt6/lib ldd "${JXL_PLUGIN}" | grep -q 'libjxl\|lcms' \
    && ! nm -C "${JXL_PLUGIN}" | grep -q 'JxlEncoder' \
    && rm -rf /tmp/build-libjxl.sh /opt/jxl /opt/jxl-deps /tmp/ecm.tar.xz /tmp/extra-cmake-modules-6.33.0 /tmp/ecm-build /tmp/kimageformats.tar.xz /tmp/kimageformats-6.33.0 /tmp/kif-build

ENV QT_ROOT=/opt/qt6
ENV Qt6_DIR=/opt/qt6/lib/cmake/Qt6
ENV CMAKE_PREFIX_PATH=/opt/qt6
ENV PATH="/opt/qt6/bin:${PATH}"
ENV LD_LIBRARY_PATH="/opt/qt6/lib"
ENV ZALOS_OPUS_PREBUILT_LIB="/opt/opus/libopus.a"
ENV ZALOS_FFMPEG_ROOT="/opt/ffmpeg"
ENV ZALOS_FFMPEG_INCLUDE_DIR="/opt/ffmpeg/include"

WORKDIR /workspace

CMD ["/bin/bash"]
