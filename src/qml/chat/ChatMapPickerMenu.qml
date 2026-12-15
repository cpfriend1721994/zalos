pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: mapPickerMenu
    objectName: "locationMapPickerMenu"
    signal providerChosen(string provider)
    minMenuWidth: Theme.dp(180)
    contentItem: ColumnLayout {
        spacing: Theme.dp(2)
        ListModel {
            id: chatMapProvidersModel
            ListElement { provider: "google"; title: "Google Maps"; iconName: "map_google" }
            ListElement { provider: "apple"; title: "Apple Maps"; iconName: "map_apple" }
            ListElement { provider: "osm"; title: "OpenStreetMap"; iconName: "map_osm" }
            ListElement { provider: "here"; title: "HERE WeGo"; iconName: "map_here" }
            ListElement { provider: "waze"; title: "Waze"; iconName: "map_waze" }
            ListElement { provider: "vietmap"; title: "Vietmap"; iconName: "map_vietmap" }
        }
        Repeater {
            model: chatMapProvidersModel
            delegate: ZMenuRow {
                id: mapPickRow
                required property string provider
                required property string title
                required property string iconName
                objectName: "mapPickItem_" + mapPickRow.provider
                icon: mapPickRow.iconName
                label: mapPickRow.title
                onTriggered: {
                    mapPickerMenu.providerChosen(mapPickRow.provider);
                    mapPickerMenu.close();
                }
            }
        }
    }
}
