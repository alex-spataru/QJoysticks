/*
 * Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
 *
 * SPDX-License-Identifier: MIT
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

ApplicationWindow {
    id: root

    //
    // The joystick picked in the selector. IDs are list positions, so the picture is rebuilt
    // whenever the list changes
    //
    property int js: 0

    //
    // Bumped when the device list changes (device) and when an input of the selected joystick
    // moves (reading). Bindings that name one of them are re-evaluated on that bump
    //
    property int device: 0
    property int reading: 0

    readonly property int plotSize: 96
    readonly property string monoFamily: Qt.platform.os === "osx" ? "Menlo" : "monospace"
    readonly property int tileWidth: 112
    readonly property bool exists: root.device >= 0 && QJoysticks.joystickExists(root.js)
    readonly property bool gamepad: root.device >= 0 && QJoysticks.isGamepad(root.js)

    //
    // The library numbers a gamepad's inputs the same on every computer, in this order. It
    // gives each a short name to save (QJoysticks::gamepadButtonName in C++); these are the
    // words to show a person
    //
    readonly property var hatNames: [qsTr("Up"), qsTr("Right"), qsTr("Down"), qsTr("Left")]
    readonly property var buttonNames: [
        qsTr("A (Bottom)"), qsTr("B (Right)"), qsTr("X (Left)"), qsTr("Y (Top)"),
        qsTr("Back"), qsTr("Guide"), qsTr("Start"),
        qsTr("Left Stick Click"), qsTr("Right Stick Click"),
        qsTr("Left Shoulder"), qsTr("Right Shoulder"),
        qsTr("D-pad Up"), qsTr("D-pad Down"), qsTr("D-pad Left"), qsTr("D-pad Right"),
        qsTr("Extra 1"), qsTr("Right Paddle 1"), qsTr("Left Paddle 1"),
        qsTr("Right Paddle 2"), qsTr("Left Paddle 2"), qsTr("Touchpad"),
        qsTr("Extra 2"), qsTr("Extra 3"), qsTr("Extra 4"), qsTr("Extra 5"), qsTr("Extra 6")
    ]

    width: 760
    height: 640
    visible: true
    minimumWidth: 520
    minimumHeight: 360
    title: qsTr("QJoysticks Example")

    function axisValue(index) {
        return root.reading >= 0 ? QJoysticks.getAxis(root.js, index) : 0
    }

    function pressed(index) {
        return root.reading >= 0 && QJoysticks.getButton(root.js, index)
    }

    function hatText(index) {
        var angle = root.reading >= 0 ? QJoysticks.getPOV(root.js, index) : -1
        if (angle < 0)
            return qsTr("Centered")

        if (angle % 90 === 0)
            return root.hatNames[(angle / 90) % 4]

        return qsTr("%1°").arg(angle)
    }

    //
    // A gamepad lists only the buttons it has, each under what is printed on it where the
    // library knows that (A, Cross) and under its position otherwise. Any other joystick lists
    // its driver's numbers
    //
    function buttonList() {
        var list = []
        if (!root.exists)
            return list

        var count = QJoysticks.getNumButtons(root.js)
        for (var i = 0; i < count; ++i) {
            if (root.gamepad && !QJoysticks.hasButton(root.js, i))
                continue

            var label = qsTr("Button %1").arg(i)
            if (root.gamepad)
                label = QJoysticks.getButtonLabel(root.js, i) || root.buttonNames[i]

            list.push({"index": i, "label": label})
        }

        return list
    }

    function kindText() {
        if (!root.gamepad)
            return qsTr("Joystick")

        var type = QJoysticks.getType(root.js)
        if (type.startsWith("xbox"))
            return qsTr("Xbox gamepad")

        if (type.startsWith("ps"))
            return qsTr("PlayStation gamepad")

        if (type.startsWith("switch") || type.startsWith("joycon"))
            return qsTr("Nintendo gamepad")

        return qsTr("Gamepad")
    }

    function usbId(value) {
        return value > 0 ? ("0000" + value.toString(16)).slice(-4) : qsTr("unknown")
    }

    Connections {
        target: QJoysticks

        function onCountChanged() {
            root.device += 1
            root.reading += 1
        }

        function onAxisChanged(js) {
            if (js === root.js)
                root.reading += 1
        }

        function onButtonChanged(js) {
            if (js === root.js)
                root.reading += 1
        }

        function onPovChanged(js) {
            if (js === root.js)
                root.reading += 1
        }
    }

    //
    // One input: a bar that fills with the value, the input's name, and the value in digits
    //
    component Tile: Rectangle {
        id: tile

        property real fill: 0
        property bool lit: false
        property string label: ""
        property string valueText: ""

        radius: 2
        border.width: 1
        implicitHeight: 40
        color: root.palette.base
        implicitWidth: root.tileWidth
        border.color: tile.lit ? root.palette.highlight : root.palette.mid

        Rectangle {
            id: track

            x: 1
            y: 1
            width: 6
            color: root.palette.mid
            height: parent.height - 2

            Rectangle {
                width: parent.width
                anchors.bottom: parent.bottom
                color: root.palette.highlight
                height: parent.height * Math.max(0, Math.min(1, tile.fill))
            }
        }

        Column {
            spacing: 1
            anchors.leftMargin: 6
            anchors.rightMargin: 4
            anchors.left: track.right
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter

            Label {
                opacity: 0.6
                text: tile.label
                width: parent.width
                font.pixelSize: 10
                elide: Text.ElideRight
                font.capitalization: Font.AllUppercase
            }

            Label {
                width: parent.width
                text: tile.valueText
                elide: Text.ElideRight
                font.family: root.monoFamily
            }
        }
    }

    //
    // Where a stick stands: the circle is its full travel
    //
    component StickPlot: Item {
        id: plot

        property real valueX: 0
        property real valueY: 0

        implicitWidth: root.plotSize
        implicitHeight: root.plotSize

        Rectangle {
            border.width: 1
            radius: width / 2
            anchors.fill: parent
            color: root.palette.base
            border.color: root.palette.mid
        }

        Rectangle {
            width: 1
            height: parent.height
            color: root.palette.mid
            anchors.centerIn: parent
        }

        Rectangle {
            height: 1
            width: parent.width
            color: root.palette.mid
            anchors.centerIn: parent
        }

        Rectangle {
            width: 10
            height: 10
            radius: 5
            color: root.palette.highlight
            x: (plot.width - width) / 2 + plot.valueX * (plot.width - width) / 2
            y: (plot.height - height) / 2 + plot.valueY * (plot.height - height) / 2
        }
    }

    //
    // One stick: its name, its two axes in digits, and the plot
    //
    component StickPanel: Row {
        id: panel

        property int axisX: 0
        property int axisY: 1
        property string title: ""

        spacing: 8

        Column {
            spacing: 4

            Label {
                font.bold: true
                text: panel.title
                font.pixelSize: 10
                font.capitalization: Font.AllUppercase
            }

            Tile {
                label: qsTr("X")
                fill: Math.abs(root.axisValue(panel.axisX))
                valueText: root.axisValue(panel.axisX).toFixed(2)
            }

            Tile {
                label: qsTr("Y")
                fill: Math.abs(root.axisValue(panel.axisY))
                valueText: root.axisValue(panel.axisY).toFixed(2)
            }
        }

        StickPlot {
            valueX: root.axisValue(panel.axisX)
            valueY: root.axisValue(panel.axisY)
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    ColumnLayout {
        spacing: 12
        anchors.margins: 12
        anchors.fill: parent

        //
        // Joystick selector, and a short rumble for a joystick that can do it
        //
        RowLayout {
            spacing: 8
            Layout.fillWidth: true

            ComboBox {
                id: selector

                Layout.fillWidth: true
                model: QJoysticks.deviceNames
                onCurrentIndexChanged: {
                    root.js = Math.max(0, currentIndex)
                    root.device += 1
                    root.reading += 1
                }
            }

            Button {
                text: qsTr("Rumble")
                enabled: root.exists
                onClicked: QJoysticks.rumble(root.js, 0.6, 300)
            }
        }

        Label {
            opacity: 0.6
            visible: !root.exists
            Layout.fillWidth: true
            Layout.fillHeight: true
            wrapMode: Text.WordWrap
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            text: QJoysticks.available ? qsTr("Attach a joystick or gamepad to see its inputs.")
                                       : qsTr("Joystick input could not be started.")
        }

        Flickable {
            id: body

            clip: true
            visible: root.exists
            contentWidth: width
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: view.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            ColumnLayout {
                id: view

                spacing: 12
                width: body.width - 14

                //
                // What the device is
                //
                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true

                    Label {
                        font.bold: true
                        font.pixelSize: 20
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: root.exists ? QJoysticks.getName(root.js) : ""
                    }

                    Label {
                        opacity: 0.6
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: !root.exists ? "" : qsTr("%1 · Vendor %2 · Product %3")
                                                    .arg(root.kindText())
                                                    .arg(root.usbId(QJoysticks.getVendor(root.js)))
                                                    .arg(root.usbId(QJoysticks.getProduct(root.js)))
                    }
                }

                Label {
                    opacity: 0.8
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: root.gamepad
                          ? qsTr("Standard gamepad: sticks and buttons are known by name, and "
                                 + "their numbers are the same on every computer.")
                          : qsTr("Not a standard gamepad: the numbers below are this joystick's "
                                 + "own, and may differ on another computer.")
                }

                //
                // Buttons, and for a gamepad its two triggers
                //
                Flow {
                    spacing: 6
                    Layout.fillWidth: true

                    Repeater {
                        model: root.device >= 0 ? root.buttonList() : []

                        delegate: Tile {
                            required property var modelData

                            label: modelData.label
                            lit: root.pressed(modelData.index)
                            fill: root.pressed(modelData.index) ? 1 : 0
                            valueText: root.pressed(modelData.index) ? "1.00" : "0.00"
                        }
                    }

                    Tile {
                        visible: root.gamepad
                        label: qsTr("Left Trigger")
                        fill: root.axisValue(4)
                        valueText: root.axisValue(4).toFixed(2)
                    }

                    Tile {
                        visible: root.gamepad
                        label: qsTr("Right Trigger")
                        fill: root.axisValue(5)
                        valueText: root.axisValue(5).toFixed(2)
                    }
                }

                //
                // A gamepad's two sticks
                //
                Flow {
                    spacing: 24
                    visible: root.gamepad
                    Layout.fillWidth: true

                    StickPanel {
                        axisX: 0
                        axisY: 1
                        title: qsTr("Left Stick")
                    }

                    StickPanel {
                        axisX: 2
                        axisY: 3
                        title: qsTr("Right Stick")
                    }
                }

                //
                // Any other joystick: every axis and POV by number
                //
                Flow {
                    spacing: 6
                    Layout.fillWidth: true
                    visible: root.exists && !root.gamepad

                    Repeater {
                        model: root.exists && !root.gamepad ? QJoysticks.getNumAxes(root.js) : 0

                        delegate: Tile {
                            required property int index

                            label: qsTr("Axis %1").arg(index)
                            fill: Math.abs(root.axisValue(index))
                            valueText: root.axisValue(index).toFixed(2)
                        }
                    }

                    Repeater {
                        model: root.exists && !root.gamepad ? QJoysticks.getNumPOVs(root.js) : 0

                        delegate: Tile {
                            required property int index

                            label: qsTr("POV %1").arg(index)
                            valueText: root.hatText(index)
                            lit: root.reading >= 0 && QJoysticks.getPOV(root.js, index) >= 0
                        }
                    }
                }
            }
        }
    }
}
