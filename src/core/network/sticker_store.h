#pragma once

#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

#include "session_service.h"

namespace Zalos::Core::Network {

class ZaloSession;

class StickerStore : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QVariantList categories READ categories NOTIFY categoriesChanged FINAL)
    Q_PROPERTY(int currentCategory READ currentCategory NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QString currentCategoryName READ currentCategoryName NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QVariantList stickers READ stickers NOTIFY stickersChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged FINAL)
    Q_PROPERTY(QString searchQuery READ searchQuery NOTIFY stickersChanged FINAL)
    Q_PROPERTY(QVariantList birthdayStickers READ birthdayStickers NOTIFY birthdayStickersChanged FINAL)
    Q_PROPERTY(QVariantList helloStickers READ helloStickers NOTIFY helloStickersChanged FINAL)
    Q_PROPERTY(bool packToggleShown READ packToggleShown NOTIFY packChanged FINAL)
    Q_PROPERTY(bool packSaved READ packSaved NOTIFY packChanged FINAL)
    Q_PROPERTY(QString packProblem READ packProblem NOTIFY packChanged FINAL)

public:
    static constexpr int kRecentId = -1;
    static constexpr int kAiId = -2;
    static constexpr int kMaxRecent = 24;
    static constexpr int kMaxSearch = 24;
    static constexpr int kBirthdaySuggestions = 8;
    static constexpr int kExtWebp = 2;

    struct Hooks : ServiceHooks {
        std::function<void(const QString&, std::function<void(const QByteArray&, const QString&)>)> fetchBytes;
        std::function<void(qint64, qint64, int)> send;
        std::function<void(const QVariantMap&)> sendAi;
        std::function<QString()> account;
        std::function<bool()> canSend;
    };

    static QVariantMap describe(const QJsonObject& detail);
    static QJsonArray stickerArray(const QJsonValue& data);

    explicit StickerStore(Hooks hooks, QObject* parent = nullptr);
    ~StickerStore() override;

    QVariantList categories() const;
    int currentCategory() const { return m_current; }
    QString currentCategoryName() const;
    QVariantList stickers() const { return m_stickers; }
    bool loading() const { return m_loading > 0; }
    QString searchQuery() const { return m_query; }
    QVariantList birthdayStickers() const { return m_birthday; }
    QVariantList helloStickers() const { return m_hello; }
    bool packToggleShown() const;
    bool packSaved() const { return isPersonalCategory(m_current); }
    QString packProblem() const;

    QVariantMap info(const QString& stickerId) const;
    void remember(const QVariantMap& info);
    void setCacheFile(const QString& path);
    void releaseInfo();
    Q_INVOKABLE void trimMemory();
    int residentInfoCount() const { return int(m_info.size()); }

    Q_INVOKABLE void load();
    Q_INVOKABLE void selectCategory(int cateId);
    Q_INVOKABLE void search(const QString& keyword);
    Q_INVOKABLE void send(const QVariantMap& sticker);
    Q_INVOKABLE void loadBirthdayStickers();
    Q_INVOKABLE void loadHelloStickers();
    Q_INVOKABLE bool isPersonalCategory(int cateId) const;
    Q_INVOKABLE void togglePersonalCategory(int cateId);
    void openPack(int cateId);
    Q_INVOKABLE bool openPackOf(const QVariant& source);
    void lookup(const QString& keyword, int limit, std::function<void(const QVariantList&)> done);
    QString suggestKeyword(const QString& draft, const QString& fallback);
    static QString matchSuggestKeyword(const QString& draft, const QSet<QString>& keywords, int maxWords);
    void prefetch(const QVariantList& stickers, const std::function<void()>& revised);
    void resolve(qint64 stickerId, std::function<void(const QVariantMap&)> deliver);
    void pumpQueue();
    int revision() const { return m_revision; }
    void reset();

    void applyPersonalForTesting(const QJsonObject& data) { applyPersonal(data); }
    void applyCatalogForTesting(const QJsonArray& cates) { applyCatalog(cates); }
    void applyCategoryForTesting(int cateId, const QJsonValue& data) { applyCategory(cateId, data); }
    int residentCategoryCountForTesting() const { return int(m_byCategory.size()); }

signals:
    void categoriesChanged();
    void stickersChanged();
    void loadingChanged();
    void birthdayStickersChanged();
    void helloStickersChanged();
    void packChanged();
    void packRequested();

private:
    struct PackProblem {
        QString text;
        bool closed{false};
    };

    void applyPersonal(const QJsonObject& data);
    void applyCatalog(const QJsonArray& cates);
    void applyCategory(int cateId, const QJsonValue& data);
    void backfillCategories();
    void refreshPersonal();
    bool rememberPack(int cateId, const QJsonObject& pack);
    void checkPack(int cateId);
    void applyPackDetail(int cateId, bool ok, const QJsonValue& data, const QString& error, int code);
    void refreshAi();
    void setStickers(int cateId, const QVariantList& list, const QString& query = QString());
    void busy(int delta);
    QVariantList recent() const;
    void saveCache();
    void ensureCacheLoaded() const;
    void loadCache() const;

    Hooks m_hooks;
    QList<int> m_personal;
    int m_personalVersion{0};
    bool m_personalKnown{false};
    quint64 m_personalEdit{0};
    int m_personalSaves{0};
    QSet<int> m_cateDetailInFlight;
    QSet<int> m_packChecks;
    QSet<int> m_packFetches;
    QHash<int, PackProblem> m_packProblems;
    QSet<int> m_retiredPacks;
    QVariantList m_ai;
    qint64 m_aiExpiresAt{0};
    bool m_aiLoading{false};
    QHash<int, QVariantMap> m_catalog;
    QList<int> m_catalogOrder;
    QList<int> m_excludedCates;
    QHash<int, QVariantList> m_byCategory;
    mutable QHash<QString, QByteArray> m_info;
    mutable QStringList m_infoOrder;
    mutable bool m_cacheLoaded{false};
    bool m_infoUnsaved{false};
    QVariantList m_stickers;
    int m_current{kRecentId};
    QString m_query;
    int m_loading{0};
    bool m_loaded{false};
    QString m_cacheFile;
    QTimer m_saveTimer;
    quint64 m_searchSeq{0};
    QVariantList m_birthday;
    bool m_birthdayLoading{false};
    bool m_birthdayAttempted{false};
    QVariantList m_hello;
    bool m_helloLoading{false};
    bool m_helloAttempted{false};
    mutable QString m_recentUid;
    mutable QVariantList m_recentCache;
    QHash<QString, QList<std::function<void(const QVariantMap&)>>> m_waiters;
    QStringList m_queue;
    QHash<QString, int> m_attempts;
    int m_inFlight{0};
    QSet<QString> m_prefetching;
    int m_revision{0};
    QSet<QString> m_suggestKeywords;
    int m_suggestMaxWords{1};
    bool m_suggestKeywordsRequested{false};
    void ensureSuggestKeywords();
};

}
