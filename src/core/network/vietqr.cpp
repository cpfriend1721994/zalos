#include "vietqr.h"

namespace Zalos::Core::Network::VietQr {

namespace {

QString field(const char* id, const QString& value) {
    if (value.size() > 99) return {};
    return QLatin1String(id) + QStringLiteral("%1").arg(value.size(), 2, 10, QLatin1Char('0')) + value;
}

QString asciiText(const QString& text, int maxLen) {
    const QString upper = text.normalized(QString::NormalizationForm_D).toUpper();
    QString out;
    for (const QChar ch : upper) {
        if (ch.category() == QChar::Mark_NonSpacing) continue;
        if (ch.unicode() == 0x0110) {
            out.append(QLatin1Char('D'));
        } else if ((ch >= QLatin1Char('A') && ch <= QLatin1Char('Z')) || (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))) {
            out.append(ch);
        } else if (ch.isSpace()) {
            out.append(QLatin1Char(' '));
        }
    }
    return out.simplified().left(maxLen).trimmed();
}

QString sanitizedAccount(const QString& account) {
    QString out;
    for (const QChar ch : account.toUpper()) {
        if ((ch >= QLatin1Char('A') && ch <= QLatin1Char('Z')) || (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))) {
            out.append(ch);
        }
    }
    return out.size() <= 19 ? out : QString();
}

}

QString crc16Ccitt(const QByteArray& data) {
    quint16 crc = 0xFFFF;
    for (const char byte : data) {
        crc = static_cast<quint16>(crc ^ (static_cast<quint16>(static_cast<quint8>(byte)) << 8));
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? static_cast<quint16>((crc << 1) ^ 0x1021) : static_cast<quint16>(crc << 1);
        }
    }
    return QStringLiteral("%1").arg(crc, 4, 16, QLatin1Char('0')).toUpper();
}

QString buildBankPayload(int bin, const QString& account, const QString& holder, qint64 amount, const QString& purpose) {
    const QString acc = sanitizedAccount(account);
    if (bin <= 0 || bin > 999999 || acc.isEmpty()) return {};
    const QString bin6 = QStringLiteral("%1").arg(bin, 6, 10, QLatin1Char('0'));
    const QString beneficiary = field("00", bin6) + field("01", acc);
    const QString merchant = field("00", QStringLiteral("A000000727")) + field("01", beneficiary)
                             + field("02", QStringLiteral("QRIBFTTA"));
    QString body = field("00", QStringLiteral("01")) + field("01", QStringLiteral("11"))
                   + field("38", merchant) + field("52", QStringLiteral("0000")) + field("53", QStringLiteral("704"));
    if (amount > 0) body += field("54", QString::number(amount));
    body += field("58", QStringLiteral("VN"));
    const QString name = asciiText(holder, 25);
    if (!name.isEmpty()) body += field("59", name);
    const QString info = asciiText(purpose, 25);
    if (!info.isEmpty()) body += field("62", field("08", info));
    body += QStringLiteral("6304");
    return body + crc16Ccitt(body.toLatin1());
}

}
