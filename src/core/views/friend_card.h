#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "platform/person_facts.h"
#include "views/conversation_info_view.h"

class QTextDocument;

namespace Zalos::Core::Network { class FriendBook; class ZaloClient; }

namespace Zalos::Core::Views {

class FriendCard : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(FriendCard)
    Q_PROPERTY(QString uid READ uid WRITE setUid NOTIFY changed FINAL)
    Q_PROPERTY(bool known READ known NOTIFY changed FINAL)
    Q_PROPERTY(bool close READ close NOTIFY changed FINAL)
    Q_PROPERTY(QString closeLabel READ closeLabel NOTIFY changed FINAL)
    Q_PROPERTY(QString closeTip READ closeTip NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Platform::PersonFacts facts READ facts NOTIFY changed FINAL)
    Q_PROPERTY(QString factsHint READ factsHint NOTIFY changed FINAL)
    Q_PROPERTY(QStringList paces READ paces NOTIFY languageChanged FINAL)
    Q_PROPERTY(int pace READ pace NOTIFY changed FINAL)
    Q_PROPERTY(QString reminderHint READ reminderHint NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Views::SharedPreviewModel* photos READ photos CONSTANT FINAL)

public:
    explicit FriendCard(QObject* parent = nullptr);
    ~FriendCard() override;

    QString uid() const { return m_uid; }
    void setUid(const QString& uid);
    bool known() const;
    bool close() const;
    QString closeLabel() const;
    QString closeTip() const;
    Platform::PersonFacts facts() const;
    QString factsHint() const;
    QStringList paces() const;
    int pace() const;
    QString reminderHint() const;
    SharedPreviewModel* photos() { return &m_photos; }

    Q_INVOKABLE void toggleClose();
    Q_INVOKABLE void choosePace(int index);
    Q_INVOKABLE void openPhoto(const QString& msgId);
    Q_INVOKABLE void editNoteIn(QQuickTextDocument* document);
    void editNoteInDocument(QTextDocument* document);

signals:
    void changed();
    void languageChanged();
    void viewerRequested(const QVariant& items, int index);

private:
    void refreshPhotos();
    void showNote();
    void saveNote();

    QPointer<Network::ZaloClient> m_client;
    QPointer<Network::FriendBook> m_book;
    QPointer<QTextDocument> m_noteText;
    SharedPreviewModel m_photos;
    QTimer m_noteTimer;
    QString m_uid;
    bool m_noteEdited{false};
};

}
