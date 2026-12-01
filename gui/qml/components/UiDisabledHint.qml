import QtQuick
import QtQuick.Controls

// A passive overlay keeps explanations reachable when the actual control is disabled.
// It clips itself to every scrolling ancestor and never accepts a click.
Item {
    id: hint
    required property Item target
    parent: target ? target.Overlay.overlay : null
    objectName: target.objectName.length ? target.objectName + "DisabledHint" : ""
    z: 100
    visible: target.visible && !target.enabled && width > 0 && height > 0
    function updateBounds() {
        if(!parent || !target) return
        var a=target.mapToItem(parent,0,0)
        var b=target.mapToItem(parent,target.width,target.height)
        for(var p=target.parent;p;p=p.parent){
            if(!p.visible){width=0;height=0;return}
            if(p.clip){var c=p.mapToItem(parent,0,0),d=p.mapToItem(parent,p.width,p.height);a.x=Math.max(a.x,c.x);a.y=Math.max(a.y,c.y);b.x=Math.min(b.x,d.x);b.y=Math.min(b.y,d.y)}
        }
        x=a.x;y=a.y;width=Math.max(0,b.x-a.x);height=Math.max(0,b.y-a.y)
    }
    Timer {interval:100;repeat:true;running:hint.target.visible && !hint.target.enabled;triggeredOnStart:true;onTriggered:hint.updateBounds()}
    HoverHandler {id:hover}
    readonly property bool showing: visible && hover.hovered && target.tooltipText.length > 0
    ToolTip.visible: showing
    ToolTip.text: target.tooltipText
    ToolTip.delay: 500
}
