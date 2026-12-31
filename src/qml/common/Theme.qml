pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ThemeTokens {
    id: root

    function dp(px: int): int {
        return px <= 0 ? 0 : Math.max(1, Math.round(px * root.uiScale));
    }

    function emojiPx(px: int): int {
        return Math.max(12, Math.round(px * root.uiScale));
    }
}
