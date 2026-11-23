// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Fusion
import Orbit

ApplicationWindow {
    id: root
    width: 1920
    height: 1080
    visible: true
    title: qsTr("Orbit")

    // 0 light, 1 dark. Everything that depends on the theme animates with it.
    property real dark: themeSwitch.checked ? 1 : 0
    Behavior on dark {
        NumberAnimation { duration: 1000; easing.type: Easing.InOutQuad }
    }

    function blend(a: color, b: color, t: real): color {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
                       a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t)
    }
    function mix(a: color, b: color): color {
        return blend(a, b, dark)
    }

    // The colors of the controls, derived from the color theme of the view
    QtObject {
        id: lightTheme
        readonly property color window: orbit.themeColors.lightWindow
        readonly property color text: orbit.themeColors.lightText
        readonly property color dim: root.blend(text, window, 0.45)
        readonly property color base: Qt.rgba(1, 1, 1, 1)
        readonly property color button: root.blend(window, base, 0.6)
        readonly property color highlight: orbit.themeColors.lightAccent
        readonly property color mid: Qt.darker(window, 1.22)
        readonly property color edge: Qt.darker(window, 1.1)
    }
    QtObject {
        id: darkTheme
        readonly property color window: orbit.themeColors.darkWindow
        readonly property color text: root.blend(Qt.rgba(1, 1, 1, 1), highlight, 0.06)
        readonly property color dim: root.blend(text, window, 0.42)
        readonly property color base: Qt.darker(window, 1.3)
        readonly property color button: Qt.lighter(window, 1.6)
        readonly property color highlight: orbit.themeColors.darkAccent
        readonly property color mid: Qt.lighter(window, 2.6)
        readonly property color edge: Qt.lighter(window, 1.7)
        readonly property color shadow: Qt.rgba(0, 0, 0, 1)
    }

    palette {
        window: root.mix(lightTheme.window, darkTheme.window)
        windowText: root.mix(lightTheme.text, darkTheme.text)
        text: root.mix(lightTheme.text, darkTheme.text)
        buttonText: root.mix(lightTheme.text, darkTheme.text)
        base: root.mix(lightTheme.base, darkTheme.base)
        alternateBase: root.mix(lightTheme.window, darkTheme.window)
        button: root.mix(lightTheme.button, darkTheme.button)
        highlight: root.mix(lightTheme.highlight, darkTheme.highlight)
        highlightedText: "#ffffff"
        mid: root.mix(lightTheme.mid, darkTheme.mid)
        midlight: root.mix(lightTheme.edge, darkTheme.edge)
        light: root.mix(lightTheme.base, darkTheme.button)
        dark: root.mix(lightTheme.mid, darkTheme.base)
        shadow: root.mix(lightTheme.mid, darkTheme.shadow)
        placeholderText: root.mix(lightTheme.dim, darkTheme.dim)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // The controls are plain Qt Quick Controls, only the main view is
        // painted with QCanvasPainter.
        Pane {
            Layout.preferredWidth: 360
            Layout.fillHeight: true
            padding: 28

            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                Label {
                    text: qsTr("Orbit")
                    font.pixelSize: 26
                    font.weight: Font.DemiBold
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("The view on the right is painted with Qt Canvas Painter. The galaxy and "
                               + "the dynamic panels use custom brushes. These controls are Qt Quick Controls.")
                    wrapMode: Text.WordWrap
                    color: root.mix(lightTheme.dim, darkTheme.dim)
                }

                SectionLabel { text: qsTr("Effects") }
                RowLayout {
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Background")
                    }
                    Switch {
                        checked: orbit.backgroundEffects
                        onToggled: orbit.backgroundEffects = checked
                    }
                }
                RowLayout {
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Brushes")
                    }
                    Switch {
                        checked: orbit.brushEffects
                        onToggled: orbit.brushEffects = checked
                    }
                }

                SectionLabel { text: qsTr("Alerts") }
                Button {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    text: checked ? qsTr("Close the warning") : qsTr("Show a warning")
                    checkable: true
                    checked: orbit.warningOpen
                    onToggled: orbit.warningOpen = checked
                }

                SectionLabel { text: qsTr("Appearance") }
                RowLayout {
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Dark mode")
                    }
                    Switch {
                        id: themeSwitch
                        checked: true
                    }
                }
                RowLayout {
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Color theme")
                    }
                    ComboBox {
                        model: orbit.colorThemes
                        currentIndex: orbit.colorTheme
                        onActivated: index => orbit.colorTheme = index
                    }
                }

                Item { Layout.fillHeight: true }

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Move the mouse over the view to stir the galaxy.")
                    visible: orbit.backgroundEffects
                    wrapMode: Text.WordWrap
                    color: root.mix(lightTheme.dim, darkTheme.dim)
                }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: 1
            color: root.mix(lightTheme.mid, darkTheme.edge)
        }

        OrbitItem {
            id: orbit
            Layout.fillWidth: true
            Layout.fillHeight: true
            dark: root.dark
        }
    }

    // The charts animate continuously
    FrameAnimation {
        running: true
        onTriggered: orbit.update()
    }

    component SectionLabel: Label {
        Layout.topMargin: 22
        font.pixelSize: 13
        font.weight: Font.DemiBold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 1.2
        color: root.mix(lightTheme.dim, darkTheme.dim)
    }

}
