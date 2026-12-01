import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var design
    property bool editing: false
    signal modeRequested(bool edit)
    property bool leftPanelOpen: true
    property bool rightPanelOpen: true
    signal toggleLeft()
    signal toggleRight()
    signal helpRequested()
    signal experimentsRequested()
    readonly property string stateText: simulation.stopping?"Deteniendo…":simulation.status.error.length?"Error":simulation.status.paused?"Pausada":simulation.status.activeIncidents>0?"Incidente activo":simulation.status.running?"En ejecución":simulation.status.finished?(simulation.status.stopped?"Detenida":"Finalizada"):"Lista"
    readonly property string stateIcon: simulation.status.error.length || simulation.status.activeIncidents>0?"!":simulation.status.paused?"Ⅱ":simulation.status.running?"▷":simulation.status.finished?"✓":"○"
    color: design.header
    function time(ms) {
        var sec=Math.floor(ms/1000)
        return (Math.floor(sec/60)<10?"0":"")+Math.floor(sec/60)+":"+(sec%60<10?"0":"")+(sec%60)+"."+Math.floor(ms%1000/100)
    }
    RowLayout {
        anchors.fill: parent; anchors.leftMargin: 18; anchors.rightMargin: 20; spacing: 12
        Item {
            Layout.preferredWidth: 26; Layout.preferredHeight: 32
            Rectangle { x: 8; width: 10; height: 28; radius: 1; color: "#e0eeea" }
            Rectangle { y: 9; width: 26; height: 10; radius: 1; color: "#e0eeea" }
            Rectangle { x: 12; y: 1; width: 2; height: 6; color: root.design.header }
            Rectangle { x: 12; y: 21; width: 2; height: 6; color: root.design.header }
            Rectangle { x: 1; y: 13; width: 6; height: 2; color: root.design.header }
            Rectangle { x: 20; y: 13; width: 5; height: 2; color: root.design.header }
        }
        Label { text: "SimTrrafic"; font.pixelSize: 19; font.weight: Font.DemiBold; color: "#f5f8f7" }
        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; Layout.leftMargin: 6; Layout.rightMargin: 6; color: "#4a5d61" }
        Repeater {
            model: ["Simulación", "Editor de mapas"]
            Button {
                required property int index
                required property string modelData
                objectName: index===1 ? "editorTab" : "simulationTab"
                text: modelData; enabled: !simulation.status.running || index===0
                implicitHeight: 34; implicitWidth: index===1 ? 130 : 100
                contentItem: Text { text: parent.text; color: "#edf3f1"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                activeFocusOnTab:true
                ToolTip.visible:hovered;ToolTip.text:enabled?text:"Detén la simulación para editar el mapa."
                background: Rectangle { border.width:parent.activeFocus?2:0;border.color:root.design.headerText;radius: 4; color: root.editing===(parent.index===1) ? "#365952" : "transparent"; opacity: parent.enabled?1:0.45 }
                onClicked: root.modeRequested(index===1)
            }
        }
        Item { Layout.fillWidth: true }
        Button {
            objectName:"leftPanelToggle";text:root.leftPanelOpen?"◂ Panel":"▸ Panel";implicitHeight:34;implicitWidth:76
            onClicked:root.toggleLeft();Accessible.name:root.leftPanelOpen?"Ocultar panel izquierdo":"Mostrar panel izquierdo"
            ToolTip.visible:hovered;ToolTip.text:Accessible.name
            contentItem:Text{text:parent.text;color:root.design.headerText;font.pixelSize:12;verticalAlignment:Text.AlignVCenter;horizontalAlignment:Text.AlignHCenter}
            background:Rectangle{color:parent.hovered?"#365952":"transparent";radius:4;border.width:parent.activeFocus?2:1;border.color:"#75958f"}
        }
        Button {
            objectName:"rightPanelToggle";text:root.rightPanelOpen?"Panel ▸":"Panel ◂";implicitHeight:34;implicitWidth:76
            onClicked:root.toggleRight();Accessible.name:root.rightPanelOpen?"Ocultar panel derecho":"Mostrar panel derecho"
            ToolTip.visible:hovered;ToolTip.text:Accessible.name
            contentItem:Text{text:parent.text;color:root.design.headerText;font.pixelSize:12;verticalAlignment:Text.AlignVCenter;horizontalAlignment:Text.AlignHCenter}
            background:Rectangle{color:parent.hovered?"#365952":"transparent";radius:4;border.width:parent.activeFocus?2:1;border.color:"#75958f"}
        }
        Button {
            objectName:"editorHelpButton";text:"?";implicitHeight:34;implicitWidth:34;onClicked:root.helpRequested();Accessible.name:"Ayuda y atajos"
            ToolTip.visible:hovered;ToolTip.text:Accessible.name
            contentItem:Text{text:parent.text;color:root.design.headerText;font.pixelSize:16;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter}
            background:Rectangle{color:parent.hovered?"#365952":"transparent";radius:4;border.width:parent.activeFocus?2:1;border.color:"#75958f"}
        }
        Rectangle {
            Layout.preferredHeight:32;Layout.preferredWidth:stateLabel.implicitWidth+24;radius:4
            color:simulation.status.error.length || simulation.status.activeIncidents>0?"#704238":simulation.status.paused?"#665326":simulation.status.running?"#365952":"#354c50"
            Label {id:stateLabel;objectName:"simulationStateBadge";anchors.centerIn:parent;text:root.stateIcon+"  "+root.stateText;color:root.design.headerText;font.pixelSize:12}
        }
        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; Layout.leftMargin: 8; Layout.rightMargin: 8; color: "#4a5d61" }
        Label { text: "TIEMPO"; color: "#b9cacc"; font.pixelSize: 9; font.letterSpacing: 1 }
        Label { text: root.time(simulation.status.elapsed); font.family: Qt.platform.os === "windows" ? "Consolas" : "DejaVu Sans Mono"; font.pixelSize: 18; Layout.preferredWidth: 96; color: "#edf3f1" }
    }
}
