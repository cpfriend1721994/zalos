#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

namespace Zalos::Core::Network::Curl {

struct Transfer {
    QByteArray url;
    QByteArray proxy;
    bool headOnly{false};
    bool decodeContent{true};
    QList<QByteArray> headers;
    int connectTimeoutMs{60000};
    int stallTimeoutMs{0};
};

struct Callbacks {
    std::function<void(const QByteArray& line)> headerLine;
    std::function<bool(const char* data, qsizetype size)> data;
    std::function<bool()> cancelled;
};

struct Result {
    int code{0};
    int httpStatus{0};
    QString message;
};

enum Code : int {
    Ok = 0,
    UnsupportedProtocol = 1,
    UrlMalformat = 3,
    CouldntResolveProxy = 5,
    CouldntResolveHost = 6,
    CouldntConnect = 7,
    Http2 = 16,
    PartialFile = 18,
    WriteError = 23,
    OperationTimedOut = 28,
    SslConnectError = 35,
    AbortedByCallback = 42,
    TooManyRedirects = 47,
    UnknownOption = 48,
    GotNothing = 52,
    SslEngineNotFound = 53,
    SendError = 55,
    RecvError = 56,
    SslCertProblem = 58,
    SslCipher = 59,
    PeerFailedVerification = 60,
    BadContentEncoding = 61,
    SslCacertBadFile = 77,
    SslShutdownFailed = 80,
    SslCrlBadFile = 82,
    SslIssuerError = 83,
    SslPinnedPubKeyNotMatch = 90,
    SslInvalidCertStatus = 91,
    Http2Stream = 92,
};

bool available();
QString version();
QString unavailableReason();
Result perform(const Transfer& transfer, const Callbacks& callbacks);
void setDisabledForTesting(bool disabled);
void setIdleReleaseMsForTesting(int ms);
int idleReleasesForTesting();

}
