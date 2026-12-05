#pragma once

#include <QByteArray>
#include <QString>

namespace Zalos::Core::Network::VietQr {

QString crc16Ccitt(const QByteArray& data);
QString buildBankPayload(int bin, const QString& account, const QString& holder, qint64 amount, const QString& purpose);

}
