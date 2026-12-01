import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var design
    required property var signalDefaults
    readonly property var maps: simulation.mapEditor
    readonly property var selection: maps.selected
    property bool allProblems: false
    signal simulateRequested()
    color: design.panel
    component Caption: Label { color: root.design.muted; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    ScrollView {
        id: scroll; anchors { top: parent.top; bottom: actions.top; left: parent.left; right: parent.right; margins: 16 }
        clip: true; contentWidth: availableWidth; rightPadding:8
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy:contentHeight>height?ScrollBar.AlwaysOn:ScrollBar.AlwaysOff
        ColumnLayout {
            width: scroll.availableWidth; spacing: 12
            Label { text: root.selection.kind==="roundabout" ? "Rotonda "+root.selection.id : root.selection.kind==="crossing" ? (root.selection.arms===3?"Cruce en T ":"Cruce ")+root.selection.id : root.selection.kind==="road" ? "Calle seleccionada" : root.selection.kind==="access" ? "Acceso E/S · "+root.selection.id : root.selection.kind==="curve" ? "Curva 90° · "+root.selection.id : root.selection.id ? (root.selection.kind==="entry"?"Entrada ":"Salida ")+root.selection.id : "Estado del mapa"; color: root.design.text; font.pixelSize: 16; font.weight: Font.DemiBold }
            ColumnLayout {
                visible: !root.selection.id; Layout.fillWidth: true; spacing: 12
                Caption { text: root.maps.nodes.length===0 ? (root.maps.drawingTwoWay ? "Dibuja tu primera calle arrastrando sobre el mapa. Ambos extremos serán accesos de entrada y salida (E/S)." : "Dibuja tu primera calle arrastrando sobre el mapa. Su inicio será la entrada y su final, la salida.") : "Selecciona una calle para cambiar sus carriles, o un cruce para elegir semáforos o rotonda." }
                Label { text: root.maps.drawingTwoWay ? "Acceso E/S ⇄ calle ⇄ Acceso E/S" : "Entrada → calle → salida"; color: root.design.accent; font.weight: Font.DemiBold; font.pixelSize: 12; Layout.fillWidth: true }


            }
            ColumnLayout {
                visible:root.selection.kind==="crossing" || root.selection.kind==="roundabout";Layout.fillWidth:true
                Label {text:"Tipo de intersección";color:root.design.text;font.weight:Font.DemiBold}
                UiComboBox { id:intersectionType;Accessible.name:"Tipo de intersección";objectName:"intersectionType";design:root.design;Layout.fillWidth:true;model:["Cruce con semáforos","Rotonda · ceda el paso"];currentIndex:root.selection.kind==="roundabout"?1:0;onActivated:function(index){root.maps.setRoundabout(index===1);currentIndex=root.maps.selected.kind==="roundabout"?1:0};Connections{target:root.maps;function onSelectionChanged(){intersectionType.currentIndex=root.maps.selected.kind==="roundabout"?1:0}} }
                Caption {visible:root.selection.kind==="roundabout";text:"Un carril en el anillo. Los vehículos entran cuando hay espacio y ceden a quienes ya circulan. Las salidas se eligen según la ruta."}
            }
            SignalSettings { objectName: "signalSettings"; visible: root.selection.kind==="crossing"; Layout.fillWidth: true; design: root.design; defaults: root.signalDefaults }
            ColumnLayout {
                visible: root.selection.kind==="road"; Layout.fillWidth: true; spacing: 10
                Label { text:"Circulación"; color:root.design.text; font.weight:Font.DemiBold; Layout.fillWidth:true }
                UiComboBox {
                    id:roadSense; objectName:"roadDirection"; design:root.design; Layout.fillWidth:true
                    model:["Un sentido","Doble sentido"]; currentIndex:root.selection.twoWay?1:0
                    onActivated:function(index){root.maps.setStreetTwoWay(index===1);currentIndex=root.maps.selected.twoWay?1:0}
                    Connections {target:root.maps;function onSelectionChanged(){roadSense.currentIndex=root.maps.selected.twoWay?1:0}}
                    Accessible.name:"Circulación de la calle seleccionada"
                }
                UiComboBox { id:laneChoice;Accessible.name:"Carriles de la calle seleccionada";objectName:"streetLanes";design:root.design;Layout.fillWidth:true;model:["1 carril por sentido","2 carriles por sentido","3 carriles por sentido"];currentIndex:(root.selection.lanes || 1)-1;onActivated:function(index){root.maps.setStreetLanes(index+1);currentIndex=(root.maps.selected.lanes || 1)-1};Connections{target:root.maps;function onSelectionChanged(){laneChoice.currentIndex=(root.maps.selected.lanes || 1)-1}} }
                Caption { text:root.selection.twoWay ? "Carriles y colas independientes en ambos sentidos. E/S permite entrar y salir." : "Los carriles siguen las flechas. Usa Invertir dirección para cambiarlas." }

                Label { text: root.selection.twoWay ? "⇄  Ida y vuelta" : root.selection.angle===0?"Oeste → Este":root.selection.angle===180||root.selection.angle===-180?"Este → Oeste":root.selection.angle===90?"Norte → Sur":"Sur → Norte"; color: root.design.text; font.weight: Font.DemiBold; Layout.fillWidth: true }
                UiButton { objectName: "reverseRoadButton";tooltipText:enabled?"Invierte el sentido de toda la calle.":"Una calle de doble sentido ya permite ambas direcciones."; enabled:!root.selection.twoWay; design: root.design; symbol: "⇄"; text: "Invertir dirección"; Layout.fillWidth: true; onClicked: root.maps.reverseStreet() }
                UiButton { objectName: "deleteStreetButton"; variant:"danger";tooltipText:"Elimina la calle completa. Puedes recuperarla con Ctrl+Z."; design: root.design; text: "Eliminar calle completa"; Layout.fillWidth: true; onClicked: root.maps.deleteStreet() }
            }
            Caption { visible: root.selection.kind==="entry" || root.selection.kind==="exit"; text: root.selection.kind==="entry" ? "Aquí aparecen los vehículos. Arrastra este punto a lo largo de su calle para cambiar su longitud." : "Aquí termina el viaje. Arrastra este punto a lo largo de su calle para cambiar su longitud." }
            Caption { visible:root.selection.kind==="access"; text:"Este extremo recibe y despide vehículos, cada uno por su carril. La cantidad por entrada se aplica también aquí. Arrástralo a lo largo de la calle para cambiar su longitud." }
            Caption { visible:root.selection.kind==="curve"; text:"Curva de paso continuo. Pueden girar varios vehículos, reduciendo la velocidad y guardando distancia. Solo se detienen si hay una cola delante. Arrastra la esquina para moverla junto con sus calles." }
            Caption {objectName:"editorVariedRoutes";text:"Destinos: "+(root.maps.variedRoutes?"variados":"prioriza recto")+" · ajustar en Simulación"}

            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: root.design.border; Layout.topMargin: 4 }
            Label { text: root.maps.valid ? "Conexiones listas" : "Qué falta para simular"; color: root.maps.valid ? root.design.green : root.design.amber; font.weight: Font.DemiBold; Layout.fillWidth: true }
            Caption { visible: root.maps.valid; text: root.maps.entranceCount+" puntos de entrada · "+root.maps.roads.length+" tramos\n"+root.maps.customSignalCount+" cruces con tiempos propios" }
            Repeater {
                model: root.maps.nodes.length===0 ? root.maps.errors.slice(0,1) : root.allProblems ? root.maps.errors : root.maps.errors.slice(0,3)
                Caption { required property string modelData; text: "• "+modelData; color: root.design.amber }
            }
            UiButton { design: root.design; text: root.allProblems?"Mostrar menos":"Ver todos los problemas"; Layout.fillWidth: true; visible: root.maps.errors.length>3; onClicked: root.allProblems=!root.allProblems }
        }
    }
    ColumnLayout {
        id: actions; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 16 }
        spacing: 8
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: root.design.border }
        UiButton { objectName: "simulateMapButton";tooltipText:enabled?"Ir a demanda y ejecución; el mapa está conectado.":"Corrige los problemas indicados antes de simular."; design: root.design; primary: true; symbol: "▷"; text: "Continuar a simulación"; Layout.fillWidth: true; Layout.preferredHeight: 40; enabled: root.maps.valid; onClicked: root.simulateRequested() }
        Caption { text: root.maps.dirty ? "Cambios sin guardar · usa Guardar" : root.maps.fileName.length ? "Guardado: "+root.maps.fileName : "Plantilla lista para usar"; color: root.maps.dirty ? root.design.amber : root.design.muted }
    }
}
