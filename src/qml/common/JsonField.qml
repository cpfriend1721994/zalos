pragma Singleton
import QtQml

QtObject {
    function str(obj: var, key: string): string {
        return obj ? String(obj[key] || "") : "";
    }

    function num(obj: var, key: string): real {
        return obj ? Number(obj[key] || 0) : 0;
    }

    function flag(obj: var, key: string): bool {
        return !!(obj && obj[key]);
    }
}
