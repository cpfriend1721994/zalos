#pragma once

#include <QJsonArray>
#include <QString>
#include <QStringView>
#include <QVector>

namespace Zalos::Core::Models {

struct MessagePiece {
    QString text;
    QJsonArray mentions;
    QJsonArray styles;
};

class MessageSplitter {
public:
    static constexpr int kMaxComposerChars = 150000;
    static constexpr int kMaxWireBytes = 3000;

    static int utf8Length(QStringView text);
    static int wireSize(const QString& text, const QJsonArray& styles);
    static bool fitsOneMessage(const QString& text, const QJsonArray& styles);
    static QVector<MessagePiece> split(const QString& text, const QJsonArray& mentions, const QJsonArray& styles,
                                       int maxBytes = kMaxWireBytes);
};

}
