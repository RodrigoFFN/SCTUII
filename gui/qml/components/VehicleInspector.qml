import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var design
    readonly property var vehicle: simulation.selectedVehicle
    spacing: 9
    RowLayout {
        Layout.fillWidth: true
        Label { text: (root.vehicle.type || "Vehículo")+" #"+(root.vehicle.id || ""); font.pixelSize:16; font.weight:Font.DemiBold; color:root.design.text; Layout.fillWidth:true }
        UiButton { objectName:"closeVehicleInspector"; design:root.design; text:"×"; implicitWidth:30; implicitHeight: 32; Accessible.name:"Cerrar detalle del vehículo"; onClicked:simulation.clearVehicleSelection() }
    }
    Label { objectName:"vehicleWaitReason"; text:root.vehicle.state || ""; color:root.vehicle.waiting ? root.design.amber : root.design.accent; font.weight:Font.DemiBold; wrapMode:Text.WordWrap; Layout.fillWidth:true }
    Label { text:"Origen "+(root.vehicle.origin || "")+" → destino "+(root.vehicle.destination || ""); color:root.design.text; font.pixelSize:12; Layout.fillWidth:true; wrapMode:Text.WordWrap }
    Label { text:"Calle "+(root.vehicle.road || "")+" · carril "+(root.vehicle.laneNumber || 1); color:root.design.muted; font.pixelSize:11; Layout.fillWidth:true }
    Label { text:"Espera acumulada: "+((root.vehicle.waitMs || 0)/1000).toFixed(1)+" s"; color:root.design.muted; font.pixelSize:11; Layout.fillWidth:true; wrapMode:Text.WordWrap }
    Label { text:"La línea amarilla muestra su recorrido completo. Pulsa otro vehículo para seguirlo."; color:root.design.muted; font.pixelSize:11; Layout.fillWidth:true; wrapMode:Text.WordWrap }
    ColumnLayout {
        visible:simulation.status.running && !root.vehicle.completed && !root.vehicle.retired && !root.vehicle.involved
        Layout.fillWidth:true;spacing:7
        Label {text:"Accidente por choque";color:root.design.text;font.weight:Font.DemiBold;Layout.fillWidth:true}
        RowLayout {
            Layout.fillWidth:true
            Label {text:"Retirar después de";color:root.design.muted;font.pixelSize:11;Layout.fillWidth:true}
            UiSpinBox {id:crashDuration;objectName:"crashDuration";design:root.design;from:1;to:120;value:2;Layout.preferredWidth:100;textFromValue:function(v){return v+" s"};valueFromText:function(t){return parseInt(t)};Accessible.name:"Segundos desde el choque hasta desaparecer"}
        }
        UiButton {objectName:"provokeCollisionButton";design:root.design;variant:"warning";symbol:"!";tooltipText:enabled?"Provoca un alcance con el vehículo de delante.":simulation.status.paused?"Reanuda antes de provocar un choque.":"Selecciona un vehículo con otro próximo delante en la misma recta.";text:"Provocar choque";Layout.fillWidth:true;enabled:!!root.vehicle.canCollide && !simulation.status.paused;onClicked:simulation.provokeCollision(root.vehicle.id,crashDuration.value)}
        Label {text:root.vehicle.canCollide?"Alcanzará al vehículo de delante. Ambos desaparecerán tras el choque y quedarán sin sumar a completados.":"Selecciona un vehículo que tenga otro delante en la misma recta. El botón se habilita cuando hay espacio antes del cruce.";color:root.design.muted;font.pixelSize:11;wrapMode:Text.WordWrap;Layout.fillWidth:true}
        UiCheckBox {id:showBlock;objectName:"showBlockControls";design:root.design;text:"Mostrar bloqueos sin choque";Layout.fillWidth:true}
    }
    ColumnLayout {
        visible:showBlock.checked && simulation.status.running && !root.vehicle.completed && !root.vehicle.retired && !root.vehicle.involved
        Layout.fillWidth:true;spacing:7
        Label { text:"Bloqueo vial · sin choque";color:root.design.text;font.weight:Font.DemiBold;Layout.fillWidth:true;Layout.topMargin:5 }
        UiComboBox {id:scope;objectName:"incidentScope";design:root.design;Layout.fillWidth:true;model:root.vehicle.node?["Cerrar este punto completo"]:["Bloquear este carril","Bloquear este sentido"];Accessible.name:"Alcance del incidente"}
        RowLayout {
            Layout.fillWidth:true;spacing:6
            UiComboBox {id:clearance;objectName:"incidentClearance";design:root.design;Layout.fillWidth:true;implicitWidth:0;model:["Despejar en","Manual"];Accessible.name:"Resolución del incidente"}
            UiSpinBox {id:duration;objectName:"incidentDuration";design:root.design;Layout.preferredWidth:100;from:1;to:120;value:5;enabled:clearance.currentIndex===0;textFromValue:function(v){return v+" s"};valueFromText:function(t){return parseInt(t)};Accessible.name:"Segundos hasta despejar"}
        }
        UiButton {objectName:"createIncidentButton";design:root.design;text:"Crear bloqueo";Layout.fillWidth:true;enabled:!simulation.status.paused && !!root.vehicle.canCreateIncident && !simulation.stopping;onClicked:simulation.createIncident(root.vehicle.id,scope.currentIndex===1,clearance.currentIndex===1?0:duration.value)}
        Label {text:root.vehicle.canCreateIncident ? (root.vehicle.node?"Se pausa todo el cruce, curva o rotonda hasta despejarlo.":"El vehículo se detendrá y reanudará su viaje al despejar la vía.") : "Espera a que termine la maniobra o elige otro vehículo disponible.";color:root.design.muted;font.pixelSize:11;wrapMode:Text.WordWrap;Layout.fillWidth:true}
    }
    Label {visible:!!root.vehicle.crashed;text:root.vehicle.retired?"Vehículo eliminado del mapa y sin sumar a completados.":"Choque detectado. Este vehículo desaparecerá al terminar el retiro automático.";color:root.design.red;font.pixelSize:11;wrapMode:Text.WordWrap;Layout.fillWidth:true}
    Rectangle { Layout.fillWidth:true; Layout.preferredHeight:1; color:root.design.border; Layout.topMargin:3; Layout.bottomMargin:3 }
}
