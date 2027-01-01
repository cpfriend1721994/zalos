#pragma once

#include <QtGlobal>

namespace Zalos::Core::Platform {

enum class TextRole { Badge, Caption, Body, Title, Headline, Display, EmojiPicker, EmojiStrike };

struct TextSize {
    int px;
    int least;
};

constexpr TextSize textSize(TextRole role) {
    switch (role) {
    case TextRole::Badge: return {11, 8};
    case TextRole::Caption: return {12, 9};
    case TextRole::Body: return {13, 10};
    case TextRole::Title: return {16, 12};
    case TextRole::Headline: return {20, 14};
    case TextRole::Display: return {24, 16};
    case TextRole::EmojiPicker: return {22, 12};
    case TextRole::EmojiStrike: return {36, 12};
    }
    return {13, 10};
}

constexpr int scaledTextPx(TextSize size, qreal scale) {
    return qMax(size.least, qRound(size.px * scale));
}

constexpr int scaledTextPx(TextRole role, qreal scale) {
    return scaledTextPx(textSize(role), scale);
}

}
