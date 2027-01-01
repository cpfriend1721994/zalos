#include "views/edit_menu_model.h"

#include "network/zalo_client.h"
#include "platform/language.h"
#include "platform/shortcut_map.h"

#include <QMetaMethod>
#include <QMetaProperty>

namespace Zalos::Core::Views {

using Platform::L;

namespace {

struct FormatChoice {
    const char* row;
    const char* style;
    const char* icon;
    const char* vi;
    const char* en;
    const char* keys;
};

constexpr FormatChoice kStyles[] = {
    {"editFormatBold", "b", "format_bold", "In đậm", "Bold", "Ctrl+B"},
    {"editFormatItalic", "i", "format_italic", "In nghiêng", "Italic", "Ctrl+I"},
    {"editFormatUnderline", "u", "format_underlined", "Gạch chân", "Underline", "Ctrl+U"},
    {"editFormatStrike", "s", "format_strikethrough", "Gạch ngang", "Strikethrough", "Ctrl+Shift+X"},
};

constexpr FormatChoice kSizes[] = {
    {"editFormatGiant", "f_20", "format_size", "Chữ rất lớn", "Giant text", ""},
    {"editFormatLarge", "f_18", "format_size", "Chữ lớn", "Large text", ""},
    {"editFormatSmall", "f_13", "format_size", "Chữ nhỏ", "Small text", ""},
};

constexpr FormatChoice kLists[] = {
    {"editFormatBullets", "lst_1", "format_list_bulleted", "Danh sách gạch đầu dòng", "Bulleted list", ""},
    {"editFormatNumbers", "lst_2", "format_list_numbered", "Danh sách đánh số", "Numbered list", ""},
};

}

EditMenuModel::EditMenuModel(QObject* parent) : ActionMenuModel(parent) {}

void EditMenuModel::setTarget(QQuickItem* target) {
    if (m_target == target) return;
    if (m_target) disconnect(m_target, nullptr, this, nullptr);
    m_target = target;
    const QMetaMethod update = metaObject()->method(metaObject()->indexOfSlot("refreshSoon()"));
    for (const char* name : {"text", "selectedText", "canUndo", "canRedo", "readOnly", "echoMode"}) {
        const int index = target ? target->metaObject()->indexOfProperty(name) : -1;
        if (index < 0) continue;
        const QMetaProperty property = target->metaObject()->property(index);
        if (property.hasNotifySignal()) connect(target, property.notifySignal(), this, update);
    }
    refresh();
    emit inputsChanged();
}

void EditMenuModel::refreshSoon() {
    if (m_refreshQueued) return;
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refresh();
    }, Qt::QueuedConnection);
}

void EditMenuModel::run(const char* action) {
    if (!m_target) return;
    m_target->forceActiveFocus();
    const bool plain = qstrcmp(action, "pastePlain") == 0;
    if (m_formattingEnabled && (plain || qstrcmp(action, "paste") == 0) && m_client->pasteToComposer(!plain)) return;
    if (qstrcmp(action, "delete") == 0) {
        QMetaObject::invokeMethod(m_target, "remove", Q_ARG(int, m_target->property("selectionStart").toInt()),
                                  Q_ARG(int, m_target->property("selectionEnd").toInt()));
        return;
    }
    QMetaObject::invokeMethod(m_target, action);
}

void EditMenuModel::addEdit(MenuRows& rows, const char* action, const char* vi, const char* en, bool enabled) {
    const QString id = QString::fromLatin1(action);
    rows.add(QStringLiteral("editMenu_") + id, "", L(vi, en), [this, action] { run(action); })
        .enabled(enabled)
        .shortcut(m_client->shortcuts()->primaryText(QStringLiteral("edit.") + id));
}

void EditMenuModel::fill(MenuRows& rows) {
    if (!m_target) return;
    const bool editable = !on("readOnly");
    const bool secret = m_target->property("echoMode").toInt() != 0;
    const bool selected = holds("selectedText");
    addEdit(rows, "undo", "Hoàn tác", "Undo", editable && on("canUndo"));
    addEdit(rows, "redo", "Làm lại", "Redo", editable && on("canRedo"));
    rows.divider("editHistoryDivider");
    if (!secret) {
        addEdit(rows, "cut", "Cắt", "Cut", editable && selected);
        addEdit(rows, "copy", "Sao chép", "Copy", selected);
    }
    addEdit(rows, "paste", "Dán", "Paste", editable);
    if (m_formattingEnabled) addEdit(rows, "pastePlain", "Dán không định dạng", "Paste as plain text", editable);
    addEdit(rows, "delete", "Xóa", "Delete", editable && selected);
    if (m_formattingEnabled && editable) {
        rows.divider("editFormatDivider");
        rows.submenu(QStringLiteral("editMenuFormatting"), "", L("Định dạng", "Formatting"), QStringLiteral("editMenuFormatSubmenu"), 200,
                     [this](MenuRows& choices) { addFormatting(choices); });
    }
    rows.divider("editSelectDivider");
    addEdit(rows, "selectAll", "Chọn tất cả", "Select all", holds("text"));
}

void EditMenuModel::addFormatting(MenuRows& rows) {
    const bool selected = holds("selectedText");
    const auto add = [&rows](const FormatChoice& choice, bool enabled, const MenuRows::Action& action) {
        rows.add(QString::fromLatin1(choice.row), choice.icon, L(choice.vi, choice.en), action)
            .enabled(enabled)
            .shortcut(QString::fromLatin1(choice.keys));
    };
    for (const FormatChoice& choice : kStyles) {
        add(choice, selected, [this, style = choice.style] { emit formatStyleRequested(QString::fromLatin1(style)); });
    }
    rows.divider("editSizeDivider");
    for (const FormatChoice& choice : kSizes) {
        add(choice, selected, [this, style = choice.style] { emit formatStyleRequested(QString::fromLatin1(style)); });
    }
    rows.divider("editListDivider");
    for (const FormatChoice& choice : kLists) {
        add(choice, !on("readOnly"), [this, style = choice.style] { emit formatListRequested(QString::fromLatin1(style)); });
    }
    rows.divider("editClearDivider");
    rows.add(QStringLiteral("editFormatClear"), "format_clear", L("Xóa định dạng", "Clear formatting"), [this] { emit clearFormattingRequested(); })
        .enabled(holds("text"))
        .shortcut(QStringLiteral("Ctrl+Shift+N"));
}

}
