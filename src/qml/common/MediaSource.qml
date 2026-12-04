pragma Singleton
import QtQuick

QtObject {
    function toSource(url: var): string {
        if (!url) return "";
        const s = String(url);
        if (s.indexOf("http://") === 0 || s.indexOf("https://") === 0)
            return "image://media/" + encodeURIComponent(s);
        return s;
    }
}
