// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

// Right-edge slide-in / slide-out transition for the control panel.
// Mirrors LauncherReveal's timing curve (200 ms OutCubic / InCubic) and
// stalled-animation timeout rescue so panel motion feels consistent across
// the shell.
Item {
    id: reveal
    objectName: "controlPanelReveal"
    required property bool shown
    property real progress: 0
    readonly property int animationDuration: 200
    readonly property bool animating: revealAnimation.running
    readonly property bool opening: animating && shown
    readonly property bool closing: animating && !shown
    property QtObject timeout
    property Connections timeoutHandler: Connections {
        target: reveal.timeout
        function onTimeout() { reveal.finishStalledTransition() }
    }
    function finishStalledTransition() {
        if (!animating) return
        console.warn("Control panel animation stalled", shown ? "opening" : "closing",
                     "progress", progress, "size", width, height)
        revealAnimation.stop()
        progress = shown ? 1 : 0
        if (!shown) closed()
    }
    onAnimatingChanged: {
        if (!timeout) return
        if (animating) timeout.start(animationDuration * 3)
        else timeout.stop()
    }
    signal closed()
    function reset() { revealAnimation.stop(); progress = 0 }
    default property alias contents: content.data
    clip: true
    onShownChanged: {
        revealAnimation.stop()
        const destination = shown ? 1 : 0
        if (progress === destination) {
            if (!shown) Qt.callLater(function() { if (!reveal.shown && reveal.progress === 0) reveal.closed() })
            return
        }
        revealAnimation.from = progress
        revealAnimation.to = destination
        revealAnimation.duration = Math.max(1, Math.round(animationDuration * Math.abs(destination - progress)))
        revealAnimation.easing.type = shown ? Easing.OutCubic : Easing.InCubic
        revealAnimation.start()
    }
    property NumberAnimation animator: NumberAnimation {
        id: revealAnimation
        target: reveal
        property: "progress"
        onFinished: { if (!reveal.shown) reveal.closed() }
    }
    Item {
        id: content
        objectName: "controlPanelRevealContent"
        x: reveal.width * (1 - reveal.progress)
        width: reveal.width
        height: reveal.height
    }
    // Block pointer interaction while sliding out without disabling child
    // controls (which would flash them in their disabled palette colour).
    MouseArea {
        anchors.fill: parent
        visible: reveal.closing
        enabled: visible
    }
}
