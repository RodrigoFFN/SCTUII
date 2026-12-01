import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "components"

ApplicationWindow {
    id: window
    property bool editing: false
    property bool leftPanelOpen: true
    property bool rightPanelOpen: true
    function typing() {
        var item=activeFocusItem
        while(item){if(item.hasOwnProperty("inputMethodHints") || item.hasOwnProperty("editable") && item.editable)return true;item=item.parent}
        return false
    }
    readonly property bool shortcutsAllowed: !typing() && !editorGuide.visible && !experiments.visible && !discardDialog.visible && !openMapDialog.visible && !saveMapDialog.visible && !exportDialog.visible && !comparisonExport.visible
    property var pendingAction: null
    property bool closingConfirmed: false
    readonly property var maps: simulation.mapEditor
    function enterEditor() { if(simulation.status.running)return;maps.active=true;editing=true }
    function confirmDiscard(action) { if(maps.dirty){pendingAction=action;discardDialog.open()}else action() }
    onClosing: function(event) {
        if(maps.dirty && !closingConfirmed){event.accepted=false;confirmDiscard(function(){closingConfirmed=true;window.close()})}
    }
    objectName: "mainWindow"
    width: 1440; height: 900
    minimumWidth: 1120; minimumHeight: 680
    visible: true
    title: "SimTrrafic — Simulación y editor de mapas"
    color: theme.background
    font.family: Qt.platform.os === "windows" ? "Segoe UI" : "DejaVu Sans"
    font.pixelSize: theme.normal
    Theme { id: theme }
    // Paleta completa: los controles auxiliares y diálogos tampoco heredan fondos oscuros.
    palette.window: theme.panel
    palette.base: theme.panel
    palette.alternateBase: theme.surface
    palette.button: theme.surface
    palette.light: theme.panel
    palette.midlight: theme.surface
    palette.dark: theme.muted
    palette.mid: theme.border
    palette.text: theme.text
    palette.windowText: theme.text
    palette.buttonText: theme.text
    palette.highlight: theme.accent
    palette.highlightedText: "white"
    palette.placeholderText: theme.muted
    FileDialog {
        id: exportDialog; objectName: "exportDialog"
        title: "Exportar bitácora de simulación"
        fileMode: FileDialog.SaveFile
        nameFilters: ["Archivos CSV (*.csv)"]
        defaultSuffix: "csv"
        onAccepted: simulation.exportCsv(selectedFile)
    }
    FileDialog {
        id: openMapDialog; title: "Abrir mapa"; fileMode: FileDialog.OpenFile; nameFilters: ["Mapas SimTrrafic (*.json)"]
        onAccepted: if(maps.load(selectedFile)){maps.active=true;editing=true;maps.tool="select";networkScene.fit()}
    }
    FileDialog {
        id: saveMapDialog; title: "Guardar mapa"; fileMode: FileDialog.SaveFile; nameFilters: ["Mapas SimTrrafic (*.json)"]; defaultSuffix: "json"
        onAccepted: maps.save(selectedFile)
    }
    Dialog {
        id: discardDialog; objectName: "discardMapDialog"; anchors.centerIn: parent; width: 410; modal: true; title: "Cambios sin guardar"
        standardButtons: Dialog.Discard | Dialog.Cancel
        Label { width: parent.width; text: "El mapa tiene cambios sin guardar. ¿Quieres descartarlos y continuar?"; wrapMode: Text.WordWrap; color: theme.text }
        onDiscarded: { var action=window.pendingAction;window.pendingAction=null;if(action)action() }
        onRejected: window.pendingAction=null
    }
    Dialog {
        id: editorGuide; objectName: "editorGuide"; anchors.centerIn: parent; width: Math.min(520,window.width-60); modal: true; title: "Ayuda · simulación y editor"
        standardButtons: Dialog.Close
        ColumnLayout {
            width: parent.width; spacing: 14
            Label { text:"Simulación: ajusta, inicia y observa";font.bold:true;color:theme.text;Layout.fillWidth:true }
            Label { text:"Elige un escenario y la demanda. Pausar congela los mapas de red; Detener termina la corrida. Provocar choque está en Pruebas e incidentes. Los accidentados desaparecen sin sumar a completados; el total previsto no cambia.";wrapMode:Text.WordWrap;Layout.fillWidth:true;color:theme.muted }
            Label { text:"Pliega los paneles con los botones superiores. Usa Capas para elegir qué muestra el mapa y los filtros de Bitácora para revisar sucesos. Pasa el puntero por un tiempo en ms para ver su equivalencia en segundos.";wrapMode:Text.WordWrap;Layout.fillWidth:true;color:theme.muted }
            Label { text:"Editor: dibuja y configura";font.bold:true;color:theme.text;Layout.fillWidth:true }
            Label { text:"Abre Plantillas o dibuja una calle con un arrastre. Curva: inicio, esquina y final; deja al menos tres celdas por tramo. Cruza una calle para crear semáforos o termina sobre ella para una T. Selecciona una vía o un cruce para ajustar carriles, tiempos o rotonda en el inspector.";wrapMode:Text.WordWrap;Layout.fillWidth:true;color:theme.muted }
            Label { text:"Atajos de teclado";font.bold:true;color:theme.text;Layout.fillWidth:true }
            Label { text:"Espacio: iniciar / detener · R: reiniciar\nV: seleccionar · L: calle · C: curva · Supr: borrar\nCtrl+Z: deshacer · Ctrl+Y: rehacer · Ctrl+0: ajustar\nCtrl+S: guardar · Ctrl+O: abrir · Ctrl+E: exportar\nEsc: cancelar trazo · rueda: zoom · botón derecho: desplazar\nLos atajos de letras no se activan al escribir en un campo.";wrapMode:Text.WordWrap;Layout.fillWidth:true;color:theme.muted }
        }
    }
    ExperimentDialog {id:experiments;design:theme;onCompareRequested:controls.compare();onExportRequested:comparisonExport.open()}
    FileDialog {id:comparisonExport;title:"Exportar comparación";fileMode:FileDialog.SaveFile;nameFilters:["Archivos CSV (*.csv)"];defaultSuffix:"csv";onAccepted:simulation.exportComparison(selectedFile)}
    Shortcut { sequence: "Ctrl+Return"; enabled: !simulation.status.running && !window.editing; onActivated: controls.start() }
    Shortcut { sequence: "Ctrl+S"; enabled: window.editing; onActivated: saveMapDialog.open() }
    Shortcut { sequence: "Ctrl+O"; enabled: window.editing; onActivated: window.confirmDiscard(function(){openMapDialog.open()}) }
    Shortcut { sequence: "Ctrl+Z"; enabled: window.editing && window.shortcutsAllowed; onActivated: maps.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: window.editing && window.shortcutsAllowed; onActivated: maps.redo() }
    Shortcut { sequence: "Ctrl+E"; enabled: simulation.eventCount>0; onActivated: exportDialog.open() }
    Shortcut {sequence:"Space";enabled:!window.editing && window.shortcutsAllowed;onActivated:simulation.status.running?simulation.stop():controls.start()}
    Shortcut {sequence:"R";enabled:!window.editing && !simulation.status.running && window.shortcutsAllowed;onActivated:simulation.reset()}
    Shortcut {sequence:"V";enabled:window.editing && window.shortcutsAllowed;onActivated:maps.tool="select"}
    Shortcut {sequence:"L";enabled:window.editing && window.shortcutsAllowed;onActivated:maps.tool="draw"}
    Shortcut {sequence:"C";enabled:window.editing && window.shortcutsAllowed;onActivated:maps.tool="curve"}
    Shortcut {sequence:"Delete";enabled:window.editing && !networkScene.canvasFocused && window.shortcutsAllowed;onActivated:maps.selected.kind==="road"?maps.deleteStreet():maps.deleteSelection()}
    Shortcut {sequence:"Ctrl+Y";enabled:window.editing && window.shortcutsAllowed;onActivated:maps.redo()}
    Shortcut {sequence:"Ctrl+0";enabled:networkScene.visible && window.shortcutsAllowed;onActivated:networkScene.fit()}
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        TopBar { Layout.fillWidth: true; Layout.preferredHeight: 56; design: theme; editing: window.editing; leftPanelOpen:window.leftPanelOpen; rightPanelOpen:window.rightPanelOpen; onToggleLeft:window.leftPanelOpen=!window.leftPanelOpen; onToggleRight:window.rightPanelOpen=!window.rightPanelOpen; onHelpRequested:editorGuide.open(); onExperimentsRequested:experiments.open(); onModeRequested: function(edit){if(edit)window.enterEditor();else window.editing=false} }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
            ControlPanel {
                id: controls; objectName: "controlPanel"
                Layout.preferredWidth: 272; Layout.fillHeight: true; design: theme; visible: !window.editing && window.leftPanelOpen
                onEditRequested: window.enterEditor()
                onExperimentsRequested: experiments.open()
            }
            MapEditorPanel {
                objectName: "mapEditorPanel"; Layout.preferredWidth: 272; Layout.fillHeight: true; design: theme; visible: window.editing && window.leftPanelOpen
                onNewRequested: window.confirmDiscard(function(){maps.newMap(16,12);maps.tool="draw";networkScene.fit()})
                onTemplateRequested: function(n){window.confirmDiscard(function(){maps.useTemplate(n);maps.tool="select";networkScene.fit()})}
                onRoadTemplateRequested: function(kind){window.confirmDiscard(function(){maps.useRoadTemplate(kind);maps.tool="select";networkScene.fit()})}
                onOpenRequested: window.confirmDiscard(function(){openMapDialog.open()})
                onSaveRequested: saveMapDialog.open()
                onHelpRequested: editorGuide.open()
            }
            Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: theme.border }
            SplitView {
                id: workspace
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 12
                orientation: Qt.Vertical
                handle: Rectangle {
                    implicitHeight: 10; color: theme.background
                    Rectangle { anchors.centerIn: parent; width: 32; height: 2; radius: 1; color: SplitHandle.hovered ? theme.accent : theme.strongBorder }
                }
                Item {
                    SplitView.fillHeight: true; SplitView.minimumHeight: 330
                    TrafficScene { objectName: "trafficScene"; anchors.fill: parent; design: theme; reducedMotion: controls.reducedMotion; visible: !maps.active && !window.editing }
                    MapCanvas { id: networkScene; objectName: "networkScene"; anchors.fill: parent; design: theme; editing: window.editing; reducedMotion: controls.reducedMotion; visible: maps.active || window.editing; onHelpRequested: editorGuide.open(); onEditRequested: {window.enterEditor();maps.tool="signals"} }
                }
                EventLog {
                    id: eventLog; objectName: "eventLog"; visible: !window.editing
                    SplitView.preferredHeight: collapsed ? 46 : Math.max(180,Math.min(220,window.height*0.25))
                    SplitView.minimumHeight: collapsed ? 46 : 120
                    SplitView.maximumHeight: collapsed ? 46 : window.height*0.45
                    design: theme; onExportRequested: exportDialog.open()
                }
            }
            Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: theme.border }
            StatisticsPanel {
                objectName: "statisticsPanel"
                Layout.preferredWidth: window.width < 1350 ? 226 : 248
                Layout.fillHeight: true; design: theme; plannedVehicles: controls.expected; visible: !window.editing && window.rightPanelOpen
            }
            MapInspector {
                objectName: "mapInspector"; Layout.preferredWidth: 300; Layout.fillHeight: true
                design: theme; signalDefaults: controls.signalDefaults; visible: window.editing && window.rightPanelOpen; onSimulateRequested: {maps.active=true;window.editing=false}
            }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 34
            color: theme.panel
            Rectangle { width: parent.width; height: 1; color: theme.border }
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 8
                Label {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: window.editing && maps.message.length ? maps.message : simulation.message.length ? simulation.message : maps.active ? "Red vial · carriles, curvas y giros · coordenadas sin escala física" : "Vista ilustrativa · sentidos N → S y O → E · posiciones sin escala física"
                    color: window.editing && maps.message.length ? (maps.messageIsError ? theme.red : theme.accent) : simulation.messageIsError ? theme.red : simulation.message.length ? theme.accent : theme.muted
                    font.pixelSize: 10
                }
                UiButton { design: theme; visible: simulation.message.length > 0; text: "Cerrar"; implicitHeight: 32; onClicked: simulation.clearMessage() }
                Label { text: "SCTUII  /  Qt Quick"; color: theme.muted; font.pixelSize: 10 }
            }
        }
    }
}
