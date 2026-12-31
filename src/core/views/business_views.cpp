#include "views/business_views.h"

#include <QDateTime>
#include <QTime>

namespace Zalos::Core::Views {

namespace {

QString pick(bool english, const char* vi, const char* en) {
    return QString::fromUtf8(english ? en : vi);
}

}

QString businessCategoryText(int code, bool english) {
    switch (code) {
    case 1: return pick(english, "Bất động sản", "Real Estate");
    case 2: return pick(english, "Công nghệ & Thiết bị", "Technology & Devices");
    case 3: return pick(english, "Du lịch & Lưu trú", "Travel & Hospitality");
    case 4: return pick(english, "Giáo dục & Đào tạo", "Education & Training");
    case 5: return pick(english, "Mua sắm & Bán lẻ", "Shopping & Retail");
    case 6: return pick(english, "Mỹ phẩm & Làm đẹp", "Cosmetics & Beauty");
    case 7: return pick(english, "Nhà hàng & Quán", "Restaurant & Cafe");
    case 8: return pick(english, "Ô tô & Xe máy", "Auto & Motorbike");
    case 9: return pick(english, "Thời trang & May mặc", "Fashion & Apparel");
    case 10: return pick(english, "Thực phẩm & Đồ uống", "Food & Beverage");
    case 11: return pick(english, "Truyền thông & Giải trí", "Media & Entertainment");
    case 12: return pick(english, "Truyền thông nội bộ", "Internal Communications");
    case 13: return pick(english, "Vận tải", "Transportation");
    case 14: return pick(english, "Viễn thông", "Telecommunications");
    default: return pick(english, "Dịch vụ khác", "Other Services");
    }
}

QString businessAutoReplyScopeText(int scope, bool english) {
    switch (scope) {
    case 1: return pick(english, "Người lạ", "Strangers");
    case 2: return pick(english, "Bạn bè cụ thể", "Specific friends");
    case 3: return pick(english, "Bạn bè (trừ một số người)", "Friends except");
    default: return pick(english, "Mọi người", "Everyone");
    }
}

int businessMinuteOfDay(qint64 epochMs) {
    const QTime time = QDateTime::fromMSecsSinceEpoch(epochMs).time();
    return time.hour() * 60 + time.minute();
}

QString businessMinuteLabel(int minuteOfDay) {
    const int minute = qBound(0, minuteOfDay, 24 * 60 - 1);
    return QStringLiteral("%1:%2").arg(minute / 60, 2, 10, QLatin1Char('0')).arg(minute % 60, 2, 10, QLatin1Char('0'));
}

BusinessProfileView::BusinessProfileView(QObject* parent) : QObject(parent) {}

void BusinessProfileView::apply(const QVariantMap& map, bool english) {
    m_pkgId = map.value(QStringLiteral("pkgId")).toInt();
    m_categoryLabel = businessCategoryText(map.value(QStringLiteral("cate")).toInt(), english);
    m_addr = map.value(QStringLiteral("addr")).toString();
    m_email = map.value(QStringLiteral("email")).toString();
    m_website = map.value(QStringLiteral("website")).toString();
    m_desc = map.value(QStringLiteral("desc")).toString();
    const QString slug = map.value(QStringLiteral("ctaCatalog")).toString();
    m_publicCatalogUrl = slug.isEmpty() ? QString() : QStringLiteral("https://catalog.zalo.me/") + slug;
    emit changed();
}

BusinessCatalogView::BusinessCatalogView(QObject* parent) : QObject(parent) {}

void BusinessCatalogView::apply(const QVariantMap& map) {
    m_catalogId = map.value(QStringLiteral("id")).toString();
    m_name = map.value(QStringLiteral("name")).toString();
    m_isDefault = map.value(QStringLiteral("isDefault")).toBool();
    m_totalProduct = map.value(QStringLiteral("totalProduct")).toInt();
    m_path = map.value(QStringLiteral("path")).toString();
    emit changed();
}

BusinessProductView::BusinessProductView(QObject* parent) : QObject(parent) {}

void BusinessProductView::apply(const QVariantMap& map, const QString& fallbackCatalogId) {
    m_productId = map.value(QStringLiteral("productId")).toString();
    const QString catalogId = map.value(QStringLiteral("catalogId")).toString();
    m_catalogId = catalogId.isEmpty() ? fallbackCatalogId : catalogId;
    m_name = map.value(QStringLiteral("name")).toString();
    m_price = map.value(QStringLiteral("price")).toString();
    const QString currency = map.value(QStringLiteral("currency")).toString();
    m_priceLabel = m_price + QStringLiteral(" ") + (currency.isEmpty() ? QStringLiteral("₫") : currency);
    m_description = map.value(QStringLiteral("description")).toString();
    m_photos = map.value(QStringLiteral("photos")).toStringList();
    m_image = m_photos.isEmpty() ? QString() : m_photos.first();
    m_createTime = map.value(QStringLiteral("createTime")).toLongLong();
    emit changed();
    setSelected(false);
}

void BusinessProductView::setSelected(bool selected) {
    if (m_selected == selected) return;
    m_selected = selected;
    emit selectedChanged();
}

BusinessAutoReplyView::BusinessAutoReplyView(QObject* parent) : QObject(parent) {}

void BusinessAutoReplyView::apply(const QVariantMap& map, bool english) {
    m_ruleId = map.value(QStringLiteral("id")).toLongLong();
    m_content = map.value(QStringLiteral("content")).toString();
    m_enable = map.value(QStringLiteral("enable")).toBool();
    m_scope = map.value(QStringLiteral("scope")).toInt();
    m_scopeIndex = m_scope == 1 ? 1 : 0;
    m_scopeLabel = businessAutoReplyScopeText(m_scope, english);
    m_startTime = map.value(QStringLiteral("startTime")).toLongLong();
    m_startMinute = businessMinuteOfDay(m_startTime);
    m_endMinute = businessMinuteOfDay(map.value(QStringLiteral("endTime")).toLongLong());
    m_timeRangeLabel = m_startMinute == m_endMinute
        ? pick(english, "Cả ngày", "All day")
        : QStringLiteral("%1 – %2").arg(businessMinuteLabel(m_startMinute), businessMinuteLabel(m_endMinute));
    m_uids = map.value(QStringLiteral("uids")).toStringList();
    emit changed();
}

BusinessProductDraft::BusinessProductDraft(QObject* parent) : QObject(parent) {}

void BusinessProductDraft::load(const BusinessProductView* product) {
    m_state = product ? State{product->productId(), product->name(), product->price(), product->description(), product->createTime()} : State{};
    emit changed();
}

BusinessAutoReplyDraft::BusinessAutoReplyDraft(QObject* parent) : QObject(parent) {}

void BusinessAutoReplyDraft::startCreate() {
    m_state = {};
    emit changed();
}

void BusinessAutoReplyDraft::startEdit(BusinessAutoReplyView* rule, int minutesPerStep) {
    if (!rule || minutesPerStep <= 0) return;
    m_state.ruleId = rule->ruleId();
    m_state.scope = rule->scope();
    m_state.scopeEditable = rule->scopeEditable();
    m_state.scopeLabel = rule->scopeLabel();
    m_state.enable = rule->enable();
    m_state.content = rule->content();
    m_state.scopeIndex = rule->scopeIndex();
    m_state.rangeIndex = rule->allDay() ? 0 : 1;
    m_state.startIndex = rule->startMinute() / minutesPerStep;
    m_state.endIndex = rule->endMinute() / minutesPerStep;
    emit changed();
}

}
