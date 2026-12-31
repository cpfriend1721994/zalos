pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Repeater {
    id: rows
    required property string namePrefix
    signal chosen(string provider)

    model: ListModel {
        ListElement { provider: "google"; title: "Google Maps"; iconName: "map_google" }
        ListElement { provider: "apple"; title: "Apple Maps"; iconName: "map_apple" }
        ListElement { provider: "osm"; title: "OpenStreetMap"; iconName: "map_osm" }
        ListElement { provider: "here"; title: "HERE WeGo"; iconName: "map_here" }
        ListElement { provider: "waze"; title: "Waze"; iconName: "map_waze" }
        ListElement { provider: "vietmap"; title: "Vietmap"; iconName: "map_vietmap" }
    }

    ZMenuRow {
        id: mapRow
        required property string provider
        required property string title
        required property string iconName
        objectName: rows.namePrefix + mapRow.provider
        icon: mapRow.iconName
        label: mapRow.title
        onTriggered: rows.chosen(mapRow.provider)
    }
}
