#pragma once

#include <QString>

namespace Zalos::Core {

using NoticeLocalizer = QString (*)(const QString& text, bool english);

inline NoticeLocalizer s_noticeLocalizer = nullptr;

inline QString localizeNotice(const QString& text, bool english) {
    return s_noticeLocalizer ? s_noticeLocalizer(text, english) : text;
}

}
