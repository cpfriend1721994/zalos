#pragma once

#include <QString>
#include <QVariantList>

namespace Zalos::Core::Models {

struct HtmlPaste {
    static constexpr qsizetype kMaxChars = 2 * 1024 * 1024;
    static constexpr qsizetype kInlineChars = 32 * 1024;
    static constexpr qsizetype kMaxStyles = 1000;

    QString text;
    QVariantList styles;

    static HtmlPaste fromHtml(const QString& html);
};

}
