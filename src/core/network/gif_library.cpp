#include "gif_library.h"

#include "base/url_policy.h"
#include "zalo_session.h"

#include <QJsonArray>
#include <QSet>
#include <QUrl>
#include <QVariantMap>

namespace Zalos::Core::Network {

GifLibrary::GifLibrary(const ServiceHooks& hooks, QObject* parent) : SessionService(hooks, parent) {}

void GifLibrary::reset() {
    dropPendingReplies();
    m_results.clear();
    m_categories.clear();
    m_keyword.clear();
    m_loading = false;
    m_categoriesRequested = false;
    emit resultsChanged();
    emit categoriesChanged();
}

void GifLibrary::search(const QString& keyword) {
    ZaloSession* s = session();
    if (!s) return;
    m_keyword = keyword;
    const quint64 seq = ++m_searchSeq;
    m_loading = true;
    emit resultsChanged();
    s->fetchGifs(keyword, 0, whileCurrent([this, seq](bool ok, const QJsonValue& data, const QString&, int) {
        if (seq != m_searchSeq) return;
        m_loading = false;
        m_results = ok ? resultsFromJson(data.toObject()) : QVariantList();
        emit resultsChanged();
    }));
}

QVariantList GifLibrary::resultsFromJson(const QJsonObject& data) {
    QVariantList items;
    for (const QJsonValue& v : data.value("data_list").toArray()) {
        const QJsonObject g = v.toObject();
        auto media = [&g](const char* key) { return g.value(QLatin1String(key)).toObject(); };
        const QJsonObject preview = !media("normal").isEmpty() ? media("normal") : media("original");
        const QJsonObject full = !media("hd").isEmpty() ? media("hd") : (!media("original").isEmpty() ? media("original") : preview);
        const QString previewUrl = preview.value("url").toString();
        const QString fullUrl = full.value("url").toString();
        if (!UrlPolicy::isWebUrl(QUrl(previewUrl)) || !UrlPolicy::isWebUrl(QUrl(fullUrl))) continue;
        items.append(QVariantMap{{"id", g.value("id").toVariant().toString()},
                                 {"preview", previewUrl},
                                 {"url", fullUrl},
                                 {"width", preview.value("width").toInt()},
                                 {"height", preview.value("height").toInt()}});
    }
    return items;
}

QVariantList GifLibrary::categoriesFromJson(const QJsonObject& data) {
    QVariantList out;
    QSet<QString> seen;
    for (const QJsonValue& v : data.value("data_list").toArray()) {
        const QJsonObject c = v.toObject();
        const QString en = c.value("enName").toString().trimmed();
        QString vi = c.value("name").toString().trimmed();
        if (vi.isEmpty()) vi = en;
        QString query;
        for (const QJsonValue& k : c.value("keywords").toArray()) {
            query = k.toString().trimmed();
            if (!query.isEmpty()) break;
        }
        if (query.isEmpty()) query = vi;
        if (vi.isEmpty() || seen.contains(vi.toLower())) continue;
        seen.insert(vi.toLower());
        out.append(QVariantMap{{"id", c.value("id").toVariant().toString()},
                               {"name", vi},
                               {"enName", en.isEmpty() ? vi : en},
                               {"query", query}});
    }
    return out;
}

void GifLibrary::loadCategories() {
    ZaloSession* s = session();
    if (!s || m_categoriesRequested) return;
    m_categoriesRequested = true;
    s->fetchGiphyCategories(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) {
            m_categoriesRequested = false;
            return;
        }
        m_categories = categoriesFromJson(data.toObject());
        emit categoriesChanged();
    }));
}

}
