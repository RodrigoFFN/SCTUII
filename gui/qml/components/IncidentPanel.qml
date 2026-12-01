import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var design
    readonly property int selectedId: simulation.incidentIds[incidentChoice.currentIndex] || 0
    readonly property var incident: simulation.incidentStates[String(selectedId)] || ({})
    spacing: 8
    RowLayout {
        Layout.fillWidth:true
        Label { text:root.incident.collision?"Accidentes":"Bloqueos";color:root.design.text;font.pixelSize:15;font.weight:Font.DemiBold;Layout.fillWidth:true }
        Label {text:(simulation.status.activeIncidents || 0)+((simulation.status.activeIncidents || 0)===1?" activo":" activos");color:root.design.amber;font.pixelSize:11}
    }
    UiComboBox {
        id:incidentChoice;objectName:"incidentChoice";design:root.design;Layout.fillWidth:true
        model:simulation.incidentIds;displayText:(root.incident.collision?"Choque #":"Bloqueo #")+root.selectedId
        Accessible.name:"Incidente que quieres consultar"
        Connections {target:simulation;function onIncidentListChanged(){incidentChoice.currentIndex=simulation.incidentIds.length-1}}
    }
    Label {objectName:"incidentState";text:root.incident.collision ? (root.incident.active?"Choque detectado":"Vehículos eliminados") : root.incident.active ? "Vía bloqueada" : root.incident.cancelled ? "Cancelado al detener" : "Vía despejada";color:root.incident.active?root.design.amber:root.design.accent;font.weight:Font.DemiBold;Layout.fillWidth:true}
    Label {text:root.incident.node?"Punto #"+root.incident.node+" · cerrado completo":"Calle "+(root.incident.road || "")+" · "+(root.incident.allLanes?"todos los carriles de este sentido":"carril "+(root.incident.laneNumber || 1));color:root.design.text;font.pixelSize:11;wrapMode:Text.WordWrap;Layout.fillWidth:true}
    Label {text:root.incident.active ? (root.incident.duration ? (root.incident.collision?"Desaparecen en ":"Despeje en ")+Math.ceil((root.incident.remaining || 0)/1000)+" s" : "Despeje manual · "+((root.incident.elapsed || 0)/1000).toFixed(1)+" s") : "Duración: "+((root.incident.elapsed || 0)/1000).toFixed(1)+" s";color:root.design.muted;font.pixelSize:11;Layout.fillWidth:true}
    Label {text:(root.incident.affected || 0)+" afectados · cola máx.: "+(root.incident.maxQueue || 0);color:root.design.muted;font.pixelSize:11;Layout.fillWidth:true}
    Label {visible:!!root.incident.collision;text:"2 vehículos accidentados · sin sumar a completados";color:root.design.amber;font.pixelSize:11;wrapMode:Text.WordWrap;Layout.fillWidth:true}
    RowLayout {
        Layout.fillWidth:true;spacing:6
        UiButton {objectName:"inspectIncidentVehicle";design:root.design;text:"Ubicar";Layout.fillWidth:true;implicitWidth:0;onClicked:simulation.selectVehicle(root.incident.vehicle)}
        UiButton {objectName:"resolveIncidentButton";design:root.design;text:root.incident.collision?"Retirar ahora":"Despejar";primary:true;Layout.fillWidth:true;implicitWidth:0;enabled:!simulation.status.paused && !!root.incident.active && simulation.status.running && !simulation.stopping;onClicked:simulation.resolveIncident(root.selectedId)}
    }
    Rectangle { Layout.fillWidth:true;Layout.preferredHeight:1;color:root.design.border;Layout.topMargin:5;Layout.bottomMargin:4 }
}
