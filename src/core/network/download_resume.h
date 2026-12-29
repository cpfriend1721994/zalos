#pragma once

#include <QByteArray>
#include <QList>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <algorithm>

namespace Zalos::Core::Network::DownloadResume {

constexpr int kMaxResumes = 3;

struct Head {
    int status{0};
    QByteArray contentLength{};
    QByteArray contentEncoding{};
    QByteArray acceptRanges{};
    QByteArray etag{};
    QByteArray contentRange{};
};

enum class Answer { Continue, Restart, Refuse };

inline Head headOf(const QNetworkReply& reply) {
    return Head{reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                reply.rawHeader("Content-Length"),
                reply.rawHeader("Content-Encoding"),
                reply.rawHeader("Accept-Ranges"),
                reply.rawHeader("ETag"),
                reply.rawHeader("Content-Range")};
}

inline bool isEncoded(const Head& head) {
    const QByteArray encoding = head.contentEncoding.trimmed().toLower();
    return !encoding.isEmpty() && encoding != "identity";
}

inline qint64 announcedLength(const Head& head) {
    if (isEncoded(head)) return -1;
    bool ok = false;
    const qint64 length = head.contentLength.trimmed().toLongLong(&ok);
    return ok && length >= 0 ? length : -1;
}

inline bool isStrongTag(const QByteArray& tag) {
    if (tag.size() < 2 || !tag.startsWith('"') || !tag.endsWith('"')) return false;
    return std::all_of(tag.cbegin() + 1, tag.cend() - 1, [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte > 0x20 && byte != '"' && byte != 0x7f;
    });
}

inline QByteArray resumableTag(const Head& head) {
    if (head.status != 200 || announcedLength(head) <= 0) return {};
    const QList<QByteArray> units = head.acceptRanges.toLower().split(',');
    const bool byBytes = std::any_of(units.cbegin(), units.cend(), [](const QByteArray& unit) { return unit.trimmed() == "bytes"; });
    const QByteArray tag = head.etag.trimmed();
    return byBytes && isStrongTag(tag) ? tag : QByteArray();
}

inline Answer answerOf(const Head& head, const QByteArray& etag, qint64 received, qint64 total) {
    if (isEncoded(head)) return Answer::Refuse;
    if (head.status == 200) return Answer::Restart;
    if (head.status != 206 || etag.isEmpty() || head.etag.trimmed() != etag) return Answer::Refuse;
    const QByteArray expected = "bytes " + QByteArray::number(received) + '-' + QByteArray::number(total - 1) + '/'
                                + QByteArray::number(total);
    return head.contentRange.trimmed().toLower() == expected ? Answer::Continue : Answer::Refuse;
}

inline QNetworkRequest requestFrom(const QNetworkRequest& answered, const QByteArray& etag, qint64 received) {
    QNetworkRequest request(answered);
    request.setRawHeader("Range", "bytes=" + QByteArray::number(received) + '-');
    request.setRawHeader("If-Range", etag);
    request.setRawHeader("Accept-Encoding", "identity");
    return request;
}

inline bool isTransient(QNetworkReply::NetworkError error) {
    switch (error) {
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::TimeoutError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::UnknownNetworkError:
    case QNetworkReply::ProxyConnectionRefusedError:
    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::ProxyTimeoutError:
        return true;
    default:
        return false;
    }
}

inline int delayMs(int resumesDone) {
    return 1000 << resumesDone;
}

}
