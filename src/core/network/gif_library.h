#pragma once

#include <QJsonObject>
#include <QVariantList>

#include "session_service.h"

namespace Zalos::Core::Network {

class GifLibrary : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QVariantList categories READ categories NOTIFY categoriesChanged FINAL)

public:
    GifLibrary(const ServiceHooks& hooks, QObject* parent = nullptr);

    QVariantList results() const { return m_results; }
    bool loading() const { return m_loading; }
    QVariantList categories() const { return m_categories; }
    Q_INVOKABLE QString keyword() const { return m_keyword; }
    Q_INVOKABLE void search(const QString& keyword);
    Q_INVOKABLE void loadCategories();
    void reset();

    static QVariantList resultsFromJson(const QJsonObject& data);
    static QVariantList categoriesFromJson(const QJsonObject& data);

signals:
    void resultsChanged();
    void categoriesChanged();

private:
    QVariantList m_results;
    QVariantList m_categories;
    QString m_keyword;
    quint64 m_searchSeq{0};
    bool m_loading{false};
    bool m_categoriesRequested{false};
};

}
