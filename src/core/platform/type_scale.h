#pragma once

#include <QtGlobal>

namespace Zalos::Core::Platform {

enum class TextRole { Badge, Caption, Compact, Body, Title, Headline, Display, EmojiPicker, EmojiStrike };

struct TextSize {
    int px;
    int least;
    qreal upRate{1.0};
};

constexpr TextSize textSize(TextRole role) {
    switch (role) {
    case TextRole::Badge: return {11, 9};
    case TextRole::Caption: return {12, 10};
    case TextRole::Compact: return {13, 11};
    case TextRole::Body: return {14, 12};
    case TextRole::Title: return {16, 13};
    case TextRole::Headline: return {20, 16, 0.75};
    case TextRole::Display: return {24, 19, 0.75};
    case TextRole::EmojiPicker: return {22, 14};
    case TextRole::EmojiStrike: return {36, 18};
    }
    return {14, 12};
}

constexpr int scaledTextPx(TextSize size, qreal scale) {
    const qreal effective = scale > 1.0 ? 1.0 + (scale - 1.0) * size.upRate : scale;
    return qMax(size.least, qRound(size.px * effective));
}

constexpr int scaledTextPx(TextRole role, qreal scale) {
    return scaledTextPx(textSize(role), scale);
}

}
