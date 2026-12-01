import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    objectName: "experimentDialog"
    required property var design
    signal compareRequested()
    signal exportRequested()
    property var entries: []
    property var locations: [{text:"Cualquier vía",kind:0,target:0}]
    width: Math.min(800, parent.width-48)
    height: Math.min(760, parent.height-48)
    anchors.centerIn: parent
    modal: true
    title: "Accidentes y experimentos"
    closePolicy: Popup.CloseOnEscape
    function reload() {
        var c=simulation.experiment
        lane.checked=c.laneChanges;mode.currentIndex=c.random?2:c.program.length?1:0
        seed.value=c.seed;amount.value=c.count;first.value=c.start/1000;interval.value=c.interval/1000;duration.value=c.duration/1000;randomType.currentIndex=c.type;limit.value=c.limit/1000
        entries=c.program.slice()
        var a=[{text:"Cualquier vía",kind:0,target:0},{text:"Cualquier recta",kind:1,target:0},{text:"Cualquier cruce o rotonda",kind:2,target:0},{text:"Cualquier curva",kind:3,target:0}]
        simulation.mapEditor.roads.forEach(function(r){a.push({text:"Calle #"+r.id,kind:1,target:r.id})})
        simulation.mapEditor.nodes.forEach(function(n){if(n.kind==="crossing" || n.kind==="roundabout" || n.kind==="curve")a.push({text:(n.kind==="curve"?"Curva":n.kind==="roundabout"?"Rotonda":"Cruce")+" #"+n.id,kind:n.kind==="curve"?3:2,target:n.id})})
        locations=a
    }
    function apply() {
        return simulation.configureExperiment({laneChanges:lane.checked,random:mode.currentIndex===2,seed:seed.value,count:amount.value,start:first.value*1000,interval:interval.value*1000,duration:duration.value*1000,type:randomType.currentIndex,limit:limit.value*1000,program:mode.currentIndex===1?entries:[]})
    }
    function locationText(p) {for(var i=0;i<locations.length;i++)if(locations[i].kind===p.location && locations[i].target===p.target)return locations[i].text;return "Punto #"+p.target}
    onOpened: reload()
    component Caption: Label {color:root.design.muted;font.pixelSize:11;wrapMode:Text.WordWrap;Layout.fillWidth:true}
    component Heading: Label {color:root.design.text;font.pixelSize:14;font.weight:Font.DemiBold;Layout.fillWidth:true;Layout.topMargin:8}
    component Number: UiSpinBox {design:root.design;Layout.preferredWidth:120;implicitHeight:34}
    contentItem: ScrollView {
        id:scroll;objectName:"experimentScroll";clip:true;contentWidth:availableWidth;ScrollBar.horizontal.policy:ScrollBar.AlwaysOff;ScrollBar.vertical.policy:contentHeight>height?ScrollBar.AlwaysOn:ScrollBar.AlwaysOff
        ColumnLayout {
            width:scroll.availableWidth;spacing:10
            Caption {text:"1. Elige los sucesos · 2. Inicia la simulación o compara · 3. Revisa el impacto"}
            ColumnLayout {
                Layout.fillWidth:true;enabled:!simulation.status.running;spacing:9
                UiCheckBox {id:lane;objectName:"laneChangesCheck";design:root.design;text:"Permitir cambios de carril para esquivar bloqueos";Layout.fillWidth:true}
                Caption {text:"Solo en avenidas, hacia un carril del mismo sentido y con espacio libre. Si no hay espacio, el vehículo espera."}
                RowLayout {
                    Layout.fillWidth:true
                    Label {text:"Modo";color:root.design.text;Layout.preferredWidth:100}
                    UiComboBox {id:mode;objectName:"experimentMode";design:root.design;Layout.fillWidth:true;model:["Manual · selecciona un vehículo","Programado · elige cuándo y dónde","Aleatorio · repetible con una semilla"]}
                }
                Caption {visible:mode.currentIndex===0;text:"Durante la simulación, pulsa un vehículo para crear un bloqueo o provocar un alcance. Dentro de un cruce, curva o rotonda se cierra todo ese punto hasta despejarlo."}
                ColumnLayout {
                    Layout.fillWidth:true;visible:mode.currentIndex===1;spacing:8
                    Heading {text:"Añadir suceso"}
                    RowLayout {
                        Layout.fillWidth:true
                        Label {text:"En el segundo";color:root.design.text}
                        Number {id:eventTime;objectName:"eventTime";from:0;to:120;value:2;Accessible.name:"Segundo del suceso"}
                        Label {text:eventType.currentIndex===1?"Retiro tras choque":"Despejar en";color:root.design.text;Layout.leftMargin:12}
                        Number {id:eventDuration;objectName:"eventDuration";from:1;to:120;value:2;Accessible.name:"Duración del suceso en segundos"}
                        Item {Layout.fillWidth:true}
                    }
                    RowLayout {
                        Layout.fillWidth:true
                        UiComboBox {id:eventType;objectName:"scheduledEventType";design:root.design;Layout.fillWidth:true;model:["Bloqueo vial · sin choque","Choque entre vehículos"];currentIndex:1;onActivated:if(currentIndex===1)location.currentIndex=1}
                        UiComboBox {id:location;objectName:"eventLocation";currentIndex:1;design:root.design;Layout.fillWidth:true;model:root.locations;textRole:"text";Accessible.name:"Lugar del suceso"}
                    }
                    RowLayout {
                        Layout.fillWidth:true
                        UiCheckBox {id:allLanes;design:root.design;text:"Bloquear todos los carriles del sentido";enabled:eventType.currentIndex===0;Layout.fillWidth:true}
                        UiButton {objectName:"addScheduledEvent";design:root.design;text:"Añadir";enabled:root.entries.length<16;onClicked:{var p=root.locations[location.currentIndex];root.entries=root.entries.concat([{time:eventTime.value*1000,duration:eventDuration.value*1000,type:eventType.currentIndex,location:p.kind,target:p.target,allLanes:allLanes.checked}])}}
                    }
                    Caption {text:"El motor busca un vehículo elegible durante 2 s desde el instante indicado. Si no aparece, registra el suceso como omitido. Los alcances solo se provocan en rectas."}
                    Repeater {
                        model:root.entries
                        delegate:RowLayout {
                            required property int index
                            required property var modelData
                            Layout.fillWidth:true
                            Label {text:(modelData.time/1000)+" s · "+(modelData.type?"Choque":"Bloqueo")+" · "+root.locationText(modelData)+" · duración "+(modelData.duration/1000)+" s";Layout.fillWidth:true;wrapMode:Text.WordWrap;color:root.design.text;font.pixelSize:12}
                            UiButton {design:root.design;text:"Quitar";onClicked:{var a=root.entries.slice();a.splice(index,1);root.entries=a}}
                        }
                    }
                    Caption {visible:root.entries.length===0;text:"Aún no hay sucesos. Añade uno con los controles de arriba."}
                }
                GridLayout {
                    visible:mode.currentIndex===2;Layout.fillWidth:true;columns:4;rowSpacing:8;columnSpacing:12
                    Label {text:"Semilla";color:root.design.text}
                    Number {id:seed;objectName:"experimentSeed";from:1;to:1000000;value:12345;Accessible.name:"Semilla reproducible"}
                    Label {text:"Cantidad";color:root.design.text}
                    Number {id:amount;from:1;to:8;value:3}
                    Label {text:"Inicio · s";color:root.design.text}
                    Number {id:first;from:0;to:120;value:1}
                    Label {text:"Intervalo · s";color:root.design.text}
                    Number {id:interval;from:1;to:30;value:3}
                    Label {text:randomType.currentIndex===1?"Retiro · s":"Despeje · s";color:root.design.text}
                    Number {id:duration;from:1;to:120;value:3}
                    UiComboBox {id:randomType;design:root.design;Layout.columnSpan:2;Layout.fillWidth:true;model:["Bloqueos · sin choque","Choques entre vehículos"]}
                }
                Caption {visible:mode.currentIndex===2;text:"Mismo mapa, demanda, configuración y semilla producen el mismo resultado si no intervienes manualmente. El intervalo añade una variación de hasta la mitad de su valor."}
                RowLayout {
                    Layout.fillWidth:true
                    Label {text:"Límite por muestra · s";color:root.design.text}
                    Number {id:limit;from:1;to:300;value:120}
                    Caption {text:"Solo para comparar; si se alcanza, el resultado se marca incompleto."}
                }
            }
            Caption {text:"En un choque, dos vehículos entran en contacto y desaparecen tras el tiempo de retiro. No suman a completados ni quedan pendientes; el total original se mantiene."}
            Rectangle {Layout.fillWidth:true;Layout.preferredHeight:1;color:root.design.border}
            Heading {objectName:"comparisonHeading";text:"Comparar sin y con incidentes"}
            Caption {text:"Ejecuta dos muestras aceleradas con el mismo mapa, demanda y vehículos. Usa los valores de Configuración; no necesitas esperar el tiempo real de cada muestra."}
            RowLayout {
                Layout.fillWidth:true
                UiButton {objectName:"compareButton";design:root.design;primary:true;text:"Comparar escenarios";enabled:!simulation.status.running && simulation.mapEditor.valid && (mode.currentIndex===2 || (mode.currentIndex===1 && root.entries.length>0));onClicked:if(root.apply())root.compareRequested()}
                UiButton {design:root.design;text:"Detener comparación";visible:!!simulation.comparison.running;enabled:!simulation.stopping;onClicked:simulation.stop()}
                UiButton {objectName:"exportComparisonButton";design:root.design;text:"Exportar CSV";visible:!!simulation.comparison.base;onClicked:root.exportRequested()}
            }
            Label {text:simulation.comparison.label || (mode.currentIndex===2 || root.entries.length?"Listo para comparar con los ajustes de demanda actuales.":"Configura al menos un suceso programado o aleatorio para comparar.");color:root.design.accent;wrapMode:Text.WordWrap;Layout.fillWidth:true}
            GridLayout {
                visible:!!simulation.comparison.base;Layout.fillWidth:true;columns:3;columnSpacing:24;rowSpacing:6
                Label {text:"Resultado";color:root.design.muted;Layout.fillWidth:true}
                Label {text:"Sin incidentes";color:root.design.muted}
                Label {text:"Con incidentes";color:root.design.muted}
                Repeater {
                    model:[{key:"served",label:"Viajes completados"},{key:"planned",label:"Total previsto"},{key:"crashed",label:"Vehículos accidentados"},{key:"retired",label:"Vehículos eliminados"},{key:"pending",label:"Pendientes previstos"},{key:"elapsed",label:"Tiempo · ms"},{key:"wait",label:"Espera media · ms"},{key:"queue",label:"Cola máxima"},{key:"changes",label:"Cambios de carril"},{key:"collisions",label:"Colisiones"},{key:"applied",label:"Sucesos aplicados"},{key:"omitted",label:"Omitidos / cancelados"}]
                    delegate:RowLayout {
                        required property var modelData
                        Layout.columnSpan:3;Layout.fillWidth:true
                        Label {text:modelData.label;Layout.fillWidth:true;color:root.design.text;font.pixelSize:12}
                        Label {text:Math.round((simulation.comparison.base || {})[modelData.key] || 0);Layout.preferredWidth:120;horizontalAlignment:Text.AlignRight;color:root.design.text}
                        Label {text:Math.round((simulation.comparison.scenario || {})[modelData.key] || 0);Layout.preferredWidth:120;horizontalAlignment:Text.AlignRight;color:root.design.text}
                    }
                }
            }
            Caption {visible:!!simulation.comparison.base;text:"La espera media solo incluye viajes completados. Si hubo retiros, las muestras difieren. Una ejecución incompleta no demuestra una mejora."}
            Heading {visible:simulation.schedule.length>0;text:"Ejecución del programa"}
            Repeater {
                model:simulation.schedule
                delegate:Caption {required property var modelData;text:"#"+modelData.id+" · previsto "+modelData.time/1000+" s · "+["Pendiente","Aplicado","Omitido","Cancelado"][modelData.state]+(modelData.vehicle?" · vehículo #"+modelData.vehicle:"")+(modelData.incident?" · incidente #"+modelData.incident:"")}
            }
            Caption {visible:simulation.messageIsError;text:simulation.message;color:root.design.red}
        }
    }
    footer:DialogButtonBox {
        UiButton {objectName:"applyExperiment";design:root.design;text:"Aplicar y cerrar";enabled:!simulation.status.running;DialogButtonBox.buttonRole:DialogButtonBox.AcceptRole;onClicked:if(root.apply())root.close()}
        UiButton {objectName:"closeExperimentDialog";design:root.design;text:"Cerrar";DialogButtonBox.buttonRole:DialogButtonBox.RejectRole;onClicked:root.close()}
    }
}
