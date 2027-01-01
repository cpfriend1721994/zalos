#pragma once

#include "pressable_item.h"
#include "text_block.h"

#include <QColor>
#include <QString>
#include <QVariantList>

namespace Zalos::Core::Paint {

class AvatarItem;

class PersonRowItem : public PressableItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(PersonRowItem)
    Q_PROPERTY(QString avatarUrl READ avatarUrl WRITE setAvatarUrl NOTIFY avatarUrlChanged FINAL)
    Q_PROPERTY(QString personName READ personName WRITE setPersonName NOTIFY personNameChanged FINAL)
    Q_PROPERTY(QString colorKey READ colorKey WRITE setColorKey NOTIFY colorKeyChanged FINAL)
    Q_PROPERTY(bool identityTitleColor READ identityTitleColor WRITE setIdentityTitleColor NOTIFY identityTitleColorChanged FINAL)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged FINAL)
    Q_PROPERTY(QString detail READ detail WRITE setDetail NOTIFY detailChanged FINAL)
    Q_PROPERTY(QString note READ note WRITE setNote NOTIFY noteChanged FINAL)
    Q_PROPERTY(bool isGroup READ isGroup WRITE setIsGroup NOTIFY isGroupChanged FINAL)
    Q_PROPERTY(bool isOnline READ isOnline WRITE setIsOnline NOTIFY isOnlineChanged FINAL)
    Q_PROPERTY(bool showStatusDot READ showStatusDot WRITE setShowStatusDot NOTIFY showStatusDotChanged FINAL)
    Q_PROPERTY(int memberCount READ memberCount WRITE setMemberCount NOTIFY memberCountChanged FINAL)
    Q_PROPERTY(QVariantList memberAvatars READ memberAvatars WRITE setMemberAvatars NOTIFY memberAvatarsChanged FINAL)
    Q_PROPERTY(int avatarSize READ avatarSize WRITE setAvatarSize NOTIFY avatarSizeChanged FINAL)
    Q_PROPERTY(QString avatarIcon READ avatarIcon WRITE setAvatarIcon NOTIFY avatarIconChanged FINAL)
    Q_PROPERTY(bool avatarOpens READ avatarOpens WRITE setAvatarOpens NOTIFY avatarOpensChanged FINAL)
    Q_PROPERTY(bool avatarHovered READ avatarHovered NOTIFY avatarHoveredChanged FINAL)
    Q_PROPERTY(bool checkable READ checkable WRITE setCheckable NOTIFY checkableChanged FINAL)
    Q_PROPERTY(bool radio READ radio WRITE setRadio NOTIFY radioChanged FINAL)
    Q_PROPERTY(bool checked READ checked WRITE setChecked NOTIFY checkedChanged FINAL)
    Q_PROPERTY(bool checkEnabled READ checkEnabled WRITE setCheckEnabled NOTIFY checkEnabledChanged FINAL)
    Q_PROPERTY(bool interactive READ interactive WRITE setInteractive NOTIFY interactiveChanged FINAL)
    Q_PROPERTY(bool passive READ passive WRITE setPassive NOTIFY passiveChanged FINAL)
    Q_PROPERTY(bool hasContextMenu READ hasContextMenu WRITE setHasContextMenu NOTIFY hasContextMenuChanged FINAL)
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY highlightedChanged FINAL)
    Q_PROPERTY(bool selectedFill READ selectedFill WRITE setSelectedFill NOTIFY selectedFillChanged FINAL)
    Q_PROPERTY(bool reusing READ reusing WRITE setReusing NOTIFY reusingChanged FINAL)
    Q_PROPERTY(int fadeDuration READ fadeDuration WRITE setFadeDuration NOTIFY fadeDurationChanged FINAL)
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged FINAL)
    Q_PROPERTY(qreal leftInset READ leftInset WRITE setLeftInset NOTIFY leftInsetChanged FINAL)
    Q_PROPERTY(qreal rightInset READ rightInset WRITE setRightInset NOTIFY rightInsetChanged FINAL)
    Q_PROPERTY(qreal itemSpacing READ itemSpacing WRITE setItemSpacing NOTIFY itemSpacingChanged FINAL)
    Q_PROPERTY(qreal lineSpacing READ lineSpacing WRITE setLineSpacing NOTIFY lineSpacingChanged FINAL)
    Q_PROPERTY(qreal trailingWidth READ trailingWidth WRITE setTrailingWidth NOTIFY trailingWidthChanged FINAL)
    Q_PROPERTY(int titlePixelSize READ titlePixelSize WRITE setTitlePixelSize NOTIFY titlePixelSizeChanged FINAL)
    Q_PROPERTY(int notePixelSize READ notePixelSize WRITE setNotePixelSize NOTIFY notePixelSizeChanged FINAL)
    Q_PROPERTY(int detailPixelSize READ detailPixelSize WRITE setDetailPixelSize NOTIFY detailPixelSizeChanged FINAL)
    Q_PROPERTY(int detailLines READ detailLines WRITE setDetailLines NOTIFY detailLinesChanged FINAL)
    Q_PROPERTY(bool titleBold READ titleBold WRITE setTitleBold NOTIFY titleBoldChanged FINAL)
    Q_PROPERTY(QColor fillColor READ fillColor WRITE setFillColor NOTIFY fillColorChanged FINAL)
    Q_PROPERTY(QColor titleColor READ titleColor WRITE setTitleColor NOTIFY titleColorChanged FINAL)
    Q_PROPERTY(QColor detailColor READ detailColor WRITE setDetailColor NOTIFY detailColorChanged FINAL)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentHeightChanged FINAL)

public:
    struct Parts {
        QRectF check;
        QRectF avatar;
        QRectF title;
        QRectF note;
        QRectF detail;
        qreal contentHeight{0.0};
    };

    explicit PersonRowItem(QQuickItem* parent = nullptr);
    ~PersonRowItem() override = default;

    const Parts& layoutParts() const { return m_parts; }
    AvatarItem* avatar() const { return m_avatar; }

    QString avatarUrl() const { return m_avatarUrl; }
    void setAvatarUrl(const QString& url) { assign(m_avatarUrl, url, &PersonRowItem::avatarUrlChanged); }
    QString personName() const { return m_personName; }
    void setPersonName(const QString& name) { assign(m_personName, name, &PersonRowItem::personNameChanged); }
    QString colorKey() const { return m_colorKey; }
    void setColorKey(const QString& key) { assign(m_colorKey, key, &PersonRowItem::colorKeyChanged); }
    bool identityTitleColor() const { return m_identityTitleColor; }
    void setIdentityTitleColor(bool on) { assignPaint(m_identityTitleColor, on, &PersonRowItem::identityTitleColorChanged); }
    QColor resolvedTitleColor() const;
    QString title() const { return m_title; }
    void setTitle(const QString& title) { assign(m_title, title, &PersonRowItem::titleChanged); }
    QString detail() const { return m_detail; }
    void setDetail(const QString& detail) { assign(m_detail, detail, &PersonRowItem::detailChanged); }
    QString note() const { return m_note; }
    void setNote(const QString& note) { assign(m_note, note, &PersonRowItem::noteChanged); }
    bool isGroup() const { return m_group; }
    void setIsGroup(bool group) { assign(m_group, group, &PersonRowItem::isGroupChanged); }
    bool isOnline() const { return m_online; }
    void setIsOnline(bool online) { assign(m_online, online, &PersonRowItem::isOnlineChanged); }
    bool showStatusDot() const { return m_statusDot; }
    void setShowStatusDot(bool show) { assign(m_statusDot, show, &PersonRowItem::showStatusDotChanged); }
    int memberCount() const { return m_memberCount; }
    void setMemberCount(int count) { assign(m_memberCount, count, &PersonRowItem::memberCountChanged); }
    QVariantList memberAvatars() const { return m_memberAvatars; }
    void setMemberAvatars(const QVariantList& members) { assign(m_memberAvatars, members, &PersonRowItem::memberAvatarsChanged); }
    int avatarSize() const { return m_avatarSize; }
    void setAvatarSize(int size) { assign(m_avatarSize, size, &PersonRowItem::avatarSizeChanged); }
    QString avatarIcon() const { return m_avatarIcon; }
    void setAvatarIcon(const QString& name) { assign(m_avatarIcon, name, &PersonRowItem::avatarIconChanged); }
    bool avatarOpens() const { return m_avatarOpens; }
    void setAvatarOpens(bool opens) { assignQuiet(m_avatarOpens, opens, &PersonRowItem::avatarOpensChanged); }
    bool avatarHovered() const { return m_avatarHovered; }
    bool checkable() const { return m_checkable; }
    void setCheckable(bool checkable) { assign(m_checkable, checkable, &PersonRowItem::checkableChanged); }
    bool radio() const { return m_radio; }
    void setRadio(bool radio) { assignPaint(m_radio, radio, &PersonRowItem::radioChanged); }
    bool checked() const { return m_checked; }
    void setChecked(bool checked) { assignPaint(m_checked, checked, &PersonRowItem::checkedChanged); }
    bool checkEnabled() const { return m_checkEnabled; }
    void setCheckEnabled(bool enabled) { assignPaint(m_checkEnabled, enabled, &PersonRowItem::checkEnabledChanged); }
    bool interactive() const { return m_interactive; }
    void setInteractive(bool interactive);
    bool passive() const { return m_passive; }
    void setPassive(bool passive);
    bool hasContextMenu() const { return m_contextMenu; }
    void setHasContextMenu(bool enabled);
    bool highlighted() const { return m_highlighted; }
    void setHighlighted(bool highlighted);
    bool selectedFill() const { return m_selectedFill; }
    void setSelectedFill(bool selected);
    bool reusing() const { return m_reusing; }
    void setReusing(bool reusing) { assignQuiet(m_reusing, reusing, &PersonRowItem::reusingChanged); }
    int fadeDuration() const { return m_fadeDuration; }
    void setFadeDuration(int duration) { assignQuiet(m_fadeDuration, duration, &PersonRowItem::fadeDurationChanged); }
    qreal radius() const { return m_radius; }
    void setRadius(qreal radius) { assignPaint(m_radius, radius, &PersonRowItem::radiusChanged); }
    qreal leftInset() const { return m_leftInset; }
    void setLeftInset(qreal inset) { assign(m_leftInset, inset, &PersonRowItem::leftInsetChanged); }
    qreal rightInset() const { return m_rightInset; }
    void setRightInset(qreal inset) { assign(m_rightInset, inset, &PersonRowItem::rightInsetChanged); }
    qreal itemSpacing() const { return m_itemSpacing; }
    void setItemSpacing(qreal spacing) { assign(m_itemSpacing, spacing, &PersonRowItem::itemSpacingChanged); }
    qreal lineSpacing() const { return m_lineSpacing; }
    void setLineSpacing(qreal spacing) { assign(m_lineSpacing, spacing, &PersonRowItem::lineSpacingChanged); }
    qreal trailingWidth() const { return m_trailingWidth; }
    void setTrailingWidth(qreal width) { assign(m_trailingWidth, width, &PersonRowItem::trailingWidthChanged); }
    int titlePixelSize() const { return m_titlePixelSize; }
    void setTitlePixelSize(int size) { assign(m_titlePixelSize, size, &PersonRowItem::titlePixelSizeChanged); }
    int notePixelSize() const { return m_notePixelSize; }
    void setNotePixelSize(int size) { assign(m_notePixelSize, size, &PersonRowItem::notePixelSizeChanged); }
    int detailPixelSize() const { return m_detailPixelSize; }
    void setDetailPixelSize(int size) { assign(m_detailPixelSize, size, &PersonRowItem::detailPixelSizeChanged); }
    int detailLines() const { return m_detailLines; }
    void setDetailLines(int lines) { assign(m_detailLines, lines, &PersonRowItem::detailLinesChanged); }
    bool titleBold() const { return m_titleBold; }
    void setTitleBold(bool bold) { assign(m_titleBold, bold, &PersonRowItem::titleBoldChanged); }
    QColor fillColor() const { return m_fillColor; }
    void setFillColor(const QColor& color) { assignPaint(m_fillColor, color, &PersonRowItem::fillColorChanged); }
    QColor titleColor() const { return m_titleColor; }
    void setTitleColor(const QColor& color) { assignPaint(m_titleColor, color, &PersonRowItem::titleColorChanged); }
    QColor detailColor() const { return m_detailColor; }
    void setDetailColor(const QColor& color) { assignPaint(m_detailColor, color, &PersonRowItem::detailColorChanged); }
    qreal contentHeight() const { return m_parts.contentHeight; }

signals:
    void avatarUrlChanged();
    void personNameChanged();
    void colorKeyChanged();
    void identityTitleColorChanged();
    void titleChanged();
    void detailChanged();
    void noteChanged();
    void isGroupChanged();
    void isOnlineChanged();
    void showStatusDotChanged();
    void memberCountChanged();
    void memberAvatarsChanged();
    void avatarSizeChanged();
    void avatarIconChanged();
    void avatarOpensChanged();
    void avatarHoveredChanged();
    void checkableChanged();
    void radioChanged();
    void checkedChanged();
    void checkEnabledChanged();
    void interactiveChanged();
    void passiveChanged();
    void hasContextMenuChanged();
    void highlightedChanged();
    void selectedFillChanged();
    void reusingChanged();
    void fadeDurationChanged();
    void radiusChanged();
    void leftInsetChanged();
    void rightInsetChanged();
    void itemSpacingChanged();
    void lineSpacingChanged();
    void trailingWidthChanged();
    void titlePixelSizeChanged();
    void notePixelSizeChanged();
    void detailPixelSizeChanged();
    void detailLinesChanged();
    void titleBoldChanged();
    void fillColorChanged();
    void titleColorChanged();
    void detailColorChanged();
    void contentHeightChanged();
    void avatarClicked();
    void contextRequested(qreal x, qreal y);

protected:
    void activate() override;
    void measure() override;
    void stateChanged() override;
    void frame() override;
    bool animating() const override { return m_tint.running(); }
    void paintBack(QSGNode* parent, qreal dpr) const override;
    void patchBack(QSGNode* back) const override;
    void paintFront(QSGNode* parent, qreal dpr) const override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    QFont titleFont() const;
    QFont noteFont() const;
    void placeAvatar();
    void setAvatarHovered(bool hovered);
    bool drawsFill() const { return !m_selectedFill && m_fillColor.alpha() > 0; }

    AvatarItem* m_avatar{nullptr};
    TextBlock m_detailBlock;
    Parts m_parts;
    Tween m_tint;
    QString m_avatarUrl;
    QString m_personName;
    QString m_colorKey;
    QString m_title;
    QString m_detail;
    QString m_note;
    QString m_avatarIcon;
    QVariantList m_memberAvatars;
    QColor m_fillColor{Qt::transparent};
    QColor m_titleColor;
    QColor m_detailColor;
    qreal m_radius{0.0};
    qreal m_leftInset{0.0};
    qreal m_rightInset{0.0};
    qreal m_itemSpacing{0.0};
    qreal m_lineSpacing{2.0};
    qreal m_trailingWidth{0.0};
    int m_memberCount{0};
    int m_avatarSize{32};
    int m_fadeDuration{0};
    int m_titlePixelSize{0};
    int m_notePixelSize{0};
    int m_detailPixelSize{0};
    int m_detailLines{1};
    bool m_group{false};
    bool m_online{false};
    bool m_statusDot{false};
    bool m_avatarOpens{false};
    bool m_avatarHovered{false};
    bool m_avatarPressed{false};
    bool m_checkable{false};
    bool m_radio{false};
    bool m_checked{false};
    bool m_checkEnabled{true};
    bool m_interactive{true};
    bool m_passive{false};
    bool m_contextMenu{false};
    bool m_highlighted{false};
    bool m_selectedFill{false};
    bool m_reusing{false};
    bool m_titleBold{false};
    bool m_identityTitleColor{false};
};

}
