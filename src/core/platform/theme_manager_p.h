#pragma once

#include <QColor>
#include <QRgb>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Platform {

struct ZaloPalette {
    QRgb accent, accentHover, accentTonal, accentTonalText, rail, chat;
    QRgb surface, elevatedSurface, card, text, secondaryText, border, bubbleMine;
    QRgb bubbleTheir, hover, selected, pinned, inputFill, inputFillHover;
    QRgb controlFill, controlFillHover, controlBorder, mediaPlaceholder, divider, placeholder;
    QRgb icon, link, focusRing, railHover, railSelected, timestamp, uiAccent;
    QRgb activeness, uiLink, reactionSurface, inactiveSubtle, inactiveDisabled, activeDisabled;
    QRgb dropOverlay, badge, success, errorBackground, warningBackground;
};

namespace ThemeDetail {

const ZaloPalette* paletteFor(int mode, int variant);
QColor accentPresetBaseColor(const QString& preset);
bool isKdeSession();
QString pickUiFont(const QStringList& specs);

}

}
