// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick

Item {
    id: reveal
    objectName: "launcherReveal"
    required property bool shown
    // Grow from the corner next to the bar's Apps button: top-left for a
    // top bar, bottom-left for a bottom bar.
    property bool fromBottom: false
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
        console.warn("Launcher animation stalled", shown ? "opening" : "closing",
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
    property Item viewport: Item {
        parent: reveal
        objectName: "launcherRevealClip"
        width: reveal.width * reveal.progress
        height: reveal.height * reveal.progress
        y: reveal.fromBottom ? reveal.height - height : 0
        clip: true
        Item {
            id: content
            // Keep the content fixed on screen while the clip grows.
            y: -parent.y
            width: reveal.width
            height: reveal.height
            enabled: reveal.shown && !reveal.animating
        }
    }
}
