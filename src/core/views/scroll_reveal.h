#pragma once

#include <QObject>
#include <QQuickItem>
#include <QString>

namespace Zalos::Core::Views {

class ScrollReveal : public QObject {
    Q_OBJECT
    Q_PROPERTY(int triesLeft READ triesLeft WRITE setTriesLeft NOTIFY triesLeftChanged FINAL)
    Q_PROPERTY(QString section READ section NOTIFY sectionChanged FINAL)
    Q_PROPERTY(double contentY READ contentY NOTIFY contentYChanged FINAL)

public:
    explicit ScrollReveal(QObject* parent = nullptr);

    int triesLeft() const { return m_triesLeft; }
    void setTriesLeft(int tries);
    QString section() const { return m_section; }
    double contentY() const { return m_contentY; }

    Q_INVOKABLE void start(const QString& section);
    Q_INVOKABLE bool revealItem(QQuickItem* target, QQuickItem* content, double topPadding, double maxY);
    Q_INVOKABLE bool revealHeader(QQuickItem* header, double maxY, bool loaded, bool userScrolling);

signals:
    void triesLeftChanged();
    void sectionChanged();
    void contentYChanged();

private:
    static constexpr int kSectionTries = 9;

    void setSection(const QString& section);
    void setContentY(double y);

    QString m_section;
    int m_triesLeft{0};
    double m_contentY{0.0};
    double m_lastY{-1.0};
};

}
