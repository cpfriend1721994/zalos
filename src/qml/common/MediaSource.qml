pragma Singleton
import QtQuick
import Zalos

QtObject {
    function toSource(url: var): string {
        return TextUtils.mediaSourceUrl(url);
    }
}
