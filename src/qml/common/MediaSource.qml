pragma Singleton
import QtQuick
import Zalos

QtObject {
    function toSource(url: var): string {
        if (!url) return "";
        const s = TextUtils.urlText(url);
        if (TextUtils.startsWith(s, "http://") || TextUtils.startsWith(s, "https://"))
            return "image://media/" + TextUtils.urlEncode(s);
        return s;
    }
}
