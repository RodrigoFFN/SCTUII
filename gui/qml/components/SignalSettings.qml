import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var design
    required property var defaults
    readonly property var maps: simulation.mapEditor
    readonly property var node: maps.selected
    readonly property var plan: node.signal || {}
    readonly property bool custom: !!plan.custom
    readonly property bool hasNS: node.hasNS!==false
    readonly property bool hasEO: node.hasEO!==false
    readonly property bool firstNS: !hasEO || (hasNS && first.currentIndex===0)
    readonly property real cycleTotal: (hasNS?ns.value:0)+(hasEO?eo.value:0)+((hasNS && hasEO)?2:1)*red.value
    spacing: 9
    enabled: !maps.locked
    function apply(custom) {
        if(node.kind!=="crossing")return
        maps.setSignalPlan(node.id,custom,ns.value,eo.value,red.value,delay.value,first.currentIndex===0,policy.currentIndex===1)
    }
    component Caption: Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: root.design.muted; font.pixelSize: 11 }
    component Field: UiSpinBox { milliseconds: true; design: root.design; Layout.preferredWidth: 112; stepSize: 100; onValueModified: root.apply(true) }
    Label { text: "Semáforos de este cruce"; color: root.design.text; font.pixelSize: 14; font.weight: Font.DemiBold; Layout.fillWidth: true }
    Caption { text: "Verde independiente por eje; los sentidos opuestos comparten tiempo." }
    UiCheckBox {
        id: inherit; objectName: "inheritSignalSettings"; design: root.design
        text: "Usar ajustes generales"; checked: !root.custom
        onClicked: root.apply(!checked)
    }
    Caption { text: "Tiempos en milisegundos · 1 000 ms = 1 s" }
    GridLayout {
        columns: 2; rowSpacing: 9; columnSpacing: 6; Layout.fillWidth: true
        Label { text: root.hasNS?"Verde Norte–Sur":"N–S sin entrada"; color: root.maps.selectedSignalAxis==="ns" ? root.design.accent : root.design.text; font.weight: root.maps.selectedSignalAxis==="ns"?Font.DemiBold:Font.Normal; font.pixelSize: 12; Layout.fillWidth: true }
        Field { id: ns; enabled:root.hasNS; objectName: "signalGreenNS"; from: 100; to: 10000; value: root.custom ? root.plan.greenNS : root.defaults.green; Accessible.name: "Verde Norte Sur en milisegundos" }
        Label { text: root.hasEO?"Verde Este–Oeste":"E–O sin entrada"; color: root.maps.selectedSignalAxis==="eo" ? root.design.eo : root.design.text; font.weight: root.maps.selectedSignalAxis==="eo"?Font.DemiBold:Font.Normal; font.pixelSize: 12; Layout.fillWidth: true }
        Field { id: eo; enabled:root.hasEO; objectName: "signalGreenEO"; from: 100; to: 10000; value: root.custom ? root.plan.greenEO : root.defaults.green; Accessible.name: "Verde Este Oeste en milisegundos" }
        Label { text: "Ambos en rojo"; color: root.design.text; font.pixelSize: 12; Layout.fillWidth: true }
        Field { id: red; objectName: "signalAllRed"; from: 20; to: 5000; stepSize: 50; value: root.custom ? root.plan.allRed : root.defaults.red; Accessible.name: "Intervalo de despeje con ambos en rojo" }
    }
    Caption { text: "El intervalo en rojo permite despejar el cruce." }
    Label { text: "Comportamiento"; font.weight: Font.DemiBold; font.pixelSize: 12; color: root.design.text; Layout.topMargin: 3 }
    UiComboBox {
        id: policy; objectName: "signalPolicy"; design: root.design; Layout.fillWidth: true
        model: ["Tiempos fijos", "Ajustar según las colas"]
        currentIndex: (root.custom ? root.plan.adaptive : root.defaults.adaptive)?1:0
        onActivated: root.apply(true)
        Accessible.name: "Política de este cruce"
    }
    RowLayout {
        Layout.fillWidth: true
        Label { text: "Empieza en verde"; color: root.design.text; font.pixelSize: 12; Layout.fillWidth: true }
        UiComboBox { id: first; enabled:root.hasNS && root.hasEO; objectName: "signalFirstAxis"; design: root.design; Layout.preferredWidth: 112; model: ["N–S", "E–O"]; currentIndex: !root.hasNS || (root.hasEO && root.custom && root.plan.first==="eo")?1:0; onActivated: root.apply(true); Accessible.name: "Primer eje en verde" }
    }
    RowLayout {
        Layout.fillWidth: true
        Label { text: "Retraso inicial"; color: root.design.text; font.pixelSize: 12; Layout.fillWidth: true }
        Field { id: delay; objectName: "signalOffset"; from: 0; to: 30000; value: root.custom ? root.plan.offset : 0; Accessible.name: "Retraso inicial del cruce en milisegundos" }
    }
    Caption { text: "Retrasa el primer verde respecto a los demás cruces." }
    Label { text: "VISTA DEL CICLO"; color: root.design.muted; font.pixelSize: 10; font.letterSpacing: 0.8; Layout.topMargin: 4 }
    Row {
        Layout.fillWidth: true; Layout.preferredHeight: 24; spacing: 2
        readonly property real total: root.cycleTotal
        Repeater {
            model: root.hasNS && root.hasEO ? [root.firstNS?ns.value:eo.value,red.value,root.firstNS?eo.value:ns.value,red.value] : [root.hasNS?ns.value:eo.value,red.value]
            Rectangle {
                required property int index; required property int modelData
                height: 24; width: (parent.width-(root.hasNS && root.hasEO?6:2))*modelData/parent.total
                color: index%2 ? root.design.red : (index===0)===root.firstNS ? root.design.ns : root.design.eo
                Label { anchors.centerIn: parent; visible: parent.width>38; text: index%2 ? "Rojo" : (index===0)===root.firstNS?"N–S":"E–O"; color: "white"; font.pixelSize: 10 }
            }
        }
    }
    Caption { text: policy.currentIndex===1 ? "Verdes base: el motor los ajustará según las colas de este cruce." : "Ciclo base: "+(root.cycleTotal/1000).toFixed(2)+" s. Si un vehículo sigue cruzando, el otro eje espera." }
}
