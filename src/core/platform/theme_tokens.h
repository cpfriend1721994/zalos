#pragma once

#include "platform/theme_manager.h"
#include "platform/type_scale.h"

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Zalos::Core::Platform {

class ThemeTokens : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal uiScale READ uiScale NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int motion READ motion NOTIFY motionChanged FINAL)
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY fontFamilyChanged FINAL)
    Q_PROPERTY(QString linkStyle READ linkStyle NOTIFY colorsChanged FINAL)
    Q_PROPERTY(int radiusRound READ radiusRound CONSTANT FINAL)
    Q_PROPERTY(QColor zaloBlue READ zaloBlue NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor zaloBlueHover READ zaloBlueHover NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor zaloBlueLight READ zaloBlueLight NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor zaloBlueTonalText READ zaloBlueTonalText NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor onlineGreen READ onlineGreen NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor badgeRed READ badgeRed NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor activeness READ activeness NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor inactiveSubtle READ inactiveSubtle NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor linkColor READ linkColor NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor dangerText READ dangerText NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor successText READ successText NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor mutedText READ mutedText NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor mediaPlaceholder READ mediaPlaceholder NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor timestampPill READ timestampPill NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor reactionBackground READ reactionBackground NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor dropOverlay READ dropOverlay NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor glassTint READ glassTint NOTIFY colorsChanged FINAL)
    Q_PROPERTY(QColor goldStar READ goldStar CONSTANT FINAL)
    Q_PROPERTY(QColor textOnColor READ textOnColor CONSTANT FINAL)
    Q_PROPERTY(QColor clearColor READ clearColor CONSTANT FINAL)
    Q_PROPERTY(QColor textOnWarning READ textOnWarning CONSTANT FINAL)
    Q_PROPERTY(QColor warningColor READ warningColor CONSTANT FINAL)
    Q_PROPERTY(QColor logoPlate READ logoPlate CONSTANT FINAL)
    Q_PROPERTY(QColor mediaHover READ mediaHover CONSTANT FINAL)
    Q_PROPERTY(int fontBadge READ fontBadge NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontCaption READ fontCaption NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontCompact READ fontCompact NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontBody READ fontBody NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontTitle READ fontTitle NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontHeadline READ fontHeadline NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontDisplay READ fontDisplay NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontEmojiPicker READ fontEmojiPicker NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int fontEmojiStrike READ fontEmojiStrike NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int railWidth READ railWidth NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int sidebarWidth READ sidebarWidth NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int menuGap READ menuGap NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int spacingTiny READ spacingTiny NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int spacingSmall READ spacingSmall NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int spacingMedium READ spacingMedium NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int spacingLarge READ spacingLarge NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int radiusSmall READ radiusSmall NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int radiusMedium READ radiusMedium NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int radiusLarge READ radiusLarge NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int glassBlur READ glassBlur NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp2 READ dp2 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp3 READ dp3 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp4 READ dp4 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp5 READ dp5 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp6 READ dp6 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp8 READ dp8 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp10 READ dp10 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp12 READ dp12 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp14 READ dp14 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp16 READ dp16 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp18 READ dp18 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp20 READ dp20 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp22 READ dp22 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp24 READ dp24 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp26 READ dp26 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp28 READ dp28 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp30 READ dp30 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp32 READ dp32 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp34 READ dp34 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp36 READ dp36 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp38 READ dp38 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp40 READ dp40 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp44 READ dp44 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp48 READ dp48 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp52 READ dp52 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp56 READ dp56 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp60 READ dp60 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp64 READ dp64 NOTIFY scaleChanged FINAL)
    Q_PROPERTY(int dp96 READ dp96 NOTIFY scaleChanged FINAL)

public:
    static constexpr int kSidebarWidth = 358;

    explicit ThemeTokens(QObject* parent = nullptr);

    qreal uiScale() const { return m_theme ? m_theme->uiScale() : 1.0; }
    QString fontFamily() const;
    QString linkStyle() const;
    int radiusRound() const { return 999; }

    QColor zaloBlue() const { return m_theme ? m_theme->accentColor() : QColor(); }
    QColor zaloBlueHover() const { return m_theme ? m_theme->accentHoverColor() : QColor(); }
    QColor zaloBlueLight() const { return m_theme ? m_theme->accentTonalColor() : QColor(); }
    QColor zaloBlueTonalText() const { return m_theme ? m_theme->accentTonalTextColor() : QColor(); }
    QColor onlineGreen() const { return m_theme ? m_theme->successColor() : QColor(); }
    QColor badgeRed() const { return m_theme ? m_theme->badgeColor() : QColor(); }
    QColor activeness() const { return m_theme ? m_theme->activenessColor() : QColor(); }
    QColor inactiveSubtle() const { return m_theme ? m_theme->inactiveSubtleColor() : QColor(); }
    QColor linkColor() const { return m_theme ? m_theme->uiLinkColor() : QColor(); }
    QColor dangerText() const { return m_theme ? m_theme->dangerTextColor() : QColor(); }
    QColor successText() const { return m_theme ? m_theme->successTextColor() : QColor(); }
    QColor mutedText() const { return m_theme ? m_theme->mutedTextColor() : QColor(); }
    QColor mediaPlaceholder() const { return m_theme ? m_theme->mediaPlaceholderColor() : QColor(); }
    QColor timestampPill() const { return m_theme ? m_theme->timestampColor() : QColor(); }
    QColor reactionBackground() const { return m_theme ? m_theme->reactionSurfaceColor() : QColor(); }
    QColor dropOverlay() const { return m_theme ? m_theme->dropOverlayColor() : QColor(); }
    QColor glassTint() const { return m_theme ? m_theme->glassTintColor() : QColor(); }
    QColor goldStar() const { return QColor(0xF5, 0xA6, 0x23); }
    QColor textOnColor() const { return QColor(0xFF, 0xFF, 0xFF); }
    QColor clearColor() const { return QColor(0, 0, 0, 0); }
    QColor textOnWarning() const { return QColor(0x1F, 0x14, 0x00); }
    QColor warningColor() const { return QColor(0xF5, 0x9E, 0x0B); }
    QColor logoPlate() const { return QColor(0xFF, 0xFF, 0xFF); }
    QColor mediaHover() const { return QColor(0, 0, 0, 0x33); }
    int fontBadge() const { return scaledTextPx(TextRole::Badge, uiScale()); }
    int fontCaption() const { return scaledTextPx(TextRole::Caption, uiScale()); }
    int fontCompact() const { return scaledTextPx(TextRole::Compact, uiScale()); }
    int fontBody() const { return scaledTextPx(TextRole::Body, uiScale()); }
    int fontTitle() const { return scaledTextPx(TextRole::Title, uiScale()); }
    int fontHeadline() const { return scaledTextPx(TextRole::Headline, uiScale()); }
    int fontDisplay() const { return scaledTextPx(TextRole::Display, uiScale()); }
    int fontEmojiPicker() const { return scaledTextPx(TextRole::EmojiPicker, uiScale()); }
    int fontEmojiStrike() const { return scaledTextPx(TextRole::EmojiStrike, uiScale()); }
    int motion() const { return m_theme && m_theme->reducedMotion() ? 0 : 1; }
    int railWidth() const { return size(64); }
    int sidebarWidth() const { return size(kSidebarWidth); }
    int menuGap() const { return size(10); }
    int spacingTiny() const { return size(4); }
    int spacingSmall() const { return size(8); }
    int spacingMedium() const { return size(14); }
    int spacingLarge() const { return size(20); }
    int radiusSmall() const { return size(6); }
    int radiusMedium() const { return size(10); }
    int radiusLarge() const { return size(16); }
    int glassBlur() const { return size(2); }
    int dp2() const { return size(2); }
    int dp3() const { return size(3); }
    int dp4() const { return size(4); }
    int dp5() const { return size(5); }
    int dp6() const { return size(6); }
    int dp8() const { return size(8); }
    int dp10() const { return size(10); }
    int dp12() const { return size(12); }
    int dp14() const { return size(14); }
    int dp16() const { return size(16); }
    int dp18() const { return size(18); }
    int dp20() const { return size(20); }
    int dp22() const { return size(22); }
    int dp24() const { return size(24); }
    int dp26() const { return size(26); }
    int dp28() const { return size(28); }
    int dp30() const { return size(30); }
    int dp32() const { return size(32); }
    int dp34() const { return size(34); }
    int dp36() const { return size(36); }
    int dp38() const { return size(38); }
    int dp40() const { return size(40); }
    int dp44() const { return size(44); }
    int dp48() const { return size(48); }
    int dp52() const { return size(52); }
    int dp56() const { return size(56); }
    int dp60() const { return size(60); }
    int dp64() const { return size(64); }
    int dp96() const { return size(96); }

signals:
    void colorsChanged();
    void scaleChanged();
    void fontFamilyChanged();
    void motionChanged();

private:
    int size(int px) const { return qMax(1, qRound(px * uiScale())); }

    QPointer<ThemeManager> m_theme;
};

}
