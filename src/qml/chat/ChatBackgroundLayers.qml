pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: backgroundLayers
    z: -1
    anchors.fill: parent

    Image {
        id: bgImage
        z: -1
        anchors.fill: backgroundLayers
        clip: true
        visible: status === Image.Ready && ZaloClient.settings.chatBackgroundMode === "custom" && ZaloClient.currentConversationBackground !== ""
        opacity: ZaloClient.settings.chatBackgroundOpacity
        source: ZaloClient.settings.chatBackgroundMode === "custom" && ZaloClient.currentConversationBackground !== ""
                ? "image://cover/" + TextUtils.urlEncode(ZaloClient.currentConversationBackground) : ""
        sourceSize.width: 96
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        smooth: true
    }

    ZRoundedImage {
        id: avatarBgImage
        z: -1
        anchors.fill: backgroundLayers
        clip: true
        visible: status === Image.Ready && ZaloClient.settings.chatBackgroundMode === "avatar" && ZaloClient.currentConversationBackground !== ""
        opacity: ZaloClient.settings.chatBackgroundOpacity
        source: ZaloClient.settings.chatBackgroundMode === "avatar" ? ZaloClient.currentConversationBackground : ""
        radius: 0
        blur: Theme.glassBlur
        tint: Theme.glassTint
        tintContrast: 45
        errorGlyph: false
        fillMode: Image.PreserveAspectCrop
    }
}
