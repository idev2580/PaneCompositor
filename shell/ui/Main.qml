// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
pragma ComponentBehavior: Bound
import QtQuick

QtObject {
    id: shell
    property var powerProfiles: null
    property var autoLock: null
    required property var applications
    required property var windows
    required property var session
    required property var shellSettings
    required property var barScreens
    required property var desktopScreens
    required property var network
    required property var bluetooth
    required property var osk
    required property var rotation
    required property var brightness
    required property var audio
    required property var battery
    // NotificationServer: count for the top bar; list, dismiss and
    // dismissAll for the control panel's notification list.
    required property var notifications
    // SettingsLauncher: started by the control panel's gear button.
    required property var settingsApp
    // PortalStatusControl: active ScreenCast / RemoteDesktop indicator & stop UI.
    property var portalStatus: null
    property var tray: null
    readonly property int barHeight: 44
    readonly property bool barOnTop: shellSettings.barPosition !== "bottom"
    // Dark unless the daemon says light, purple unless it says blue (also
    // while it has not answered yet).
    property Binding themeScheme: Binding {
        target: Theme
        property: "dark"
        value: shell.shellSettings.colorScheme !== "light"
    }
    property Binding themeMainColor: Binding {
        target: Theme
        property: "mainColor"
        value: shell.shellSettings.mainColor === "blue" ? "blue" : "purple"
    }
    onBarOnTopChanged: {
        for (let i = 0; i < bars.count; ++i) barScreens.repositionBar(bars.objectAt(i))
    }
    // Orientation, monitor-mode and screen changes rebuild the bars and
    // dismiss every floating panel.
    property Connections targetWatcher: Connections {
        target: shell.barScreens
        function onTargetsChanged() {
            shell.tasks.hide()
            shell.portalPanel.hide()
            shell.barPopup.hide()
        }
    }
    // One wallpaper window per connected output on LayerBackground.
    property var desktopBackground: backgrounds.count > 0 ? backgrounds.objectAt(0) : null
    property Instantiator backgrounds: Instantiator {
        model: shell.desktopScreens.targets
        delegate: DesktopBackground {
            required property var modelData
            wallpaperType: shell.shellSettings.wallpaperType
            wallpaperSource: shell.shellSettings.wallpaperSource
            wallpaperColor: shell.shellSettings.wallpaperColor
            wallpaperFit: shell.shellSettings.wallpaperFit
        }
        onObjectAdded: function(index, object) { shell.desktopScreens.configureBackground(object, model[index].screen) }
    }
    // One bar per target screen; kept for tests and single-bar callers.
    property var topBar: bars.count > 0 ? bars.objectAt(0) : null
    property Instantiator bars: Instantiator {
        model: shell.barScreens.targets
        delegate: TopBar {
            barScreens: shell.barScreens
            required property var modelData
            height: shell.barHeight
            // Follow the reveal target even while the closing window is still visible.
            launcherOpen: !!shell.launcher?.visible && shell.launcher.requestedOpen
            controlsOpen: !!shell.controls?.visible && shell.controls.requestedOpen
            clockOpen: !!shell.barPopup?.visible && !shell.barPopup.item
            panelOpen: !!(shell.launcher?.visible || shell.controls?.visible ||
                          shell.tasks?.visible || shell.portalPanel?.visible || shell.barPopup?.visible)
            onConcealedChanged: shell.barScreens.updateInput(this)
            onWidthChanged: { if (concealed) shell.barScreens.updateInput(this) }
            applications: shell.applications
            windows: shell.windows
            network: shell.network
            bluetooth: shell.bluetooth
            audio: shell.audio
            battery: shell.battery
            notificationCount: shell.notifications.count
            portalStatus: shell.portalStatus
            tray: shell.tray
            onPopupRequested: (item, center) => shell.toggleBarPopup(item, center)
            portrait: modelData.portrait
            positionTop: shell.barOnTop
            targetWidth: modelData.width
            onTaskbarAppClicked: {
                shell.launcher.dismiss()
                shell.barPopup.hide()
            }
            onLauncherRequested: shell.toggleLauncher()
            onControlsRequested: shell.toggleControls()
            onPortalStatusRequested: shell.togglePortalStatus()
            onWindowsRequested: function(appId) { shell.requestTasks(appId) }
        }
        onObjectAdded: function(index, object) { shell.barScreens.configureBar(object, model[index].screen) }
    }
    property BarPopup barPopup: BarPopup {
        barHeight: shell.barHeight
        top: shell.barOnTop
    }
    function toggleBarPopup(item, center) {
        launcher.dismiss()
        controls.dismiss()
        tasks.hide()
        portalPanel.hide()
        barPopup.toggle(item, center)
    }
    property LevelToast toast: LevelToast {}
    property Connections volumeWatcher: Connections {
        target: shell.audio
        function onVolumeChanged() {
            shell.toast.display(shell.audio.muted ? qsTr("Muted") : qsTr("Volume"), shell.audio.volume)
        }
    }
    property Connections brightnessWatcher: Connections {
        target: shell.brightness
        function onBrightnessChanged() { shell.toast.display(qsTr("Brightness"), shell.brightness.brightness) }
    }
    property WindowList tasks: WindowList {
        applications: shell.applications
        windows: shell.windows
        barHeight: shell.barHeight
    }
    property PortalStatusPanel portalPanel: PortalStatusPanel {
        portalStatus: shell.portalStatus
        barHeight: shell.barHeight
    }
    property LauncherPanel launcher: LauncherPanel {
        transparency: shell.shellSettings.transparency?.launcher ?? 12
        barHeight: shell.barHeight
        barOnTop: shell.barOnTop
        applications: shell.applications
        windows: shell.windows
        session: shell.session
    }
    property ControlPanel controls: ControlPanel {
        powerProfiles: shell.powerProfiles
        autoLock: shell.autoLock
        transparency: shell.shellSettings.transparency?.controls ?? 12
        barHeight: shell.barHeight
        network: shell.network
        bluetooth: shell.bluetooth
        osk: shell.osk
        rotation: shell.rotation
        brightness: shell.brightness
        audio: shell.audio
        notifications: shell.notifications
        settingsApp: shell.settingsApp
    }
    // A Wi-Fi password or Bluetooth pairing question waits for an answer
    // with a timeout, so the panel opens on its page by itself (D46). A
    // question on screen is not pushed away by the other kind; that one
    // is shown once the first is answered.
    readonly property string passwordRequest: network.passwordRequestSsid
    readonly property var pairingRequest: bluetooth.pairingRequest
    // Functions, not bindings: read inside a change handler, a binding
    // may not have caught up yet.
    function passwordPending() { return network.passwordRequestSsid !== "" }
    function pairingPending() { return bluetooth.pairingRequest.address !== undefined }
    onPasswordRequestChanged: passwordPending() ? showRequest("wifi") : showPendingRequest()
    onPairingRequestChanged: pairingPending() ? showRequest("bluetooth") : showPendingRequest()
    // A question kept waiting behind the other kind ("wifi"/"bluetooth").
    property string queuedRequest: ""
    // When the question in front is left without an answer (Back, closing
    // the panel), the waiting one is shown instead of timing out unseen.
    property Connections panelWatcher: Connections {
        target: shell.controls
        function onVisibleChanged() { Qt.callLater(shell.showQueuedRequest) }
        function onPageChanged() { Qt.callLater(shell.showQueuedRequest) }
    }
    function showQueuedRequest() {
        const queued = queuedRequest
        if (queued === "" || (controls.visible && controls.requestedOpen && controls.currentPage() !== "")) return
        queuedRequest = ""
        if (queued === "wifi" ? passwordPending() : pairingPending()) showRequest(queued)
    }
    function showPendingRequest() {
        if (passwordPending()) showRequest("wifi")
        else if (pairingPending()) showRequest("bluetooth")
    }
    function showRequest(page) {
        barPopup.hide()
        const showing = controls.visible && controls.requestedOpen ? controls.currentPage() : ""
        const otherOpen = page === "wifi" ? showing === "bluetooth" && pairingPending()
            : showing === "wifi" && passwordPending()
        if (otherOpen) {
            queuedRequest = page
            return
        }
        if (queuedRequest === page) queuedRequest = ""
        launcher.dismiss()
        tasks.hide()
        controls.openPage(page)
    }
    function toggleLauncher() {
        barPopup.hide()
        controls.dismiss()
        tasks.hide()
        portalPanel.hide()
        launcher.toggle()
    }
    function toggleControls() {
        barPopup.hide()
        launcher.dismiss()
        tasks.hide()
        portalPanel.hide()
        controls.toggle()
    }
    function togglePortalStatus() {
        barPopup.hide()
        launcher.dismiss()
        controls.dismiss()
        tasks.hide()
        portalPanel.visible = !portalPanel.visible
    }
    function requestTasks(appId) {
        barPopup.hide()
        launcher.dismiss()
        controls.dismiss()
        portalPanel.hide()
        tasks.appId = appId
        tasks.visible = !tasks.visible || tasks.previousAppId !== appId
        tasks.previousAppId = appId
    }
}
