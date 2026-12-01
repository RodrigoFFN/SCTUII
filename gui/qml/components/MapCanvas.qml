import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var design
    property bool editing: false
    property bool reducedMotion: false
    property bool showLabels: editing
    property bool showGrid: true
    property bool showRoutes: true
    property bool showLegend: false
    function setTool(tool){root.maps.tool=tool;mouse.forceActiveFocus()}
    readonly property bool canvasFocused: mouse.activeFocus
    readonly property var maps: simulation.mapEditor
    signal helpRequested()
    signal editRequested()
    property bool drawing: false
    property point drawingStart: Qt.point(0,0)
    property point drawingCursor: Qt.point(0,0)
    property int curveStage: 0
    property point curveCorner: Qt.point(0,0)
    readonly property point drawingEnd: maps.tool==="curve" && curveStage===2 ? (curveCorner.x===drawingStart.x ? Qt.point(drawingCursor.x,curveCorner.y) : Qt.point(curveCorner.x,drawingCursor.y)) : Math.abs(drawingCursor.x-drawingStart.x)>=Math.abs(drawingCursor.y-drawingStart.y) ? Qt.point(drawingCursor.x,drawingStart.y) : Qt.point(drawingStart.x,drawingCursor.y)
    readonly property var stroke: drawing && maps.tool==="curve" && curveStage===2 ? maps.previewCurve(drawingStart.x,drawingStart.y,curveCorner.x,curveCorner.y,drawingEnd.x,drawingEnd.y) : drawing ? maps.previewStreet(drawingStart.x,drawingStart.y,drawingEnd.x,drawingEnd.y) : {valid:false,message:""}
    function cancelStroke(){drawing=false;curveStage=0}
    function signalAt(point){
        var best={id:0,axis:"ns"},distance=22/root.sceneScale
        for(var i=0;i<maps.nodes.length;i++){
            var n=maps.nodes[i];if(n.kind!=="crossing")continue
            var lights=n.lights || []
            for(var j=0;j<lights.length;j++){var d=Math.hypot(point.x-n.x-lights[j].x,point.y-n.y-lights[j].y);if(d<distance){distance=d;best={id:n.id,axis:lights[j].axis}}}
        }return best
    }
    property string strokeTool: ""
    onEditingChanged: {cancelStroke();if(editing)simulation.clearVehicleSelection()}
    Connections {
        target: root.maps
        function onSelectionChanged(){if(root.strokeTool!==root.maps.tool){root.cancelStroke();root.strokeTool=root.maps.tool}}
        function onDocumentChanged(){root.cancelStroke()}
        function onDrawingSettingsChanged(){root.cancelStroke()}
    }
    property real zoom: 1
    property real panX: 0
    property real panY: 0
    readonly property real fitScale: Math.min((viewport.width-36)/(maps.columns*80),(viewport.height-36)/(maps.rows*80))
    readonly property real sceneScale: Math.max(0.05,fitScale)*zoom
    color: design.panel; border.color: design.border; radius: 4
    function fit() { zoom=1;panX=0;panY=0 }
    function zoomAt(factor,x,y) {
        var before=world.mapFromItem(viewport,x,y)
        zoom=Math.max(0.5,Math.min(5,zoom*factor))
        var after=world.mapToItem(viewport,before.x,before.y)
        panX+=x-after.x;panY+=y-after.y
    }
    RowLayout {
        id: toolbar; x: 14; y: 0; width: parent.width-28; height: 46; spacing: 8
        Label { text: root.maps.name+(root.maps.dirty?" *":""); color: root.design.text; font.weight: Font.DemiBold; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight }

        UiButton { objectName: "mapZoomOut"; tooltipText:"Alejar · rueda hacia abajo"; design: root.design; text: "−"; implicitWidth: 30; implicitHeight: 34; onClicked: root.zoomAt(1/1.2,viewport.width/2,viewport.height/2) }
        Label { text: Math.round(root.zoom*100)+" %"; color: root.design.muted; font.pixelSize: 11; Layout.preferredWidth: 40; horizontalAlignment: Text.AlignHCenter }
        UiButton { objectName: "mapZoomIn"; tooltipText:"Acercar · rueda hacia arriba"; design: root.design; text: "+"; implicitWidth: 30; implicitHeight: 34; onClicked: root.zoomAt(1.2,viewport.width/2,viewport.height/2) }
        UiButton {objectName:"mapLayersButton";design:root.design;text:"Capas";implicitWidth:62;onClicked:layersPopup.open();tooltipText:"Etiquetas, cuadrícula, rutas y leyenda"}
        UiButton { objectName: "mapFit"; tooltipText:"Ajustar mapa a la vista · Ctrl+0"; design: root.design; text: "Ajustar"; implicitWidth: 66; implicitHeight: 34; onClicked: root.fit() }
    }
    RowLayout {
        id:mapTools;objectName:"mapTools";x:8;y:toolbar.height;width:parent.width-16;height:root.editing?40:0;visible:root.editing;spacing:8
        UiButton {objectName:"tool_select";design:root.design;text:"Seleccionar";implicitWidth:96;primary:root.maps.tool==="select";onClicked:root.setTool("select");tooltipText:"Seleccionar y mover puntos · V"}
        UiButton {objectName:"tool_draw";design:root.design;text:"Calle";implicitWidth:58;primary:root.maps.tool==="draw";onClicked:root.setTool("draw");tooltipText:"Dibujar calle: arrastra o haz dos clics · L"}
        UiButton {objectName:"tool_curve";design:root.design;text:"Curva";implicitWidth:58;primary:root.maps.tool==="curve";onClicked:root.setTool("curve");tooltipText:"Curva de 90°: inicio, esquina y final · C"}
        UiButton {objectName:"tool_eraseStreet";design:root.design;text:"Borrar";implicitWidth:58;primary:root.maps.tool==="eraseStreet";onClicked:root.setTool("eraseStreet");tooltipText:"Borrar una calle con un clic. Supr borra la selección."}
        UiButton {objectName:"tool_signals";design:root.design;text:"Semáforos";implicitWidth:92;primary:root.maps.tool==="signals";onClicked:root.setTool("signals");tooltipText:"Pulsa una luz o un cruce y ajusta sus tiempos en el inspector."}
        Item {Layout.fillWidth:true}
        UiButton {objectName:"undoMapButton";design:root.design;text:"↶";implicitWidth:34;enabled:root.maps.canUndo;onClicked:root.maps.undo();tooltipText:enabled?"Deshacer · Ctrl+Z":"Todavía no hay cambios que deshacer.";Accessible.name:"Deshacer"}
        UiButton {objectName:"redoMapButton";design:root.design;text:"↷";implicitWidth:34;enabled:root.maps.canRedo;onClicked:root.maps.redo();tooltipText:enabled?"Rehacer · Ctrl+Y":"No hay cambios deshechos que recuperar.";Accessible.name:"Rehacer"}
    }
    Rectangle {
        id:guidance;x:1;y:toolbar.height+mapTools.height;width:parent.width-2;height:root.editing?32:0;visible:root.editing
        color:root.drawing && !root.stroke.valid?root.design.warningSurface:root.design.accentLight
        RowLayout {
            anchors.fill:parent;anchors.leftMargin:12;anchors.rightMargin:8;spacing:8
            Label {objectName:"activeToolLabel";Layout.fillWidth:true;elide:Text.ElideRight;color:root.design.text;font.pixelSize:11
                text:root.drawing && root.curveStage!==1 ? root.stroke.message : root.maps.tool==="curve" ? "Curva · "+(root.curveStage+1)+"/3: "+["inicio","esquina","final"][root.curveStage] : root.maps.tool==="draw" ? "Calle · arrastra de inicio a fin" : root.maps.tool==="select" ? "Seleccionar · pulsa una vía o arrastra un punto" : root.maps.tool==="signals" ? "Semáforos · selecciona una luz o un cruce" : root.maps.tool==="eraseStreet" ? "Borrar · pulsa la calle que quieres eliminar" : "Edición manual · "+root.maps.tool
                ToolTip.visible:guidanceHover.hovered;ToolTip.text:text;HoverHandler{id:guidanceHover}
            }
            UiButton {visible:root.drawing;design:root.design;variant:"ghost";text:"Cancelar";implicitHeight:32;onClicked:root.cancelStroke();tooltipText:"Cancelar trazo · Esc"}
        }
    }
    Popup {
        id:layersPopup;objectName:"mapLayersPopup";x:Math.max(4,root.width-width-10);y:44;width:248;padding:12;focus:true
        background:Rectangle{color:root.design.panel;border.color:root.design.strongBorder;radius:4}
        contentItem:ColumnLayout {
            spacing:8
            Label {text:"Capas del mapa";color:root.design.text;font.weight:Font.DemiBold}
            UiCheckBox {objectName:"showMapLabels";design:root.design;text:"Etiquetas de nodos";checked:root.showLabels;onClicked:root.showLabels=checked}
            UiCheckBox {objectName:"showMapGrid";design:root.design;text:"Cuadrícula";checked:root.showGrid;enabled:root.editing;onClicked:root.showGrid=checked;tooltipText:enabled?"Mostrar la cuadrícula para dibujar.":"La cuadrícula se utiliza en el editor."}
            UiCheckBox {objectName:"showMapRoutes";design:root.design;text:"Ruta seleccionada";checked:root.showRoutes;onClicked:root.showRoutes=checked;tooltipText:"Muestra el recorrido del vehículo seleccionado durante la simulación."}
            UiButton {objectName:"mapLegendToggle";design:root.design;variant:"ghost";text:root.showLegend?"− Leyenda":"+ Leyenda";Layout.fillWidth:true;onClicked:root.showLegend=!root.showLegend}
            Label {visible:root.showLegend;text:"E · entrada   S · salida\nE/S · acceso en ambos sentidos\nVerde · paso permitido\nRojo · espera\nAmarillo · ruta seleccionada\n× · vehículo accidentado";color:root.design.text;font.pixelSize:12;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        }
    }
    Item {
        id: viewport; objectName: "networkViewport"
        anchors { left: parent.left; right: parent.right; top: guidance.bottom; bottom: footer.top; margins: 1 }
        clip: true
        Rectangle { anchors.fill: parent; color: root.editing ? "#e3e9e5" : "#c2ccbf" }
        Rectangle {
            id: world; objectName: "mapWorld"
            width: root.maps.columns*80; height: root.maps.rows*80
            x: (viewport.width-width*root.sceneScale)/2+root.panX
            y: (viewport.height-height*root.sceneScale)/2+root.panY
            scale: root.sceneScale; transformOrigin: Item.TopLeft
            color: root.editing ? "#d6dfd2" : "#bbc8b4"
            border.color: "#98ae9e"; border.width: 2
            Repeater {
                model: root.maps.roads.length ? root.maps.blocks : []
                UrbanBlock { required property var modelData; x: modelData.x; y: modelData.y; width: modelData.w; height: modelData.h; kind: modelData.kind; opacity: root.editing ? 0.38 : 1 }
            }
            Repeater {
                model: root.editing && root.showGrid ? root.maps.columns+1 : 0
                Rectangle { required property int index; x: index*80; width: 2; height: world.height; color: "#b8c8b8"; antialiasing: true }
            }
            Repeater {
                model: root.editing && root.showGrid ? root.maps.rows+1 : 0
                Rectangle { required property int index; y: index*80; height: 2; width: world.width; color: "#b8c8b8"; antialiasing: true }
            }
            Repeater {
                model: root.maps.nodes
                Rectangle {
                    required property var modelData
                    visible: modelData.kind==="roundabout"
                    readonly property real extent: modelData.ringRadius+55
                    x:modelData.x-extent;y:modelData.y-extent
                    width:2*extent;height:width;radius:extent
                    color:world.color;antialiasing:true
                }
            }
            Repeater {
                model: root.maps.roads
                Item {
                    id: road; required property var modelData
                    x: modelData.ax+Math.cos(modelData.angle*Math.PI/180)*modelData.startTrim; y: modelData.ay+Math.sin(modelData.angle*Math.PI/180)*modelData.startTrim; rotation: modelData.angle
                    width: modelData.length-modelData.startTrim-modelData.endTrim; height: 0; transformOrigin: Item.TopLeft
                    Rectangle { y: -road.modelData.halfWidth-7; width: parent.width; height: 2*road.modelData.halfWidth+14; color: root.maps.selected.kind==="road" && root.maps.selected.id===road.modelData.id ? "#70b8a5" : "#d4dace"; antialiasing: true }
                    Rectangle { y: -road.modelData.halfWidth; width: parent.width; height: 2*road.modelData.halfWidth; color: root.design.road; antialiasing: true }
                    Repeater {
                        model:road.modelData.dividers
                        Item {id:divider;required property var modelData;y:modelData.offset
                            Repeater {model:Math.max(0,Math.floor((road.width-120)/42));Rectangle{required property int index;x:65+index*42;y:-1;width:22;height:2;color:divider.modelData.center?"#d1d0aa":"#ced8d4";antialiasing:true}}
                        }
                    }
                    Repeater {
                        model:road.modelData.arrows
                        Item {
                            required property var modelData
                            x:road.width/2;y:modelData.offset;rotation:modelData.reverse?180:0
                            Rectangle { x:-15;y:-1;width:27;height:2;color:"#d4dfda";antialiasing:true }
                            Rectangle { x:3;y:-5;width:12;height:2;rotation:40;color:"#d4dfda";antialiasing:true }
                            Rectangle { x:3;y:3;width:12;height:2;rotation:-40;color:"#d4dfda";antialiasing:true }
                        }
                    }
                }
            }
            Repeater {
                model: root.maps.nodes
                Canvas {
                    required property var modelData
                    objectName: "curveSurface"+modelData.id
                    visible: modelData.kind==="curve"
                    readonly property real extent:modelData.radius+modelData.halfWidth+80
                    x:modelData.x-extent;y:modelData.y-extent;width:2*extent;height:2*extent
                    onModelDataChanged: requestPaint()
                    onAvailableChanged: if(available)requestPaint()
                    onVisibleChanged: if(visible && available)requestPaint()
                    onPaint: {
                        if(!visible)return
                        var c=getContext("2d");c.reset();c.clearRect(0,0,width,height)
                        var r=modelData.radius+23,ix=modelData.inX,iy=modelData.inY,ox=modelData.outX,oy=modelData.outY
                        function edge(offset){
                            var ax=extent-ix*r-iy*offset,ay=extent-iy*r+ix*offset,bx=extent+ox*r-oy*offset,by=extent+oy*r+ox*offset
                            var k=((bx-ax)*oy-(by-ay)*ox)/(ix*oy-iy*ox)
                            return {ax:ax,ay:ay,cx:ax+ix*k,cy:ay+iy*k,bx:bx,by:by}
                        }
                        function path(offset){
                            var p=edge(offset)
                            c.beginPath();c.moveTo(p.ax,p.ay);c.quadraticCurveTo(p.cx,p.cy,p.bx,p.by)
                        }
                        // La calzada comparte ancho y tangentes con las rectas;
                        // pintar solo las trayectorias dejaba media curva vacía.
                        function surface(halfWidth,color,overlap){
                            var a=edge(-halfWidth),b=edge(halfWidth)
                            c.beginPath();c.moveTo(a.ax-ix*overlap,a.ay-iy*overlap);c.lineTo(a.ax,a.ay)
                            c.quadraticCurveTo(a.cx,a.cy,a.bx,a.by);c.lineTo(a.bx+ox*overlap,a.by+oy*overlap)
                            c.lineTo(b.bx+ox*overlap,b.by+oy*overlap);c.lineTo(b.bx,b.by)
                            c.quadraticCurveTo(b.cx,b.cy,b.ax,b.ay);c.lineTo(b.ax-ix*overlap,b.ay-iy*overlap)
                            c.closePath();c.fillStyle=color;c.fill()
                        }
                        surface(modelData.halfWidth+7,"#d4dace",0)
                        // Solo el asfalto se solapa: cubre el borde suavizado de
                        // la acera para que no aparezca una costura transversal.
                        surface(modelData.halfWidth,String(root.design.road),4)
                        var n=modelData.laneCount
                        if(modelData.twoWay||n===1){path(0);c.lineWidth=2;c.strokeStyle="#d1d0aa";c.stroke()}
                        for(var l=1;l<n;l++){var sep=modelData.twoWay?l*50:(l-n/2)*50;path(sep);c.lineWidth=1;c.strokeStyle="#bdcac4";c.stroke();if(modelData.twoWay){path(-sep);c.stroke()}}
                    }
                }
            }
            Repeater {
                model: root.maps.nodes
                Item {
                    id: node; required property var modelData
                    readonly property bool crossing: modelData.kind==="crossing"
                    readonly property bool roundabout:modelData.kind==="roundabout"
                    readonly property bool corner: modelData.kind==="curve"
                    readonly property var state: simulation.junctions[String(modelData.id)] || {phase:"rojo",occupied:false,passed:0}
                    x: modelData.x; y: modelData.y; width: 0; height: 0
                    Rectangle { visible: root.editing && node.crossing && (root.maps.tool==="signals" || root.maps.selected.id===node.modelData.id && root.maps.selected.kind==="crossing"); x:-node.modelData.radius-1;y:-node.modelData.radius-1;width:2*node.modelData.radius+2;height:2*node.modelData.radius+2;radius:7;color:"transparent";border.color:root.maps.selected.id===node.modelData.id?root.design.accent:"#8bb4a9";border.width:4/root.sceneScale;antialiasing:true }
                    Rectangle { visible: node.crossing; x: 10-node.modelData.radius; y: 10-node.modelData.radius; width: 2*node.modelData.radius-20; height: 2*node.modelData.radius-20; color: root.design.road; border.color: node.state.occupied ? "#d2b67c" : "#738984"; border.width: 2; antialiasing: true }
                    Item {
                        id: roundaboutSurface
                        objectName:"roundaboutSurface"+node.modelData.id
                        visible:node.roundabout
                        readonly property real r:node.modelData.ringRadius
                        x:-r-55;y:-r-55;width:2*r+110;height:2*r+110
                        // Primitivas nativas: el anillo se actualiza al convertir,
                        // deshacer, redimensionar o cambiar de vista sin repintados Canvas.
                        Rectangle {anchors.centerIn:parent;width:2*(roundaboutSurface.r+47);height:width;radius:width/2;color:"#d4dace";antialiasing:true}
                        Rectangle {anchors.centerIn:parent;width:2*(roundaboutSurface.r+40);height:width;radius:width/2;color:root.design.road;antialiasing:true}
                        Rectangle {anchors.centerIn:parent;width:2*(roundaboutSurface.r-35);height:width;radius:width/2;color:"#d4dace";antialiasing:true}
                        Rectangle {anchors.centerIn:parent;width:2*(roundaboutSurface.r-42);height:width;radius:width/2;color:"#a4b594";antialiasing:true}
                        Repeater {
                            model:4
                            Item {
                                required property int index
                                x:roundaboutSurface.width/2+Math.cos(index*Math.PI/2)*roundaboutSurface.r
                                y:roundaboutSurface.height/2+Math.sin(index*Math.PI/2)*roundaboutSurface.r
                                rotation:index*90-90
                                Rectangle{x:-15;y:-1;width:28;height:2;color:"#d4dfda";antialiasing:true}
                                Rectangle{x:3;y:-5;width:12;height:2;rotation:40;color:"#d4dfda";antialiasing:true}
                                Rectangle{x:3;y:3;width:12;height:2;rotation:-40;color:"#d4dfda";antialiasing:true}
                            }
                        }
                    }
                    Repeater {
                        model:node.roundabout ? node.modelData.lights : []
                        Item {required property var modelData;x:modelData.x;y:modelData.y
                            Text {text:"▽";color:"#a95148";font.pixelSize:28;anchors.centerIn:parent}
                        }
                    }
                    Repeater {
                        model:node.crossing ? node.modelData.lights : []
                        Item {
                            required property var modelData
                            x:modelData.x;y:modelData.y
                            Rectangle {visible:root.editing && root.maps.selected.kind==="crossing" && root.maps.selected.id===node.modelData.id && root.maps.selectedSignalAxis===parent.modelData.axis;x:-14;y:-18;width:29;height:38;radius:4;color:"#e8f2ef";border.color:root.design.accent;border.width:2/root.sceneScale;antialiasing:true}
                            TrafficLight { design:root.design; green:node.state.phase===parent.modelData.axis; x:-9;y:-14;scale:.85;transformOrigin:Item.TopLeft }
                        }
                    }
                    Rectangle {
                        visible: root.editing || (!node.crossing && !node.corner && !node.roundabout)
                        x: -18; y: -18; width: 36; height: 36; radius: node.crossing ? 5 : 18
                        color: node.crossing ? root.design.panel : node.modelData.kind==="entry" ? root.design.accent : root.design.eo
                        border.color: root.maps.selected.id===node.modelData.id && root.maps.selected.kind!=="road" || root.maps.connectionFrom===node.modelData.id ? "#f7d786" : node.crossing ? root.design.accent : "#f0f5ef"
                        border.width: 3; antialiasing: true
                        Text { anchors.centerIn: parent; text:node.roundabout ? "↺" : node.corner ? "↳" : node.crossing ? (node.modelData.arms===3?"T":"+") : node.modelData.kind==="access" ? "E/S" : node.modelData.kind==="entry" ? "E" : "S"; color: node.crossing ? root.design.accent : "white"; font.pixelSize: node.modelData.kind==="access"?12:18; font.bold: true }
                    }
                    Rectangle {
                        visible:root.showLabels
                        x: -42/root.sceneScale; y:node.roundabout ? (root.editing?25:-10/root.sceneScale) : node.crossing ? -node.modelData.radius-31-24/root.sceneScale : -22-24/root.sceneScale; width: 84/root.sceneScale; height: 20/root.sceneScale; radius: 3/root.sceneScale
                        color: "#e9efe7"; opacity: 0.96; antialiasing: true
                        Text { anchors.centerIn: parent; text: (node.roundabout ? "Rotonda " : node.corner ? "Curva " : node.crossing ? (node.modelData.arms===3?"Cruce T ":"Cruce ") : node.modelData.kind==="access" ? "Acceso " : node.modelData.kind==="entry" ? "Entrada " : "Salida ")+node.modelData.id; font.pixelSize: 10/root.sceneScale; color: root.design.text }
                    }
                }
            }
            Canvas {
                id: routeOverlay; objectName:"vehicleRouteOverlay"; anchors.fill:parent
                visible:root.showRoutes && !root.editing && !!simulation.selectedVehicle.id
                onVisibleChanged:requestPaint()
                Connections {target:simulation;function onSelectedRouteChanged(){routeOverlay.requestPaint()}}
                Connections {target:root;function onSceneScaleChanged(){routeOverlay.requestPaint()}}
                onPaint:{
                    var c=getContext("2d");c.reset();c.clearRect(0,0,width,height)
                    var points=simulation.selectedRoute;if(!points.length)return
                    c.beginPath();c.moveTo(points[0].x,points[0].y)
                    for(var i=1;i<points.length;i++)c.lineTo(points[i].x,points[i].y)
                    c.lineJoin="round";c.lineCap="round";c.lineWidth=6/root.sceneScale;c.strokeStyle="#4d5147";c.stroke()
                    c.lineWidth=3/root.sceneScale;c.strokeStyle="#f5d477";c.stroke()
                    for(var j=0;j<points.length;j+=points.length-1){c.beginPath();c.arc(points[j].x,points[j].y,5/root.sceneScale,0,Math.PI*2);c.fillStyle="#f5d477";c.fill()}
                }
            }
            Repeater {
                model: root.editing || !root.maps.active ? null : simulation.vehicles
                Vehicle {
                    required property int vehicleId
                    required property string axis
                    required property bool isBus
                    required property real worldX
                    required property real worldY
                    required property real heading
                    required property bool onMap
                    required property int vehicleStage
                    required property bool crashed
                    damaged:crashed
                    x: worldX-width/2; y: worldY-height/2; rotation: heading
                    visible: onMap; identifier: vehicleId; bus: isBus; stopped: vehicleStage===2
                    width: bus ? 26 : 23; height: bus ? 46 : 40
                    directionColor: axis==="ns" ? root.design.ns : root.design.eo
                    Rectangle { visible:simulation.selectedVehicle.id===vehicleId; anchors.fill:parent; anchors.margins:-5; color:"transparent"; border.color:"#f5d477"; border.width:2/root.sceneScale; radius:5; antialiasing:true }
                    Behavior on x { enabled: !root.reducedMotion; NumberAnimation { duration: 35 } }
                    Behavior on y { enabled: !root.reducedMotion; NumberAnimation { duration: 35 } }
                }
            }
            Repeater {
                model:root.editing ? [] : simulation.incidentIds
                Item {
                    required property int modelData
                    readonly property var incident:simulation.incidentStates[String(modelData)] || ({})
                    visible:!!incident.active
                    Item {
                        x:parent.incident.barrierX || 0;y:parent.incident.barrierY || 0
                        rotation:(parent.incident.heading || 0)-90
                        Rectangle {visible:!!parent.parent.incident.node;width:parent.parent.incident.width || 100;height:width;x:-width/2;y:-height/2;color:"#22c74737";border.color:root.design.red;border.width:3;radius:parent.parent.incident.width/2 || 0}
                        Rectangle {visible:!parent.parent.incident.node;x:-4;y:-(parent.parent.incident.width || 50)/2;width:8;height:parent.parent.incident.width || 50;color:root.design.red;border.color:"#fff2e2";border.width:1;antialiasing:true}
                    }
                    Rectangle {
                        x:(parent.incident.x || 0)-34/root.sceneScale;y:(parent.incident.y || 0)-48/root.sceneScale
                        width:(parent.incident.collision?90:68)/root.sceneScale;height:22/root.sceneScale;radius:3/root.sceneScale
                        color:"#fff2e2";border.color:root.design.red;border.width:1/root.sceneScale
                        Text {anchors.centerIn:parent;text:(parent.parent.incident.collision?"Choque #":"Bloqueo #")+parent.parent.modelData;font.pixelSize:10/root.sceneScale;font.bold:true;color:root.design.red}
                        MouseArea {anchors.fill:parent;cursorShape:Qt.PointingHandCursor;onClicked:simulation.selectVehicle(parent.parent.incident.vehicle)}
                    }
                }
            }
            Repeater {
                model: !root.drawing ? [] : root.maps.tool==="curve" && root.curveStage===2 ? [{a:root.drawingStart,b:root.curveCorner},{a:root.curveCorner,b:root.drawingEnd}] : [{a:root.drawingStart,b:root.drawingEnd}]
                Item {
                    required property var modelData
                    x:(modelData.a.x+.5)*80;y:(modelData.a.y+.5)*80
                    rotation:Math.atan2(modelData.b.y-modelData.a.y,modelData.b.x-modelData.a.x)*180/Math.PI
                    transformOrigin:Item.TopLeft;width:Math.hypot(modelData.b.x-modelData.a.x,modelData.b.y-modelData.a.y)*80
                    Rectangle { y:-(root.maps.drawingTwoWay?root.maps.drawingLanes*50:Math.max(50,root.maps.drawingLanes*25));width:parent.width;height:-2*y;color:root.stroke.valid?"#80398b77":"#80b55a42";border.color:root.stroke.valid?root.design.accent:root.design.red;border.width:3;antialiasing:true }
                    Rectangle { x:-12;y:-12;width:24;height:24;radius:12;color:root.design.accent;border.color:"white";border.width:2;antialiasing:true }
                    Item { visible:root.maps.drawingTwoWay;rotation:180;x:24;y:-25
                        Rectangle {x:-20;y:-9;width:25;height:4;rotation:40;color:"white";antialiasing:true}
                        Rectangle {x:-20;y:5;width:25;height:4;rotation:-40;color:"white";antialiasing:true}
                    }
                    Item { x:parent.width;y:root.maps.drawingTwoWay?25:0
                        Rectangle { x:-20;y:-9;width:25;height:4;rotation:40;color:"white";antialiasing:true }
                        Rectangle { x:-20;y:5;width:25;height:4;rotation:-40;color:"white";antialiasing:true }
                    }
                }
            }
            Rectangle {
                visible: mouse.dragNode>0 && mouse.moved
                x: Math.floor(mouse.worldPoint.x/80)*80+5; y: Math.floor(mouse.worldPoint.y/80)*80+5
                width: 70; height: 70; radius: 4; color: "#80206b62"; border.color: root.design.accent; border.width: 3
            }
        }
        Column {
            visible: root.editing && root.maps.nodes.length===0 && !root.drawing
            anchors.centerIn: parent; width: Math.min(360,parent.width-40); spacing: 10
            Label { width:parent.width;text:"Tu mapa empieza con una calle";horizontalAlignment:Text.AlignHCenter;color:root.design.text;font.pixelSize:18;font.weight:Font.DemiBold;wrapMode:Text.WordWrap }
            Label { width:parent.width;text:"Elige Dibujar calle y arrastra sobre la cuadrícula.
O comienza con un ejemplo del panel izquierdo.";horizontalAlignment:Text.AlignHCenter;color:root.design.muted;font.pixelSize:12;wrapMode:Text.WordWrap }
        }
        MouseArea {
            id: mouse; objectName: "mapMouseArea"; anchors.fill: parent; hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
            cursorShape: panning && pressed ? Qt.ClosedHandCursor : root.editing && root.maps.tool!=="select" ? Qt.CrossCursor : Qt.ArrowCursor
            property point origin
            property point last
            property point worldPoint
            property int dragNode: 0
            property var pressedSignal: ({id:0,axis:"ns"})
            property bool moved: false
            property bool panning: false
            property bool freshStroke: false
            focus: false
            onPressed: function(event) {
                forceActiveFocus();origin=Qt.point(event.x,event.y);last=origin;moved=false;pressedSignal={id:0,axis:"ns"};dragNode=0
                worldPoint=world.mapFromItem(mouse,event.x,event.y)
                panning=event.button!==Qt.LeftButton || !root.editing
                if(root.editing && event.button===Qt.LeftButton){
                    if(root.maps.tool==="curve") {root.drawingCursor=Qt.point(Math.floor(worldPoint.x/80),Math.floor(worldPoint.y/80));return}
                    if(root.maps.tool==="draw"){
                        freshStroke=!root.drawing;root.drawingCursor=Qt.point(Math.floor(worldPoint.x/80),Math.floor(worldPoint.y/80))
                        if(freshStroke){root.maps.clearMessage();root.drawingStart=root.drawingCursor;root.drawing=true}
                        return
                    }
                    if(root.maps.tool==="select"||root.maps.tool==="signals"){
                        pressedSignal=root.signalAt(worldPoint)
                        if(pressedSignal.id){root.maps.selectSignal(pressedSignal.id,pressedSignal.axis);return}
                    }
                    dragNode=root.maps.tool==="select" ? root.maps.hitNode(worldPoint.x,worldPoint.y) : 0
                    if(dragNode)root.maps.selectNode(dragNode)
                    panning=root.maps.tool==="select" && dragNode===0
                }
            }
            onPositionChanged: function(event) {
                worldPoint=world.mapFromItem(mouse,event.x,event.y)
                if(root.drawing)root.drawingCursor=Qt.point(Math.floor(worldPoint.x/80),Math.floor(worldPoint.y/80))
                if(!pressed)return
                if(Math.abs(event.x-origin.x)+Math.abs(event.y-origin.y)>5)moved=true
                if(panning && moved){root.panX+=event.x-last.x;root.panY+=event.y-last.y}
                last=Qt.point(event.x,event.y)
            }
            onReleased: function(event) {
                if(root.editing && event.button===Qt.LeftButton) {
                    var point=world.mapFromItem(mouse,event.x,event.y)
                    if(root.maps.tool==="curve") {
                        root.drawingCursor=Qt.point(Math.floor(point.x/80),Math.floor(point.y/80))
                        if(root.curveStage===0){root.maps.clearMessage();root.drawingStart=root.drawingCursor;root.curveStage=1;root.drawing=true}
                        else if(root.curveStage===1){if(root.stroke.valid){root.curveCorner=root.drawingEnd;root.curveStage=2}}
                        else {var a=root.drawingStart,c=root.curveCorner,b=root.drawingEnd;if(root.maps.drawCurve(a.x,a.y,c.x,c.y,b.x,b.y))root.cancelStroke()}
                    } else if(root.maps.tool==="draw"){
                        root.drawingCursor=Qt.point(Math.floor(point.x/80),Math.floor(point.y/80))
                        if(moved || !freshStroke){var start=root.drawingStart,end=root.drawingEnd;root.maps.drawStreet(start.x,start.y,end.x,end.y);root.cancelStroke()}
                    }else if(pressedSignal.id){root.maps.selectSignal(pressedSignal.id,pressedSignal.axis)}
                    else if(dragNode && moved)root.maps.moveNode(dragNode,Math.floor(point.x/80),Math.floor(point.y/80))
                    else if(!moved)root.maps.clickAt(point.x,point.y)
                } else if(!root.editing && !moved && event.button===Qt.LeftButton) {
                    var at=world.mapFromItem(mouse,event.x,event.y)
                    if(simulation.selectVehicleAt(at.x,at.y,8/root.sceneScale))root.maps.selectNode(0)
                    else {simulation.clearVehicleSelection();root.maps.selectNode(root.maps.hitNode(at.x,at.y))}
                }
                dragNode=0;panning=false;pressedSignal={id:0,axis:"ns"}
            }
            onCanceled: {dragNode=0;panning=false;root.cancelStroke()}
            onWheel: function(event) {root.zoomAt(event.angleDelta.y>0?1.12:1/1.12,event.x,event.y);event.accepted=true}
            Keys.onDeletePressed: if(root.editing){if(root.maps.selected.kind==="road")root.maps.deleteStreet();else root.maps.deleteSelection()}
            Keys.onEscapePressed: {simulation.clearVehicleSelection();if(root.drawing)root.cancelStroke();else{root.maps.tool="select";root.maps.selectNode(0)}}
        }
    }
    RowLayout {
        id: footer; height: 34; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 14; rightMargin: 14 }
        Label {
            Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 10; color: root.design.muted
            text: root.editing ? "Rueda: zoom · botón derecho: mover vista · Esc: cancelar" : (root.maps.selected.kind==="crossing" || root.maps.selected.kind==="roundabout") ? (root.maps.selected.kind==="roundabout"?"Rotonda ":"Cruce ")+root.maps.selected.id+" · pasos: "+((simulation.junctions[String(root.maps.selected.id)]||{}).passed||0)+" · cruzando: "+((simulation.junctions[String(root.maps.selected.id)]||{}).active||0)+" · fase: "+((simulation.junctions[String(root.maps.selected.id)]||{}).phase||"rojo") : simulation.selectedVehicle.id ? "Vehículo #"+simulation.selectedVehicle.id+" · "+simulation.selectedVehicle.state : "Pulsa un vehículo para ver su ruta y su espera, o un cruce para ver su fase"
        }
        UiButton { design:root.design; visible:!root.editing && root.maps.selected.kind==="crossing" && !simulation.status.running; text:"Configurar cruce";implicitHeight:32;onClicked:root.editRequested() }
        Label { text: root.editing ? (root.showGrid?"CUADRÍCULA":"CUADRÍCULA OCULTA") : "RED VIAL"; color: root.design.muted; font.pixelSize: 9; font.letterSpacing: 0.7 }
    }
}
