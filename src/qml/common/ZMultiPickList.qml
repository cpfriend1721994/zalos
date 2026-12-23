pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ColumnLayout {
    id: picker

    property alias maxCount: selectionSet.maxCount
    readonly property SelectionSet selection: selectionSet
    readonly property int selectedCount: selectionSet.count

    property alias searchField: searchInput
    property string searchObjectName: ""
    property alias searchText: searchInput.text
    property alias searchPlaceholder: searchInput.placeholderText
    property alias searchShowIcon: searchInput.showIcon
    property alias searchClearable: searchInput.clearable
    property alias searchClearObjectName: searchInput.clearObjectName
    property alias searchDebounceInterval: searchInput.debounceInterval
    property alias searchCornerRadius: searchInput.cornerRadius
    property alias searchFillColor: searchInput.fillColor
    property alias searchIdleBorderColor: searchInput.idleBorderColor
    property alias searchFocusBorderColor: searchInput.focusBorderColor
    property alias searchIconSize: searchInput.iconSize
    property alias searchFontPixelSize: searchInput.font.pixelSize
    property alias searchPlaceholderTextColor: searchInput.placeholderTextColor
    property alias searchPlaceholderOnFocus: searchInput.placeholderOnFocus
    property alias searchClearSize: searchInput.clearSize
    property alias searchClearInset: searchInput.clearInset
    property alias searchClearGap: searchInput.clearGap
    property alias searchClearIconColor: searchInput.clearIconColor
    property alias searchClearTooltip: searchInput.clearTooltip
    property alias searchRefocusOnClear: searchInput.refocusOnClear

    property bool showCountLabel: false
    property alias countText: countLabel.text
    property string countObjectName: ""
    property alias countFontPixelSize: countLabel.font.pixelSize
    property alias countFontWeight: countLabel.font.weight
    property alias countColor: countLabel.color

    readonly property alias listView: list
    property string listObjectName: ""
    property alias model: list.model
    property alias delegate: list.delegate
    property alias listSpacing: list.spacing
    property alias reuseItems: list.reuseItems
    property alias listVisible: list.visible
    readonly property alias count: list.count
    property real listMinHeight: 80
    property real listPreferredHeight: -1
    property real rowHeight: Theme.dp(52)
    property int avatarSize: 36
    property real rowRadius: Theme.dp(8)
    property real rowHorizontalInset: Theme.dp(8)
    property real rowItemSpacing: Theme.dp(12)

    readonly property alias emptyState: empty
    property alias listOverlay: listBox.data
    property string emptyObjectName: ""
    property bool emptyVisible: list.count === 0
    property alias emptyBusy: empty.busy
    property alias emptyIconName: empty.iconName
    property alias emptyTitle: empty.title
    property alias emptySubtitle: empty.subtitle
    property real emptyWidth: Math.min(list.width - Theme.dp(32), 320)

    property bool showFooter: false
    property bool showFooterDivider: false
    default property alias footerContent: footerRow.data

    signal searchRequested(string query)
    signal rowActivated(int index)

    function selectedIds(): list<string> {
        return selectionSet.ids();
    }

    function clearSelection(): void {
        selectionSet.clear();
    }

    function replaceSelection(ids: list<string>): void {
        selectionSet.replace(ids);
    }

    function toggleId(id: string): bool {
        return selectionSet.toggle(id);
    }

    function isSelected(id: string): bool {
        return selectionSet.count > 0 && selectionSet.contains(id);
    }

    function clearSearch(): void {
        searchInput.text = "";
    }

    function focusSearch(): void {
        searchInput.forceActiveFocus();
    }

    function focusList(): void {
        list.forceActiveFocus();
        if (list.currentIndex < 0 && list.count > 0) list.currentIndex = 0;
    }

    spacing: Theme.dp(10)

    SelectionSet {
        id: selectionSet
    }

    ZSearchField {
        id: searchInput
        objectName: picker.searchObjectName
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(36)
        placeholderOnFocus: false
        onSearchRequested: function(query: string): void {
            picker.searchRequested(query);
        }
        Keys.onEscapePressed: function(event: KeyEvent): void {
            if (searchInput.length > 0) {
                searchInput.text = "";
                event.accepted = true;
            } else {
                event.accepted = false;
            }
        }
    }

    ZText {
        id: countLabel
        objectName: picker.countObjectName
        visible: picker.showCountLabel
        Layout.fillWidth: true
        font.pixelSize: Theme.fontCaption
        color: ThemeManager.secondaryTextColor
    }

    Item {
        id: listBox
        Layout.fillWidth: true
        Layout.fillHeight: picker.listPreferredHeight < 0
        Layout.minimumHeight: picker.listMinHeight
        Layout.preferredHeight: picker.listPreferredHeight

        ZKeyList {
            id: list
            objectName: picker.listObjectName
            anchors.fill: listBox
            clip: true
            reuseItems: true
            spacing: 2
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            onActivated: function(index: int): void {
                picker.rowActivated(index);
            }

            delegate: ZPickRow {
                id: defaultRow
                required property SocialMemberView modelData
                readonly property string memberId: modelData.id
                readonly property bool selected: selectionSet.count > 0 && selectionSet.contains(defaultRow.memberId)
                readonly property bool blocked: !defaultRow.selected && selectionSet.maxCount > 0 && selectionSet.count >= selectionSet.maxCount
                width: list.width
                height: Math.max(picker.rowHeight, defaultRow.contentImplicitHeight + Theme.dp(10))
                radius: picker.rowRadius
                opacity: defaultRow.blocked ? 0.5 : 1.0
                interactive: !defaultRow.blocked
                checked: defaultRow.selected
                avatarUrl: defaultRow.modelData.avatar
                name: defaultRow.modelData.name
                avatarSize: picker.avatarSize
                horizontalInset: picker.rowHorizontalInset
                itemSpacing: picker.rowItemSpacing
                onToggled: selectionSet.toggle(defaultRow.memberId)
            }
        }

        ZEmptyState {
            id: empty
            objectName: picker.emptyObjectName
            visible: picker.emptyVisible
            anchors.centerIn: listBox
            width: picker.emptyWidth
        }
    }

    Rectangle {
        antialiasing: true
        visible: picker.showFooter && picker.showFooterDivider
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    RowLayout {
        id: footerRow
        visible: picker.showFooter
        Layout.fillWidth: true
        spacing: Theme.dp(8)
    }
}
