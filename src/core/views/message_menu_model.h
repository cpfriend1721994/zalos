#pragma once

#include <QVariant>

#include "views/action_menu_model.h"
#include "views/map_views.h"

namespace Zalos::Core::Views {

void addMapProviders(MenuRows& rows, const QString& idPrefix, const std::function<void(const QString& provider)>& open);

class MapPickerMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(qreal lat MEMBER m_lat WRITE setLat NOTIFY inputsChanged FINAL)
    Q_PROPERTY(qreal lng MEMBER m_lng WRITE setLng NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString label MEMBER m_label WRITE setLabel NOTIFY inputsChanged FINAL)
    Q_PROPERTY(QString fallbackHref MEMBER m_fallbackHref WRITE setFallbackHref NOTIFY inputsChanged FINAL)

public:
    explicit MapPickerMenuModel(QObject* parent = nullptr);

    void setLat(qreal lat) { assign(m_lat, lat); }
    void setLng(qreal lng) { assign(m_lng, lng); }
    void setLabel(const QString& label) { assign(m_label, label); }
    void setFallbackHref(const QString& href) { assign(m_fallbackHref, href); }

protected:
    void fill(MenuRows& rows) override;

private:
    qreal m_lat{0};
    qreal m_lng{0};
    QString m_label;
    QString m_fallbackHref;
};

class PinMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(QVariant topic READ topic WRITE setTopic NOTIFY inputsChanged FINAL)
    Q_PROPERTY(int topicIndex MEMBER m_topicIndex WRITE setTopicIndex NOTIFY inputsChanged FINAL)

public:
    explicit PinMenuModel(QObject* parent = nullptr) : ActionMenuModel(parent) {}

    QVariant topic() const { return m_topic; }
    void setTopic(const QVariant& topic) { assign(m_topic, topic); }
    void setTopicIndex(int index) { assign(m_topicIndex, index); }

signals:
    void jumpRequested(const QString& msgId, const QString& cliMsgId);

protected:
    void fill(MenuRows& rows) override;

private:
    QVariant m_topic;
    int m_topicIndex{0};
};

class MessageMenuModel : public ActionMenuModel {
    Q_OBJECT
    Q_PROPERTY(QVariant message READ message WRITE setMessage NOTIFY inputsChanged FINAL)

public:
    explicit MessageMenuModel(QObject* parent = nullptr);

    QVariant message() const { return m_message; }
    void setMessage(const QVariant& message);

signals:
    void viewerRequested(const QString& msgId);
    void selectionRequested(const QString& msgId);
    void quickMessageRequested(const QString& text);
    void saveImageRequested(const QString& url);
    void saveFileRequested(const QString& url, const QString& name);
    void replyStarted();

protected:
    void fill(MenuRows& rows) override;

private:
    void addMedia(MenuRows& rows);
    void addText(MenuRows& rows);
    void addBankAndMap(MenuRows& rows);
    void addForwarding(MenuRows& rows);
    void addReminder(MenuRows& rows);
    void addRemoval(MenuRows& rows);

    QVariant m_message;
    MessageMenuMessageView m_picked;
    MessageMenuInfoView m_info;
};

}
