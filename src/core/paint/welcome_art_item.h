#pragma once

#include "drawn_item.h"

#include <QString>
#include <QStringList>

namespace Zalos::Core::Paint {

class WelcomeArtItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(WelcomeArtItem)
    Q_PROPERTY(int slide READ slide WRITE setSlide NOTIFY slideChanged FINAL)
    Q_PROPERTY(QString label READ label WRITE setLabel NOTIFY labelChanged FINAL)
    Q_PROPERTY(QString actionLabel READ actionLabel WRITE setActionLabel NOTIFY actionLabelChanged FINAL)
    Q_PROPERTY(QStringList keys READ keys WRITE setKeys NOTIFY keysChanged FINAL)
    Q_PROPERTY(QStringList moreKeys READ moreKeys WRITE setMoreKeys NOTIFY moreKeysChanged FINAL)

public:
    explicit WelcomeArtItem(QQuickItem* parent = nullptr);
    ~WelcomeArtItem() override = default;

    int slide() const { return m_slide; }
    void setSlide(int slide) { assign(m_slide, slide, &WelcomeArtItem::slideChanged); }
    QString label() const { return m_label; }
    void setLabel(const QString& label) { assign(m_label, label, &WelcomeArtItem::labelChanged); }
    QString actionLabel() const { return m_actionLabel; }
    void setActionLabel(const QString& label) { assign(m_actionLabel, label, &WelcomeArtItem::actionLabelChanged); }
    QStringList keys() const { return m_keys; }
    void setKeys(const QStringList& keys) { assign(m_keys, keys, &WelcomeArtItem::keysChanged); }
    QStringList moreKeys() const { return m_moreKeys; }
    void setMoreKeys(const QStringList& keys) { assign(m_moreKeys, keys, &WelcomeArtItem::moreKeysChanged); }
    int overflowCountForTesting() const;

signals:
    void slideChanged();
    void labelChanged();
    void actionLabelChanged();
    void keysChanged();
    void moreKeysChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    int m_slide{0};
    QString m_label;
    QString m_actionLabel;
    QStringList m_keys;
    QStringList m_moreKeys;
};

}
