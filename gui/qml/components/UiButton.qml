import QtQuick
import QtQuick.Controls

Button {
    id: control
    required property var design
    property bool primary: false
    property string variant: primary ? "primary" : "secondary"
    property string symbol: ""
    property string tooltipText: enabled ? text : "Esta acción no está disponible en el estado actual."
    readonly property color tone: variant === "danger" ? design.danger : variant === "warning" ? design.warning : design.accent
    implicitHeight: design.controlHeight
    implicitWidth: Math.max(80, label.implicitWidth + 24)
    padding: 8
    hoverEnabled: true
    UiDisabledHint {target:control}
    activeFocusOnTab: true
    Accessible.description: tooltipText
    ToolTip.visible: hovered && tooltipText.length > 0
    ToolTip.text: tooltipText
    ToolTip.delay: 500
    font.pixelSize: 12; font.weight: Font.Medium
    contentItem: Text {
        id: label
        text: (control.symbol.length ? control.symbol + "  " : "") + control.text
        font: control.font
        color: !control.enabled ? control.design.disabledText : control.variant === "primary" ? "white" : control.variant === "warning" || control.variant === "danger" ? control.tone : control.design.text
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: control.design.radius
        color: !control.enabled ? control.design.surface : control.variant === "primary" ? (control.down || control.hovered ? control.design.accentHover : control.design.accent) : control.down ? control.design.accentLight : control.variant === "warning" ? control.design.warningSurface : control.variant === "danger" ? control.design.dangerSurface : control.hovered ? control.design.surface : control.variant === "ghost" ? "transparent" : control.design.panel
        border.color: control.activeFocus ? control.design.accent : control.variant === "primary" || control.variant === "warning" || control.variant === "danger" ? control.tone : control.variant === "ghost" && !control.hovered ? "transparent" : control.design.strongBorder
        border.width: control.activeFocus ? 2 : 1
    }
}
