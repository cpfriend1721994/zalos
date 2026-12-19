#pragma once

#include <optional>

#include <QByteArray>
#include <QByteArrayView>
#include <QList>
#include <QPair>
#include <QString>
#include <QUrl>

namespace Zalos::Core::Network::WsHandshake {

using Headers = QList<QPair<QByteArray, QByteArray>>;

enum class Status { Incomplete, Ok, Rejected, Invalid };

struct Result {
    Status status{Status::Incomplete};
    qsizetype consumed{0};
    QString error;
};

constexpr qsizetype kMaxResponseHeaderBytes = 16 * 1024;

QByteArray makeKey();
QByteArray acceptKeyFor(QByteArrayView key);
std::optional<QByteArray> buildRequest(const QUrl& url, const Headers& headers, QByteArrayView origin,
                                       QByteArrayView key);
Result parseResponse(QByteArrayView buffer, QByteArrayView key);

}
