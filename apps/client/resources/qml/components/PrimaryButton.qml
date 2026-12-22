import QtQuick
import QtQuick.Controls

Button {
    id: button
    horizontalPadding: 16
    verticalPadding: 8
    font.bold: true
    palette.buttonText: enabled ? "#0e302b" : "#96a7bf"

    background: Rectangle {
        radius: 6
        color: !button.enabled ? palette.button : button.down ? "#4bbfa2"
                              : button.hovered ? "#94eed6" : palette.highlight
        border.color: button.visualFocus ? palette.text : "transparent"
    }
}
