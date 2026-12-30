pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    function toSource(url: var): string {
        return TextUtils.mediaSourceUrl(url);
    }
    function toRoundedSource(url: var, radiusPx: int, topOnly: bool, crop: bool, boxW: int, boxH: int): string {
        return TextUtils.roundedMediaSourceUrl(url, radiusPx, topOnly, crop, boxW, boxH);
    }
    function toFrostedRoundedSource(url: var, radiusPx: int, topOnly: bool, crop: bool, boxW: int, boxH: int,
                                    blurPx: int, tint: color, tintContrast: int): string {
        return TextUtils.roundedMediaSourceUrl(url, radiusPx, topOnly, crop, boxW, boxH, blurPx, tint, tintContrast);
    }
}
