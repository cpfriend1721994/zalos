#include "views/chat_suggest_controller.h"

#include "models/rich_composer.h"
#include "network/gif_library.h"
#include "network/zalo_client.h"

namespace Zalos::Core::Views {

ChatSuggestController::ChatSuggestController(QObject* parent) : QObject(parent) {
    m_gifTimer.setSingleShot(true);
    m_gifTimer.setInterval(250);
    connect(&m_gifTimer, &QTimer::timeout, this, [this]() {
        if (Network::ZaloClient* zalo = client()) zalo->gifs()->search(m_gifQuery);
    });
}

Network::ZaloClient* ChatSuggestController::client() const {
    return m_source ? qobject_cast<Network::ZaloClient*>(m_source->client()) : nullptr;
}

void ChatSuggestController::setSource(ChatComposerView* source) {
    if (m_source == source) return;
    if (m_source) m_source->disconnect(this);
    m_source = source;
    if (m_source) connect(m_source, &ChatComposerView::clientChanged, this, &ChatSuggestController::bindGifResults);
    bindGifResults();
    emit sourceChanged();
}

void ChatSuggestController::bindGifResults() {
    disconnect(m_gifResults);
    if (Network::ZaloClient* zalo = client())
        m_gifResults = connect(zalo->gifs(), &Network::GifLibrary::resultsChanged, this, &ChatSuggestController::applyGifResults);
}

void ChatSuggestController::applyGifResults() {
    Network::ZaloClient* zalo = client();
    if (!zalo || m_mode != QLatin1String("gif")) return;
    setItems(zalo->gifs()->results());
    setIndex(0);
}

void ChatSuggestController::setIsGroup(bool isGroup) {
    if (m_isGroup == isGroup) return;
    m_isGroup = isGroup;
    emit isGroupChanged();
}

void ChatSuggestController::setAllHint(const QString& allHint) {
    if (m_allHint == allHint) return;
    m_allHint = allHint;
    emit allHintChanged();
}

void ChatSuggestController::setMode(const QString& mode) {
    if (m_mode == mode) return;
    m_mode = mode;
    emit modeChanged();
}

void ChatSuggestController::setItems(const QVariantList& items) {
    if (m_items.isEmpty() && items.isEmpty()) return;
    m_items = items;
    emit itemsChanged();
}

void ChatSuggestController::setIndex(int index) {
    if (m_index == index) return;
    m_index = index;
    emit indexChanged();
}

void ChatSuggestController::invalidate() {
    m_lastText.clear();
    m_lastCursor = -1;
}

void ChatSuggestController::close() {
    if (m_mode.isEmpty() && m_items.isEmpty() && m_start < 0) return;
    setMode(QString());
    setItems(QVariantList());
    m_start = -1;
    setIndex(0);
    invalidate();
}

void ChatSuggestController::update(const QString& composed, int cursor) {
    if (composed == m_lastText && cursor == m_lastCursor) return;
    m_lastText = composed;
    m_lastCursor = cursor;
    if (!m_source) return;
    const QString before = composed.left(std::clamp<qsizetype>(cursor, 0, composed.size()));
    if (m_source->gifMatch(before)) {
        Network::ZaloClient* zalo = client();
        m_gifQuery = m_source->gifQuery(before);
        setMode(QStringLiteral("gif"));
        m_start = 0;
        setIndex(0);
        setItems(zalo ? zalo->gifs()->results() : QVariantList());
        m_gifTimer.start();
        return;
    }
    const int mentionAt = m_isGroup ? m_source->mentionStart(before) : -1;
    if (mentionAt >= 0) {
        setItems(m_source->mentionCandidates(m_source->mentionQuery(before), m_allHint));
        setMode(QStringLiteral("mention"));
        m_start = mentionAt;
        setIndex(0);
        return;
    }
    if (m_source->quickMatch(before) && m_source->hasQuickMessages()) {
        setItems(m_source->quickMatches(m_source->quickQuery(before), 8));
        setMode(QStringLiteral("quick"));
        m_start = 0;
        setIndex(0);
        return;
    }
    close();
}

void ChatSuggestController::accept(int at, const QString& composed, int cursor) {
    if (at < 0 || at >= count() || !m_source) return;
    const QVariantMap item = m_items.at(at).toMap();
    const QString mode = m_mode;
    const int start = m_start;
    Network::ZaloClient* zalo = client();
    if (zalo) {
        Models::RichComposer* composer = zalo->composer();
        composer->resetPreedit();
        const int end = cursor - std::max(0, int(composed.size()) - composer->plainLength());
        if (mode == QLatin1String("mention")) {
            const QString name = item.value(QStringLiteral("insertName")).toString();
            composer->insertMention(item.value(QStringLiteral("uid")).toString(),
                                    name.isEmpty() ? item.value(QStringLiteral("name")).toString() : name, start, end);
        } else if (mode == QLatin1String("quick")) {
            composer->replaceRange(0, composer->plainLength(), item.value(QStringLiteral("text")).toString());
        } else if (mode == QLatin1String("gif")) {
            composer->replaceRange(0, end, QString());
            zalo->sendGifFromUrl(item.value(QStringLiteral("url")).toString());
        }
    }
    close();
}

}
