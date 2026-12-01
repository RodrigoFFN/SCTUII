import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var design
    property int plannedVehicles: 12
    property int lastSelectedId: 0
    Connections {target:simulation;function onVehicleSelectionChanged(){var id=simulation.selectedVehicle.id || 0;if(id!==root.lastSelectedId){root.lastSelectedId=id;Qt.callLater(function(){scroll.contentItem.contentY=0})}}}
    readonly property int expected: simulation.status.running || simulation.status.finished ? simulation.status.expected : plannedVehicles
    color: design.panel
    component Metric: ColumnLayout {
        id:metric
        required property string label
        required property string value
        property string tooltipText: label
        Layout.fillWidth:true;spacing:2
        Label {text:metric.label;color:root.design.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        Label {text:metric.value;color:root.design.text;font.pixelSize:18;font.weight:Font.DemiBold}
        HoverHandler {id:metricHover}
        ToolTip.visible:metricHover.hovered
        ToolTip.text:tooltipText
        ToolTip.delay:400
        Accessible.name:label+": "+value
        Accessible.description:tooltipText
    }
    component AxisStats: ColumnLayout {
        id: axisItem
        required property string name
        required property int generated
        required property int served
        required property real wait
        required property color axisColor
        Layout.fillWidth: true; spacing: 5
        RowLayout {
            Layout.fillWidth: true
            Rectangle { Layout.preferredWidth: 3; Layout.preferredHeight: 13; color: axisItem.axisColor }
            Label { text: axisItem.name; color: root.design.text; font.weight: Font.Medium; Layout.fillWidth: true }
            Label { text: axisItem.served+" / "+axisItem.generated; color: root.design.text; font.pixelSize: 12 }
        }
        UiProgressBar { design: root.design; fillColor: axisItem.axisColor; Layout.fillWidth: true; from: 0; to: Math.max(1,axisItem.generated); value: axisItem.served }
        Label { text: "Espera media: "+Math.round(axisItem.wait)+" ms"; font.pixelSize: 11; color: root.design.muted }
    }
    ScrollView {
        id: scroll; objectName:"statisticsScroll"
        anchors.fill: parent; anchors.margins: 16; contentWidth: availableWidth; clip: true
        rightPadding:8
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy:contentHeight>height?ScrollBar.AlwaysOn:ScrollBar.AlwaysOff
        ColumnLayout {
            width: scroll.availableWidth; spacing: 8
            VehicleInspector {objectName:"vehicleInspector";design:root.design;Layout.fillWidth:true;visible:simulation.mapEditor.active && !!simulation.selectedVehicle.id}

            RowLayout {
                Layout.fillWidth: true
                Label { text: "Resultados"; font.pixelSize: 16; font.weight: Font.DemiBold; color: root.design.text; Layout.fillWidth: true }

            }
            Label { text: simulation.mapEditor.active ? "VIAJES COMPLETADOS" : "VEHÍCULOS ATENDIDOS"; font.pixelSize: 10; font.letterSpacing: 1; color: root.design.muted; Layout.topMargin: 6 }
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                Label { text: simulation.status.served; color: root.design.text; font.pixelSize: 40; font.weight: Font.Medium }
                Label { objectName:"completedTotal"; text: "/ "+root.expected; color: root.design.muted; font.pixelSize: 18; Layout.alignment: Qt.AlignBottom; Layout.bottomMargin: 7 }
                Item { Layout.fillWidth: true }
                Label { objectName:"completedPercent"; text: Math.round(100*simulation.status.served/Math.max(1,root.expected))+" %"; color: root.design.accent; font.pixelSize: 12 }
            }
            UiProgressBar { design: root.design; Layout.fillWidth: true; from: 0; to: Math.max(1,root.expected); value: simulation.status.served }
            Label {objectName:"collisionExclusionNote";visible:(simulation.status.excluded || 0)>0;text:simulation.status.excluded+" accidentados · el total se mantiene en "+root.expected;Layout.fillWidth:true;wrapMode:Text.WordWrap;color:root.design.muted;font.pixelSize:11}
            RowLayout {
                Layout.fillWidth:true
                Label {text:"Espera media";color:root.design.muted;Layout.fillWidth:true;font.pixelSize:12}
                Label {text:(simulation.status.wait/1000).toFixed(2)+" s";color:root.design.text;font.pixelSize:20;font.weight:Font.DemiBold;ToolTip.visible:waitHover.hovered;ToolTip.text:Math.round(simulation.status.wait)+" ms · media de los viajes completados";HoverHandler{id:waitHover}}
            }
            Rectangle {
                visible:simulation.mapEditor.active;Layout.fillWidth:true;implicitHeight:76;radius:4
                color:(simulation.status.excluded || 0)>0?root.design.warningSurface:root.design.surface
                ColumnLayout {
                    anchors.fill:parent;anchors.margins:8;spacing:4
                    Label {text:(simulation.status.excluded>0?"!  ":"")+"Seguridad e incidentes";color:simulation.status.excluded>0?root.design.warning:root.design.text;font.pixelSize:12;font.weight:Font.DemiBold}
                    RowLayout {
                        Layout.fillWidth:true
                        Metric {label:"Choques";value:String(simulation.status.collisions || 0);tooltipText:"Número de contactos confirmados entre vehículos."}
                        Metric {label:"Accidentados";value:String(simulation.status.excluded || 0);tooltipText:"Vehículos que chocaron: no completan el viaje y el total previsto se mantiene."}
                    }
                }
            }
            Label {text:"Flujo y maniobras";color:root.design.text;font.weight:Font.DemiBold;font.pixelSize:12}
            GridLayout {
                Layout.fillWidth:true;columns:2;columnSpacing:12;rowSpacing:8
                Metric {label:"Generados";value:String(simulation.status.generated);tooltipText:"Vehículos que entraron al mapa, incluidos los accidentados."}
                Metric {label:"Pendientes";value:String(simulation.status.pending);tooltipText:"Vehículos generados que siguen esperando o circulando; no incluye accidentados."}
                Metric {visible:simulation.mapEditor.active;label:"Pasos por cruces";value:String(simulation.status.crossings || 0);tooltipText:"Un mismo vehículo puede pasar por varios cruces."}
                Metric {visible:simulation.mapEditor.active;label:"Giros";value:String(simulation.status.turns || 0);tooltipText:"Cambios de dirección realizados según las rutas."}
                Metric {visible:simulation.mapEditor.active;label:"Cambios de carril";value:String(simulation.status.laneChanges || 0);tooltipText:"Maniobras hacia otro carril para esquivar un bloqueo."}
                Metric {visible:simulation.mapEditor.active;label:"Retirados";value:String(simulation.status.retired || 0);tooltipText:"Accidentados que ya desaparecieron del mapa; no se suman a completados."}
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: root.design.border; Layout.topMargin: 4; Layout.bottomMargin: 4 }
            UiButton {id:axisToggle;objectName:"axisDetailsToggle";property bool expanded:false;design:root.design;variant:"ghost";symbol:expanded?"−":"+";text:"Desglose por eje";Layout.fillWidth:true;onClicked:expanded=!expanded;tooltipText:"Mostrar completados, generados y espera de cada eje de entrada."}
            ColumnLayout {visible:axisToggle.expanded;Layout.fillWidth:true;spacing:12
            AxisStats { name: "Norte–Sur"; axisColor: root.design.ns; generated: simulation.status.nsGenerated; served: simulation.status.nsServed; wait: simulation.status.nsWait }
            AxisStats { name: "Este–Oeste"; axisColor: root.design.eo; generated: simulation.status.eoGenerated; served: simulation.status.eoServed; wait: simulation.status.eoWait }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: root.design.border }
            Label { text: "Evolución de atención"; font.weight: Font.Medium; color: root.design.text }
            Canvas {
                id: graph; objectName:"performanceGraph"; Layout.fillWidth: true; Layout.preferredHeight: 100
                onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                Connections { target: simulation; function onHistoryChanged() { graph.requestPaint() } }
                onPaint: {
                    var ctx=getContext("2d"); ctx.clearRect(0,0,width,height)
                    var points=simulation.history, maxT=points.length?Math.max(1000,points[points.length-1].time):1000
                    var maxY=Math.max(4, Math.ceil((points.length?points[points.length-1].total:0)/4)*4)
                    var l=25,r=width-8,t=9,b=height-21
                    ctx.font="10px sans-serif"; ctx.fillStyle=String(root.design.muted); ctx.strokeStyle=String(root.design.border); ctx.lineWidth=1
                    for(var i=0;i<=4;i++){var y=b-(b-t)*i/4;ctx.beginPath();ctx.moveTo(l,y);ctx.lineTo(r,y);ctx.stroke();ctx.fillText(String(maxY*i/4),1,y+3)}
                    ctx.fillText("0 s",l,b+15); ctx.fillText((maxT/1000).toFixed(1)+" s",Math.max(l,r-30),b+15)
                    if(!points.length)return
                    ctx.beginPath();ctx.moveTo(l,b);ctx.strokeStyle=String(root.design.accent);ctx.lineWidth=2
                    for(var j=0;j<points.length;j++){var x=l+(r-l)*points[j].time/maxT;var yy=b-(b-t)*points[j].total/maxY;ctx.lineTo(x,j===0?b:b-(b-t)*points[j-1].total/maxY);ctx.lineTo(x,yy)}ctx.stroke()
                }
            }
            IncidentPanel {objectName:"incidentPanel";design:root.design;Layout.fillWidth:true;visible:simulation.mapEditor.active && simulation.incidentIds.length>0}
        }
    }
}
