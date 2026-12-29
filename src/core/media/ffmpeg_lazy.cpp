#include "ffmpeg_lazy.h"
#include "core/base/dynlib.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QStringList>

namespace Zalos::Core::Media {

namespace {

struct FFmpegLibs {
    Base::DynLib util;
    Base::DynLib swr;
    Base::DynLib sws;
    Base::DynLib codec;
    Base::DynLib format;
};

FFmpegLibs& loadedLibs() {
    static FFmpegLibs libs;
    return libs;
}

QStringList searchDirs() {
    QStringList dirs;
    const QString appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        dirs << QDir(appDir).filePath(QStringLiteral("../lib/qt6-fallback/lib"));
        dirs << QDir(appDir).filePath(QStringLiteral("../lib/zalos/qt6/lib"));
        dirs << QDir(appDir).filePath(QStringLiteral("../lib64/zalos/qt6/lib"));
        dirs << QDir(appDir).filePath(QStringLiteral("../lib"));
    }
    const QString envRoot = qEnvironmentVariable("ZALOS_FFMPEG_ROOT");
    if (!envRoot.isEmpty()) dirs << QDir(envRoot).filePath(QStringLiteral("lib"));
    dirs << QStringLiteral("/opt/ffmpeg/lib");
    dirs << QStringLiteral("/opt/qt6/lib");
    return dirs;
}

bool openLib(Base::DynLib& lib, const char* const* names) {
    const QStringList dirs = searchDirs();
    for (int i = 0; names[i] != nullptr; ++i) {
        for (const QString& dir : dirs) {
            const QString path = QDir(dir).filePath(QString::fromLatin1(names[i]));
            if (!QFileInfo::exists(path)) continue;
            if (lib.open(path.toUtf8().constData(), true, false)) return true;
        }
    }
    for (int i = 0; names[i] != nullptr; ++i) {
        if (lib.open(names[i], true, false)) return true;
    }
    return false;
}

FFmpegApi loadOnce() {
    FFmpegApi api;
#if defined(Q_OS_MACOS)
    static const char* const kUtilNames[] = {"libavutil." AV_STRINGIFY(LIBAVUTIL_VERSION_MAJOR) ".dylib", "libavutil.61.dylib", "libavutil.60.dylib", "libavutil.59.dylib", "libavutil.dylib", nullptr};
    static const char* const kSwrNames[] = {"libswresample." AV_STRINGIFY(LIBSWRESAMPLE_VERSION_MAJOR) ".dylib", "libswresample.7.dylib", "libswresample.6.dylib", "libswresample.5.dylib", "libswresample.dylib", nullptr};
    static const char* const kSwsNames[] = {"libswscale." AV_STRINGIFY(LIBSWSCALE_VERSION_MAJOR) ".dylib", "libswscale.10.dylib", "libswscale.9.dylib", "libswscale.8.dylib", "libswscale.dylib", nullptr};
    static const char* const kCodecNames[] = {"libavcodec." AV_STRINGIFY(LIBAVCODEC_VERSION_MAJOR) ".dylib", "libavcodec.63.dylib", "libavcodec.62.dylib", "libavcodec.61.dylib", "libavcodec.dylib", nullptr};
    static const char* const kFormatNames[] = {"libavformat." AV_STRINGIFY(LIBAVFORMAT_VERSION_MAJOR) ".dylib", "libavformat.63.dylib", "libavformat.62.dylib", "libavformat.61.dylib", "libavformat.dylib", nullptr};
#elif defined(Q_OS_WIN)
    static const char* const kUtilNames[] = {"avutil-" AV_STRINGIFY(LIBAVUTIL_VERSION_MAJOR) ".dll", "avutil-61.dll", "avutil-60.dll", "avutil-59.dll", "avutil.dll", nullptr};
    static const char* const kSwrNames[] = {"swresample-" AV_STRINGIFY(LIBSWRESAMPLE_VERSION_MAJOR) ".dll", "swresample-7.dll", "swresample-6.dll", "swresample-5.dll", "swresample.dll", nullptr};
    static const char* const kSwsNames[] = {"swscale-" AV_STRINGIFY(LIBSWSCALE_VERSION_MAJOR) ".dll", "swscale-10.dll", "swscale-9.dll", "swscale-8.dll", "swscale.dll", nullptr};
    static const char* const kCodecNames[] = {"avcodec-" AV_STRINGIFY(LIBAVCODEC_VERSION_MAJOR) ".dll", "avcodec-63.dll", "avcodec-62.dll", "avcodec-61.dll", "avcodec.dll", nullptr};
    static const char* const kFormatNames[] = {"avformat-" AV_STRINGIFY(LIBAVFORMAT_VERSION_MAJOR) ".dll", "avformat-63.dll", "avformat-62.dll", "avformat-61.dll", "avformat.dll", nullptr};
#else
    static const char* const kUtilNames[] = {"libavutil.so." AV_STRINGIFY(LIBAVUTIL_VERSION_MAJOR), "libavutil.so.61", "libavutil.so.60", "libavutil.so.59", "libavutil.so", nullptr};
    static const char* const kSwrNames[] = {"libswresample.so." AV_STRINGIFY(LIBSWRESAMPLE_VERSION_MAJOR), "libswresample.so.7", "libswresample.so.6", "libswresample.so.5", "libswresample.so", nullptr};
    static const char* const kSwsNames[] = {"libswscale.so." AV_STRINGIFY(LIBSWSCALE_VERSION_MAJOR), "libswscale.so.10", "libswscale.so.9", "libswscale.so.8", "libswscale.so", nullptr};
    static const char* const kCodecNames[] = {"libavcodec.so." AV_STRINGIFY(LIBAVCODEC_VERSION_MAJOR), "libavcodec.so.63", "libavcodec.so.62", "libavcodec.so.61", "libavcodec.so", nullptr};
    static const char* const kFormatNames[] = {"libavformat.so." AV_STRINGIFY(LIBAVFORMAT_VERSION_MAJOR), "libavformat.so.63", "libavformat.so.62", "libavformat.so.61", "libavformat.so", nullptr};
#endif

    FFmpegLibs& libs = loadedLibs();
    if (!openLib(libs.util, kUtilNames) || !openLib(libs.swr, kSwrNames) || !openLib(libs.sws, kSwsNames)
        || !openLib(libs.codec, kCodecNames) || !openLib(libs.format, kFormatNames)) {
        api.error = QStringLiteral("ffmpeg_missing");
        return api;
    }

    bool ok = true;
    ok = ok && libs.format.bind("avformat_alloc_context", api.avformat_alloc_context);
    ok = ok && libs.format.bind("avformat_alloc_output_context2", api.avformat_alloc_output_context2);
    ok = ok && libs.format.bind("avformat_free_context", api.avformat_free_context);
    ok = ok && libs.format.bind("avformat_open_input", api.avformat_open_input);
    ok = ok && libs.format.bind("avformat_close_input", api.avformat_close_input);
    ok = ok && libs.format.bind("avformat_find_stream_info", api.avformat_find_stream_info);
    ok = ok && libs.format.bind("avformat_new_stream", api.avformat_new_stream);
    ok = ok && libs.format.bind("avformat_write_header", api.avformat_write_header);
    ok = ok && libs.format.bind("av_write_trailer", api.av_write_trailer);
    ok = ok && libs.format.bind("av_interleaved_write_frame", api.av_interleaved_write_frame);
    ok = ok && libs.format.bind("av_read_frame", api.av_read_frame);
    ok = ok && libs.format.bind("av_seek_frame", api.av_seek_frame);
    ok = ok && libs.format.bind("av_find_best_stream", api.av_find_best_stream);
    ok = ok && libs.format.bind("avio_alloc_context", api.avio_alloc_context);
    ok = ok && libs.format.bind("avio_context_free", api.avio_context_free);
    ok = ok && libs.format.bind("avio_open", api.avio_open);
    ok = ok && libs.format.bind("avio_closep", api.avio_closep);

    ok = ok && libs.codec.bind("avcodec_find_decoder", api.avcodec_find_decoder);
    ok = ok && libs.codec.bind("avcodec_find_encoder", api.avcodec_find_encoder);
    ok = ok && libs.codec.bind("avcodec_alloc_context3", api.avcodec_alloc_context3);
    ok = ok && libs.codec.bind("avcodec_free_context", api.avcodec_free_context);
    ok = ok && libs.codec.bind("avcodec_parameters_to_context", api.avcodec_parameters_to_context);
    ok = ok && libs.codec.bind("avcodec_parameters_from_context", api.avcodec_parameters_from_context);
    ok = ok && libs.codec.bind("avcodec_open2", api.avcodec_open2);
    ok = ok && libs.codec.bind("avcodec_send_packet", api.avcodec_send_packet);
    ok = ok && libs.codec.bind("avcodec_receive_frame", api.avcodec_receive_frame);
    ok = ok && libs.codec.bind("avcodec_send_frame", api.avcodec_send_frame);
    ok = ok && libs.codec.bind("avcodec_receive_packet", api.avcodec_receive_packet);
    ok = ok && libs.codec.bind("avcodec_flush_buffers", api.avcodec_flush_buffers);
    ok = ok && libs.codec.bind("av_packet_alloc", api.av_packet_alloc);
    ok = ok && libs.codec.bind("av_packet_free", api.av_packet_free);
    ok = ok && libs.codec.bind("av_packet_unref", api.av_packet_unref);
    ok = ok && libs.codec.bind("av_packet_move_ref", api.av_packet_move_ref);
    ok = ok && libs.codec.bind("av_packet_rescale_ts", api.av_packet_rescale_ts);

    ok = ok && libs.util.bind("av_frame_alloc", api.av_frame_alloc);
    ok = ok && libs.util.bind("av_frame_free", api.av_frame_free);
    ok = ok && libs.util.bind("av_frame_unref", api.av_frame_unref);
    ok = ok && libs.util.bind("av_frame_get_buffer", api.av_frame_get_buffer);
    ok = ok && libs.util.bind("av_frame_make_writable", api.av_frame_make_writable);
    libs.util.bind("av_frame_get_best_effort_timestamp", api.av_frame_get_best_effort_timestamp);
    ok = ok && libs.util.bind("av_malloc", api.av_malloc);
    ok = ok && libs.util.bind("av_free", api.av_free);
    ok = ok && libs.util.bind("av_channel_layout_default", api.av_channel_layout_default);
    ok = ok && libs.util.bind("av_channel_layout_uninit", api.av_channel_layout_uninit);
    ok = ok && libs.util.bind("av_channel_layout_copy", api.av_channel_layout_copy);
    ok = ok && libs.util.bind("av_rescale_q", api.av_rescale_q);
    ok = ok && libs.util.bind("av_strerror", api.av_strerror);
    ok = ok && libs.util.bind("av_dict_set", api.av_dict_set);
    ok = ok && libs.util.bind("av_dict_free", api.av_dict_free);

    ok = ok && libs.swr.bind("swr_alloc_set_opts2", api.swr_alloc_set_opts2);
    ok = ok && libs.swr.bind("swr_init", api.swr_init);
    ok = ok && libs.swr.bind("swr_free", api.swr_free);
    ok = ok && libs.swr.bind("swr_convert", api.swr_convert);
    ok = ok && libs.swr.bind("swr_get_delay", api.swr_get_delay);

    ok = ok && libs.sws.bind("sws_getContext", api.sws_getContext);
    ok = ok && libs.sws.bind("sws_freeContext", api.sws_freeContext);
    ok = ok && libs.sws.bind("sws_scale", api.sws_scale);

    if (!ok) {
        api.error = QStringLiteral("ffmpeg_symbols_missing");
        return api;
    }
    api.loaded = true;
    return api;
}

}

const FFmpegApi& loadFFmpeg() {
    static QMutex mutex;
    static FFmpegApi api;
    static bool attempted = false;
    QMutexLocker lock(&mutex);
    if (!attempted) {
        attempted = true;
        api = loadOnce();
    }
    return api;
}

bool ffmpegAvailable() {
    if (qEnvironmentVariableIsSet("ZALOS_NO_MULTIMEDIA")) return false;
    return loadFFmpeg().loaded;
}

}
