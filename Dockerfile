# syntax=docker/dockerfile:1
ARG FEDORA_VERSION=43
FROM docker.io/library/fedora:${FEDORA_VERSION}

ARG TARGETARCH

LABEL maintainer="Zalos Developers"
LABEL description="Containerized Qt 6.12.1 development and packaging environment (Fedora 43 base) for Zalos"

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
           -m qtimageformats qtmultimedia qtshadertools qtwebsockets; \
       else \
         aqt install-qt linux desktop 6.12.1 linux_gcc_64 -O /opt/qt \
           -m qtimageformats qtmultimedia qtshadertools qtwebsockets; \
       fi \
    && ln -sfn /opt/qt/6.12.1/gcc_* /opt/qt6

RUN curl -fsSL https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.xz -o /tmp/ffmpeg.tar.xz \
    && echo "8c3850283eb25fa026482078a04051e0be17347b09ef81a0849bec15a96e002e  /tmp/ffmpeg.tar.xz" | sha256sum -c - \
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
    && make -j"$(nproc)" && make install-libs \
    && rm -f /opt/qt6/lib/libav*.so* /opt/qt6/lib/libsw*.so* /opt/qt6/lib/libQt6FFmpegStub-*.so* \
    && cp -a /tmp/ff-out/lib/libav*.so* /tmp/ff-out/lib/libsw*.so* /opt/qt6/lib/ \
    && LDD_CHK="$(LD_LIBRARY_PATH=/opt/qt6/lib ldd -r /opt/qt6/plugins/multimedia/libffmpegmediaplugin.so 2>&1)" \
    && if printf '%s\n' "${LDD_CHK}" | grep -qE "not found|undefined symbol"; then printf '%s\n' "${LDD_CHK}" >&2; exit 1; fi \
    && rm -rf /tmp/ffmpeg.tar.xz /tmp/ff-src /tmp/ff-out

RUN aqt install-src linux 6.12.1 --archives qtbase -O /tmp/qt-src \
    && curl -fsSL https://www.sqlite.org/2026/sqlite-amalgamation-3540100.zip -o /tmp/sqlite-amalgamation.zip \
    && python3 -c "import zipfile,hashlib; z=zipfile.ZipFile('/tmp/sqlite-amalgamation.zip'); c=z.read('sqlite-amalgamation-3540100/sqlite3.c'); assert hashlib.sha3_256(c).hexdigest()=='e2b869d3003b33c942b7dd7063604fbc53553e1b66609570df39b9b7b558ee81', 'sqlite3.c SHA3-256 mismatch'; d='/tmp/qt-src/6.12.1/Src/qtbase/src/3rdparty/sqlite/'; open(d+'sqlite3.c','wb').write(c); open(d+'sqlite3.h','wb').write(z.read('sqlite-amalgamation-3540100/sqlite3.h'))" \
    && sed -i -e '/SQLITE_OMIT_COMPLETE/d' -e '/SQLITE_ENABLE_FTS3/d' -e '/SQLITE_ENABLE_FTS4/d' \
        -e '/SQLITE_ENABLE_GEOPOLY/d' -e '/SQLITE_ENABLE_RTREE/d' \
        /tmp/qt-src/6.12.1/Src/qtbase/src/plugins/sqldrivers/sqlite/CMakeLists.txt \
    && LD_LIBRARY_PATH=/opt/qt6/lib /opt/qt6/bin/qt-cmake -G Ninja \
        -S /tmp/qt-src/6.12.1/Src/qtbase/src/plugins/sqldrivers -B /tmp/qsql-build \
        -DCMAKE_BUILD_TYPE=Release -DFEATURE_system_sqlite=OFF \
        -DFEATURE_sql_odbc=OFF -DFEATURE_sql_psql=OFF -DFEATURE_sql_mysql=OFF -DFEATURE_sql_ibase=OFF \
        -DFEATURE_sql_oci=OFF -DFEATURE_sql_db2=OFF -DFEATURE_sql_mimer=OFF \
        "-DCMAKE_C_FLAGS=-ffunction-sections -fdata-sections -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_LIKE_DOESNT_MATCH_BLOBS -DSQLITE_MAX_EXPR_DEPTH=0 -DSQLITE_OMIT_DEPRECATED" \
        "-DCMAKE_MODULE_LINKER_FLAGS=-Wl,--gc-sections -Wl,-z,defs" \
    && LD_LIBRARY_PATH=/opt/qt6/lib cmake --build /tmp/qsql-build --parallel "$(nproc)" \
    && SQLITE_PLUGIN="$(find /tmp/qsql-build -name libqsqlite.so -type f | head -n 1)" \
    && test -n "${SQLITE_PLUGIN}" \
    && ! LD_LIBRARY_PATH=/opt/qt6/lib ldd "${SQLITE_PLUGIN}" | grep -q 'libsqlite3\.so' \
    && strings "${SQLITE_PLUGIN}" | grep -qx '3\.54\.1' \
    && strings "${SQLITE_PLUGIN}" | grep -q 'ENABLE_FTS5' \
    && ! strings "${SQLITE_PLUGIN}" | grep -q 'ENABLE_RTREE' \
    && strip --strip-unneeded "${SQLITE_PLUGIN}" \
    && install -m 0755 "${SQLITE_PLUGIN}" /opt/qt6/plugins/sqldrivers/libqsqlite.so \
    && pip3 uninstall -y aqtinstall \
    && rm -rf /tmp/qt-src /tmp/qsql-build /tmp/sqlite-amalgamation.zip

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
RUN bash /tmp/build-libjxl.sh \
    && curl -fsSL https://download.kde.org/stable/frameworks/6.24/extra-cmake-modules-6.24.0.tar.xz -o /tmp/ecm.tar.xz \
    && echo "8ef3f7e176588e099c02559d20ddf4fed0590f92c168f0bcc60a7e638ba1e6a3  /tmp/ecm.tar.xz" | sha256sum -c - \
    && tar -xJf /tmp/ecm.tar.xz -C /tmp \
    && cmake -G Ninja -S /tmp/extra-cmake-modules-6.24.0 -B /tmp/ecm-build -DCMAKE_INSTALL_PREFIX=/opt/kde6 -DBUILD_TESTING=OFF -DBUILD_HTML_DOCS=OFF -DBUILD_MAN_DOCS=OFF -DBUILD_QTHELP_DOCS=OFF \
    && cmake --install /tmp/ecm-build \
    && curl -fsSL https://download.kde.org/stable/frameworks/6.24/kimageformats-6.24.0.tar.xz -o /tmp/kimageformats.tar.xz \
    && echo "7e9d35863e2227e37623f390f0e53a216931cd17920582cfc8282a42e04f16e2  /tmp/kimageformats.tar.xz" | sha256sum -c - \
    && tar -xJf /tmp/kimageformats.tar.xz -C /tmp \
    && patch -d /tmp/kimageformats-6.24.0 -p1 < /tmp/kimageformats-jxl-decode-only.patch \
    && PKG_CONFIG_PATH=/opt/jxl/lib/pkgconfig:/opt/jxl-deps/lib/pkgconfig cmake -G Ninja -S /tmp/kimageformats-6.24.0 -B /tmp/kif-build -DCMAKE_PREFIX_PATH="/opt/qt6;/opt/kde6" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DKIMAGEFORMATS_JXL=ON -DCMAKE_MODULE_LINKER_FLAGS="-Wl,--gc-sections -Wl,--as-needed" -DCMAKE_SHARED_LINKER_FLAGS="-Wl,--gc-sections -Wl,--as-needed" \
    && cmake --build /tmp/kif-build --target kimg_jxl --parallel "$(nproc)" \
    && JXL_PLUGIN="$(find /tmp/kif-build -name kimg_jxl.so -type f | head -n 1)" \
    && test -n "${JXL_PLUGIN}" \
    && ! LD_LIBRARY_PATH=/opt/qt6/lib ldd "${JXL_PLUGIN}" | grep -q 'not found' \
    && install -m 0755 "${JXL_PLUGIN}" /opt/qt6/plugins/imageformats/kimg_jxl.so \
    && ! LD_LIBRARY_PATH=/opt/qt6/lib ldd "${JXL_PLUGIN}" | grep -q 'libjxl\|lcms' \
    && ! nm -C "${JXL_PLUGIN}" | grep -q 'JxlEncoder' \
    && rm -rf /tmp/build-libjxl.sh /opt/jxl /opt/jxl-deps /tmp/ecm.tar.xz /tmp/extra-cmake-modules-6.24.0 /tmp/ecm-build /tmp/kimageformats.tar.xz /tmp/kimageformats-6.24.0 /tmp/kif-build

ENV QT_ROOT=/opt/qt6
ENV Qt6_DIR=/opt/qt6/lib/cmake/Qt6
ENV CMAKE_PREFIX_PATH=/opt/qt6
ENV PATH="/opt/qt6/bin:${PATH}"
ENV LD_LIBRARY_PATH="/opt/qt6/lib"
ENV ZALOS_OPUS_PREBUILT_LIB="/opt/opus/libopus.a"

WORKDIR /workspace

CMD ["/bin/bash"]
