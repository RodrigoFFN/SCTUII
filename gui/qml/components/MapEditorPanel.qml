import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var design
    readonly property var maps: simulation.mapEditor
    property bool advanced: false
    signal newRequested()
    signal templateRequested(int crossings)
    signal roadTemplateRequested(string kind)
    signal openRequested()
    signal saveRequested()
    signal helpRequested()
    color: design.panel
    component Section: Label { color: root.design.muted; font.pixelSize: 10; font.letterSpacing: 0.8; Layout.fillWidth: true; Layout.topMargin: 10 }
    ScrollView {
        id: scroll; anchors.fill: parent; anchors.margins: 16; clip: true
        contentWidth: availableWidth; rightPadding:8
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy:contentHeight>height?ScrollBar.AlwaysOn:ScrollBar.AlwaysOff
        ColumnLayout {
            width: scroll.availableWidth; spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Editor de mapas"; color: root.design.text; font.pixelSize: 16; font.weight: Font.DemiBold; Layout.fillWidth: true }

            }
            RowLayout {
                Layout.fillWidth: true; spacing: 6; Layout.topMargin: 4
                UiButton { objectName: "newMapButton"; design: root.design; text: "Nuevo"; Layout.fillWidth: true; implicitWidth: 0; onClicked: root.newRequested() }
                UiButton { objectName: "openMapButton"; design: root.design; text: "Abrir"; Layout.fillWidth: true; implicitWidth: 0; onClicked: root.openRequested() }
                UiButton { objectName: "saveMapButton"; design: root.design; text: "Guardar"; Layout.fillWidth: true; implicitWidth: 0; onClicked: root.saveRequested() }
            }
            UiButton {id:templateButton;objectName:"templatesButton";design:root.design;text:"Cargar plantilla…";Layout.fillWidth:true;onClicked:templatePopup.open();tooltipText:"Empieza con un ejemplo: cruces, curvas, avenidas o rotonda."}
            Popup {
                id:templatePopup;objectName:"templatesPopup";parent:Overlay.overlay
                x:16;y:110;width:300;padding:12;modal:true;focus:true
                background:Rectangle{color:root.design.panel;border.color:root.design.strongBorder;radius:4}
                contentItem:ColumnLayout {
                    spacing:8
                    Label{text:"Plantillas";font.pixelSize:15;font.weight:Font.DemiBold;color:root.design.text}
                    Repeater {
                        model:[{key:"1",text:"Un cruce",n:1},{key:"2",text:"Dos cruces",n:2},{key:"4",text:"Cuatro cruces",n:4},{key:"curve",text:"Curva de 90°",kind:"curve"},{key:"t",text:"Cruce en T",kind:"t"},{key:"two_way",text:"Doble sentido",kind:"two-way"},{key:"avenue",text:"Avenida",kind:"avenue"},{key:"roundabout",text:"Rotonda",kind:"roundabout"}]
                        UiButton {required property var modelData;objectName:"template_"+modelData.key;design:root.design;text:modelData.text;Layout.fillWidth:true;onClicked:{templatePopup.close();if(modelData.n)root.templateRequested(modelData.n);else root.roadTemplateRequested(modelData.kind)}}
                    }
                }
            }
            Section { text: "CALLES NUEVAS" }
            UiComboBox { id:drawSense;objectName:"drawingDirection"; design:root.design; Layout.fillWidth:true; model:["Dibujar: un sentido","Dibujar: doble sentido"]; currentIndex:root.maps.drawingTwoWay?1:0; onActivated:function(index){root.maps.drawingTwoWay=index===1}; Accessible.name:"Sentido de las calles nuevas";Connections{target:root.maps;function onDrawingSettingsChanged(){drawSense.currentIndex=root.maps.drawingTwoWay?1:0}} }
            UiComboBox { id:drawLanes;objectName:"drawingLanes";design:root.design;Layout.fillWidth:true;model:["1 carril por sentido","2 carriles por sentido","3 carriles por sentido"];currentIndex:root.maps.drawingLanes-1;onActivated:function(index){root.maps.drawingLanes=index+1};Accessible.name:"Carriles para dibujar";Connections{target:root.maps;function onDrawingSettingsChanged(){drawLanes.currentIndex=root.maps.drawingLanes-1}} }
            Label {text:"Las herramientas están sobre el mapa. Selecciona una calle para editar sus propiedades.";color:root.design.muted;font.pixelSize:12;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 7; color: root.design.border }
            UiButton { objectName: "advancedMapOptions"; design: root.design; text: root.advanced ? "− Propiedades del mapa" : "+ Propiedades del mapa"; Layout.fillWidth: true; onClicked: root.advanced=!root.advanced }
            ColumnLayout {
                visible: root.advanced; Layout.fillWidth: true; spacing: 8
                Section { text: "NOMBRE DEL MAPA" }
                TextField {
                    objectName: "mapNameField"; Layout.fillWidth: true; selectByMouse: true; text: root.maps.name; maximumLength: 80; color: root.design.text; font.pixelSize: 12
                    onEditingFinished: root.maps.setName(text)
                    background: Rectangle { radius: 4; color: root.design.surface; border.color: parent.activeFocus ? root.design.accent : root.design.strongBorder }
                    Accessible.name: "Nombre del mapa"
                }
                Section { text: "COLUMNAS × FILAS" }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    UiSpinBox { id: cols; objectName: "mapColumns"; design: root.design; from: 8; to: 32; value: root.maps.columns; Layout.fillWidth: true; implicitWidth: 0; Accessible.name: "Columnas" }
                    Label { text: "×"; color: root.design.muted }
                    UiSpinBox { id: rows; objectName: "mapRows"; design: root.design; from: 8; to: 24; value: root.maps.rows; Layout.fillWidth: true; implicitWidth: 0; Accessible.name: "Filas" }
                }
                UiButton { objectName: "resizeMapButton"; design: root.design; text: "Aplicar tamaño"; Layout.fillWidth: true; onClicked: root.maps.resizeMap(cols.value,rows.value) }
                Section { text: "EDICIÓN MANUAL DE PUNTOS" }
                GridLayout {
                    columns: 2; Layout.fillWidth: true; columnSpacing: 6; rowSpacing: 6
                    Repeater {
                        model: [{id:"crossing",text:"Cruce"},{id:"entry",text:"Entrada"},{id:"exit",text:"Salida"},{id:"road",text:"Conectar"},{id:"delete",text:"Borrar punto"}]
                        UiButton { required property var modelData; objectName: "tool_"+modelData.id; design: root.design; text: modelData.text; primary: root.maps.tool===modelData.id; Layout.fillWidth: true; implicitWidth: 0; onClicked: root.maps.tool=modelData.id }
                    }
                }
                Label { text: "En Conectar, haz clic en dos puntos existentes. Esta edición permite borradores incompletos."; color: root.design.muted; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            }

        }
    }
}
