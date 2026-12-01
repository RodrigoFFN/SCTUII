import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var design
    property alias reducedMotion: reduce.checked
    readonly property var signalDefaults: ({green:green.value,red:red.value,adaptive:policy.currentIndex===1})
    readonly property int expected: count.value*(simulation.mapEditor.active ? simulation.mapEditor.entranceCount : 2)
    readonly property bool hasSignals: !simulation.mapEditor.active || simulation.mapEditor.nodes.some(function(n){return n.kind==="crossing"})
    signal editRequested()
    signal experimentsRequested()
    color: design.panel
    function compare(){simulation.startComparison(count.value,arrival.value,crossing.value,green.value,red.value,policy.currentIndex===1)}
    function preset(i){var v=[[3,650,750,2500,350,0],[6,350,650,2400,350,0],[16,130,550,2000,300,1]][i];if(!v)return;count.value=v[0];arrival.value=v[1];crossing.value=v[2];green.value=v[3];red.value=v[4];policy.currentIndex=v[5]}
    function start(){startButton.forceActiveFocus();simulation.start(count.value,arrival.value,crossing.value,green.value,red.value,policy.currentIndex===1)}
    component Section: UiButton {
        property bool expanded: true
        design:root.design;variant:"ghost";Layout.fillWidth:true
        symbol:expanded?"−":"+";onClicked:expanded=!expanded
        Accessible.description:(expanded?"Plegar ":"Desplegar ")+text
    }
    component FieldLabel: Label {color:root.design.text;font.pixelSize:12;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    component NumberField: UiSpinBox {design:root.design;Layout.preferredWidth:126;onValueModified:scenario.currentIndex=3}
    ScrollView {
        id:scroll;objectName:"controlScroll"
        anchors {left:parent.left;right:parent.right;top:parent.top;bottom:actions.top;margins:16}
        contentWidth:availableWidth;clip:true
        rightPadding:8
        ScrollBar.horizontal.policy:ScrollBar.AlwaysOff
        ScrollBar.vertical.policy:contentHeight>height?ScrollBar.AlwaysOn:ScrollBar.AlwaysOff
        ColumnLayout {
            width:scroll.availableWidth;spacing:8
            Label {text:"Configuración";color:root.design.text;font.pixelSize:16;font.weight:Font.DemiBold}
            Section {id:scenarioSection;objectName:"scenarioSection";text:"Escenario"}
            ColumnLayout {
                visible:scenarioSection.expanded;Layout.fillWidth:true;spacing:8
                UiComboBox {
                    id:mapBox;objectName:"simulationMapBox";design:root.design;Layout.fillWidth:true
                    model:["Intersección original",simulation.mapEditor.name];currentIndex:simulation.mapEditor.active?1:0;enabled:!simulation.status.running
                    tooltipText:enabled?"Elige la intersección original o tu mapa.":"Detén la simulación para cambiar de mapa."
                    onActivated:function(index){simulation.mapEditor.active=index===1}
                    Connections {target:simulation.mapEditor;function syncSelection(){mapBox.currentIndex=simulation.mapEditor.active?1:0}function onActiveChanged(){syncSelection()}function onMapChanged(){Qt.callLater(syncSelection)}}
                }
                UiComboBox {id:scenario;objectName:"scenarioBox";design:root.design;Layout.fillWidth:true;model:["Flujo bajo","Flujo normal","Hora punta","Personalizado"];currentIndex:1;enabled:!simulation.status.running;onActivated:function(index){root.preset(index)};Accessible.name:"Escenario"}
                UiCheckBox {objectName:"variedRoutes";design:root.design;visible:simulation.mapEditor.active;text:"Variar destinos";checked:simulation.mapEditor.variedRoutes;enabled:!simulation.status.running;onClicked:simulation.mapEditor.variedRoutes=checked;tooltipText:enabled?"Reparte los viajes entre las salidas alcanzables. Desactivado: prioriza seguir recto.":"Detén la simulación para cambiar los destinos."}
            }
            Section {id:demandSection;objectName:"demandSection";text:"Demanda"}
            GridLayout {
                visible:demandSection.expanded;Layout.fillWidth:true;columns:2;columnSpacing:8;rowSpacing:8;enabled:!simulation.status.running
                FieldLabel {text:simulation.mapEditor.active?"Vehíc. / entrada":"Vehículos / eje"}
                NumberField {id:count;objectName:"countField";from:1;to:60;value:6;Accessible.name:"Vehículos por entrada o eje"}
                FieldLabel {text:"Llegada · ms"}
                NumberField {id:arrival;objectName:"arrivalField";milliseconds:true;from:10;to:5000;stepSize:10;value:350;Accessible.name:"Intervalo de llegada en milisegundos"}
                FieldLabel {text:"Cruce · ms"}
                NumberField {id:crossing;objectName:"crossingField";milliseconds:true;from:20;to:5000;stepSize:10;value:650;Accessible.name:"Tiempo de cruce en milisegundos"}
            }
            Section {id:signalSection;objectName:"signalSection";text:"Semáforos";expanded:false}
            ColumnLayout {
                visible:signalSection.expanded;Layout.fillWidth:true;spacing:8
                UiComboBox {id:policy;objectName:"policyBox";design:root.design;Layout.fillWidth:true;model:["Ciclo fijo","Adaptativa"];enabled:!simulation.status.running && root.hasSignals;onActivated:scenario.currentIndex=3;Accessible.name:"Política semafórica";tooltipText:!root.hasSignals?"Este mapa no tiene semáforos.":!enabled?"Detén la simulación para cambiar el ciclo.":"La política adaptativa ajusta el verde según las colas."}
                GridLayout {
                    Layout.fillWidth:true;columns:2;columnSpacing:8;rowSpacing:8;enabled:!simulation.status.running && root.hasSignals
                    FieldLabel {text:"Verde · ms"}
                    NumberField {id:green;objectName:"greenField";milliseconds:true;from:100;to:10000;stepSize:50;value:2400;Accessible.name:"Duración del verde en milisegundos"}
                    FieldLabel {text:"Todo rojo · ms"}
                    NumberField {id:red;objectName:"redField";milliseconds:true;from:20;to:5000;stepSize:10;value:350;Accessible.name:"Transición en rojo en milisegundos"}
                }
                Label {text:!root.hasSignals?"Sin semáforos en este mapa.":simulation.mapEditor.customSignalCount>0?simulation.mapEditor.customSignalCount+" cruces usan tiempos propios.":"Ajustes generales · personaliza cada cruce en el editor.";Layout.fillWidth:true;wrapMode:Text.WordWrap;color:root.design.muted;font.pixelSize:11}
            }
            Rectangle {visible:simulation.mapEditor.active;Layout.fillWidth:true;Layout.preferredHeight:1;color:root.design.border;Layout.topMargin:8}
            Label {visible:simulation.mapEditor.active;text:"PRUEBAS E INCIDENTES";color:root.design.warning;font.pixelSize:10;font.weight:Font.DemiBold;Layout.topMargin:8}
            UiButton {objectName:"quickCrashButton";design:root.design;variant:"warning";symbol:"!";text:"Provocar choque";visible:simulation.mapEditor.active;enabled:!!simulation.status.canCrash && !simulation.stopping;Layout.fillWidth:true;onClicked:simulation.provokeCrash();tooltipText:enabled?"Provoca un alcance. Los dos accidentados desaparecen a los 2 s y no suman a completados.":simulation.status.paused?"Reanuda la simulación para provocar un choque.":"Inicia la red y espera a que haya dos vehículos próximos en una misma recta."}
            UiButton {objectName:"openExperiments";design:root.design;variant:"ghost";text:"Programar / comparar…";visible:simulation.mapEditor.active;Layout.fillWidth:true;onClicked:root.experimentsRequested();tooltipText:"Configura accidentes manuales, programados o aleatorios y compara escenarios."}
            UiCheckBox {id:reduce;objectName:"reduceMotion";design:root.design;text:"Reducir movimiento";Layout.topMargin:8;tooltipText:"Reduce las animaciones de la vista de intersección."}
        }
    }
    ColumnLayout {
        id:actions;anchors {left:parent.left;right:parent.right;bottom:parent.bottom;margins:16} spacing:8
        Rectangle {Layout.fillWidth:true;Layout.preferredHeight:1;color:root.design.border}
        Label {text:"Velocidad de simulación";color:root.design.text;font.pixelSize:12}
        RowLayout {
            Layout.fillWidth:true;spacing:6
            readonly property bool available: !simulation.stopping && !simulation.comparison.running
            UiButton {objectName:"speedSlower";design:root.design;text:"−";implicitWidth:34;enabled:parent.available && simulation.playbackSpeedIndex>0;onClicked:simulation.playbackSpeedIndex--;Accessible.name:"Disminuir velocidad";tooltipText:"Ralentizar el tiempo de la simulación"}
            UiComboBox {objectName:"speedSelector";design:root.design;Layout.fillWidth:true;implicitWidth:0;enabled:parent.available;model:["0,25×","0,5×","1× · Normal","2×","4×"];currentIndex:simulation.playbackSpeedIndex;onActivated:function(index){simulation.playbackSpeedIndex=index};Accessible.name:"Velocidad de simulación";tooltipText:enabled?"Afecta al reloj, vehículos y semáforos. Los tiempos configurados se conservan.":"La comparación se ejecuta automáticamente."}
            UiButton {objectName:"speedFaster";design:root.design;text:"+";implicitWidth:34;enabled:parent.available && simulation.playbackSpeedIndex<4;onClicked:simulation.playbackSpeedIndex++;Accessible.name:"Aumentar velocidad";tooltipText:"Acelerar el tiempo de la simulación"}
        }
        UiButton {id:startButton;objectName:"startButton";design:root.design;primary:true;visible:!simulation.status.running;Layout.fillWidth:true;Layout.preferredHeight:40;symbol:"▷";text:"Iniciar simulación";enabled:!simulation.status.running && (!simulation.mapEditor.active || simulation.mapEditor.valid);onClicked:root.start();tooltipText:enabled?"Iniciar · Espacio o Ctrl+Return":"Completa las conexiones del mapa antes de iniciar."}
        UiButton {objectName:"pauseButton";design:root.design;primary:true;visible:simulation.status.running;Layout.fillWidth:true;Layout.preferredHeight:40;symbol:simulation.status.paused?"▷":"Ⅱ";text:simulation.status.paused?"Reanudar":"Pausar";enabled:!!simulation.status.canPause && !simulation.stopping;onClicked:simulation.togglePause();tooltipText:enabled?"Congela o reanuda el tiempo, vehículos y semáforos de la red.":"La pausa está disponible en los mapas de red; la intersección original y las comparaciones permiten detener."}
        RowLayout {
            Layout.fillWidth:true;spacing:8
            UiButton {objectName:"stopButton";design:root.design;text:"Detener";symbol:"□";Layout.fillWidth:true;enabled:simulation.status.running && !simulation.stopping;onClicked:simulation.stop();tooltipText:enabled?"Finaliza la ejecución · Espacio":"No hay una ejecución que detener."}
            UiButton {objectName:"resetButton";design:root.design;text:"Reiniciar";symbol:"↺";Layout.fillWidth:true;enabled:!simulation.status.running;onClicked:simulation.reset();tooltipText:enabled?"Limpia los resultados · R":"Detén la simulación antes de reiniciar."}
        }
    }
}
