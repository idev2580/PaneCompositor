import QtQuick
import QtQuick.Controls
import QtTest
import "../ui"

TestCase {
    name: "ShellInteractions"
    ListModel {
        id: applications
        property string query: ""
        property string error: ""
        property string category: ""
        property var categories: ["Utility", "Game"]
        property var favorites: []
        function moveFavorite(id, targetId) {
            let items = favorites.slice()
            const from = items.findIndex(function(app) { return app.appId === id })
            const to = items.findIndex(function(app) { return app.appId === targetId })
            if (from < 0 || to < 0 || from === to) return false
            items.splice(to, 0, items.splice(from, 1)[0])
            favorites = items
            return true
        }
        function launchId(id) { return launch(0) }
        function toggleFavorite(id) { favorites = favorites.length ? [] : [{appId: id, name: "Terminal", iconName: "utilities-terminal", iconSource: "", favorite: true}] }
        function application(id) { return {appId: id, name: "Terminal", iconName: "utilities-terminal", iconSource: ""} }
        property bool launchResult: false
        property int lastLaunchedRow: -1
        function launch(row) {
            lastLaunchedRow = row
            return launchResult
        }
        ListElement { name: "Terminal"; iconName: "utilities-terminal"; iconSource: ""; appId: "terminal.desktop"; favorite: false; description: "Run commands in a terminal"; section: "T" }
    }
    QtObject {
        id: windows
        property var windows: []
        property var groups: []
        property bool available: true
        property int activated: -1
        property var maximizedCalls: []
        property var minimizedCalls: []
        property var closedIds: []
        property var centeredIds: []
        function activate(id) { activated = id }
        function close(id) { closedIds.push(id) }
        function setMaximized(id, maximized) { maximizedCalls.push({id: id, value: maximized}) }
        function setMinimized(id, minimized) { minimizedCalls.push({id: id, value: minimized}) }
        function centerWindow(id) { centeredIds.push(id); return true }
        function isRunning(id) { return this.windows.some(function(w) { return w.appId === id }) }
    }
    QtObject {
        id: session
        property string userName: "Test user"
        property string userIcon: ""
        property string error: ""
        property bool busy: false
        function request(action) { fail("Session action must not execute in UI tests") }
    }
    QtObject {
        id: shellSettings
        property string barPosition: "top"
        property string barMonitors: "primary"
        property bool available: true
    }
    QtObject {
        id: barScreens
        property var targets: [{screen: null, name: "test", portrait: false, width: 1000}]
        property var configuredBars: []
        property var repositionedBars: []
        function configureBar(bar, screen) { configuredBars.push(bar) }
        function repositionBar(bar) { repositionedBars.push(bar) }
        function refresh() { }
    }
    Main { id: shell; applications: applications; windows: windows; session: session; shellSettings: shellSettings; barScreens: barScreens }
    function toggleLauncher() {
        shell.toggleLauncher()
        if (shell.launcher.visible) {
            const reveal = findChild(shell.launcher, "launcherReveal")
            tryVerify(function() { return reveal.progress === 1 && !reveal.opening })
        }
    }
    function cleanup() {
        shell.launcher.hide()
        shell.controls.hide()
        shell.tasks.hide()
        shell.launcher.currentTab = 0
        applications.favorites = []
        applications.category = ""
        windows.windows = []
        windows.groups = []
        windows.maximizedCalls = []
        windows.minimizedCalls = []
        windows.closedIds = []
        windows.centeredIds = []
        shellSettings.barPosition = "top"
        shellSettings.barMonitors = "primary"
        barScreens.targets = [{screen: null, name: "test", portrait: false, width: 1000}]
        barScreens.configuredBars = []
        barScreens.repositionedBars = []
        applications.launchResult = false
        applications.lastLaunchedRow = -1
        tryVerify(function() { return shell.topBar !== null })
    }
    function test_panelsAreMutuallyExclusive() {
        toggleLauncher()
        verify(shell.launcher.visible)
        verify(!shell.controls.visible)
        shell.toggleControls()
        tryCompare(shell.launcher, "visible", false)
        verify(shell.controls.visible)
        shell.toggleControls()
        verify(!shell.controls.visible)
    }
    function test_launchOnlyClosesOnSuccess() {
        shell.launcher.currentTab = 1
        toggleLauncher()
        const list = findChild(shell.launcher, "applicationsList")
        compare(list.count, 1)
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        const button = list.itemAtIndex(0)
        mouseClick(button, button.width / 2, button.height / 2)
        compare(applications.lastLaunchedRow, 0)
        verify(shell.launcher.visible)
        applications.launchResult = true
        mouseClick(button, button.width / 2, button.height / 2)
        tryCompare(shell.launcher, "visible", false)
    }
    function test_topBarButtons() {
        findChild(shell.topBar, "launcherButton").clicked()
        verify(shell.launcher.visible)
        findChild(shell.topBar, "controlsButton").clicked()
        verify(shell.controls.visible)
        tryCompare(shell.launcher, "visible", false)
    }
    function test_searchForwardsQuery() {
        const search = findChild(shell.launcher, "launcherSearch")
        verify(search !== null)
        search.text = "Terminal"
        compare(applications.query, "Terminal")
        search.text = ""
    }
    function test_favoriteContextMenu() {
        shell.launcher.currentTab = 1
        toggleLauncher()
        const list = findChild(shell.launcher, "applicationsList")
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        const button = list.itemAtIndex(0)
        mouseClick(button, 20, 20, Qt.RightButton)
        const menu = findChild(button, "favoriteMenu")
        tryCompare(menu, "visible", true)
        findChild(button, "favoriteAction").triggered()
        compare(applications.favorites.length, 1)
        menu.close()
        mousePress(button, 20, 20, Qt.LeftButton)
        wait(1000)
        tryCompare(menu, "visible", true)
        mouseRelease(button, 20, 20, Qt.LeftButton)
        compare(applications.lastLaunchedRow, -1)
        menu.close()
    }
    function test_nextFavoritePage_data() {
        return [{tag: "landscape", w: 1000, h: 700}, {tag: "portrait", w: 420, h: 900}]
    }
    function test_nextFavoritePage(data) {
        const oldWidth = shell.launcher.width
        const oldHeight = shell.launcher.height
        try {
            shell.launcher.width = data.w
            shell.launcher.height = data.h
            toggleLauncher()
            wait(50)
            const view = findChild(shell.launcher, "favoritesView")
            let items = []
            for (let i = 0; i <= view.pageSize; ++i)
                items.push({appId: "app" + i, name: "App " + i, iconName: "", iconSource: "", favorite: true})
            applications.favorites = items
            const tile = findChild(view, "favoriteTile-app" + view.pageSize)
            verify(tile !== null)
            const position = tile.mapToItem(view, 10, 10)
            verify(position.x >= 0 && position.x < view.width)
            verify(position.y >= 0 && position.y < view.height)
            applications.launchResult = true
            mouseClick(tile, 10, 10)
            compare(applications.lastLaunchedRow, 0)
            tryCompare(shell.launcher, "visible", false)
        } finally {
            shell.launcher.width = oldWidth
            shell.launcher.height = oldHeight
        }
    }
    function test_portraitTaskList() {
        const taskbar = findChild(shell.topBar, "taskbar")
        const oldPortrait = taskbar.portrait
        try {
            taskbar.portrait = true
            const button = findChild(taskbar, "activeAppsButton")
            verify(button.visible)
            button.clicked()
            verify(shell.tasks.visible)
        } finally { taskbar.portrait = oldPortrait }
    }
    function test_portraitFollowsScreenModel() {
        verify(!shell.topBar.portrait)
        verify(!findChild(shell.topBar, "activeAppsButton").visible)
        barScreens.targets = [{screen: null, name: "test", portrait: true, width: 420}]
        tryVerify(function() { return shell.topBar !== null && shell.topBar.portrait })
        const button = findChild(shell.topBar, "activeAppsButton")
        verify(button.visible)
        barScreens.targets = [{screen: null, name: "test", portrait: false, width: 1000}]
        tryVerify(function() { return shell.topBar !== null && !shell.topBar.portrait })
        verify(!findChild(shell.topBar, "activeAppsButton").visible)
    }
    function test_barPositionRepositionsBars() {
        verify(shell.barOnTop)
        verify(shell.topBar.positionTop)
        barScreens.repositionedBars = []
        shellSettings.barPosition = "bottom"
        tryCompare(shell, "barOnTop", false)
        tryVerify(function() { return shell.topBar !== null && !shell.topBar.positionTop })
        compare(barScreens.repositionedBars.length, 1)
        verify(barScreens.repositionedBars[0] === shell.topBar)
    }
    function test_multipleBars() {
        barScreens.configuredBars = []
        barScreens.targets = [
            {screen: null, name: "left", portrait: false, width: 1000},
            {screen: null, name: "right", portrait: true, width: 420}
        ]
        tryCompare(shell.bars, "count", 2)
        compare(barScreens.configuredBars.length, 2)
        verify(shell.topBar === shell.bars.objectAt(0))
        verify(shell.bars.objectAt(1).portrait)
    }
    function test_windowActions() {
        windows.windows = [{id: 7, title: "Terminal window", appId: "terminal.desktop", active: true, maximized: false, minimized: false, fullscreen: false}]
        shell.topBar.windowsRequested("")
        verify(shell.tasks.visible)
        const list = findChild(shell.tasks, "windowList")
        compare(list.count, 1)
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        const entry = list.itemAtIndex(0)
        compare(findChild(entry, "windowState").text, "None")
        findChild(entry, "windowMinimize").clicked()
        compare(windows.minimizedCalls.length, 1)
        compare(windows.minimizedCalls[0].id, 7)
        verify(windows.minimizedCalls[0].value)
        findChild(entry, "windowMaximize").clicked()
        compare(windows.maximizedCalls.length, 1)
        compare(windows.maximizedCalls[0].id, 7)
        verify(windows.maximizedCalls[0].value)
        findChild(entry, "windowClose").clicked()
        compare(windows.closedIds, [7])
        findChild(entry, "windowCenter").clicked()
        compare(windows.centeredIds, [7])
        verify(shell.tasks.visible)
    }
    function test_windowStateLabel_data() {
        return [
            {tag: "minimized", window: {minimized: true, maximized: false, fullscreen: false}, state: "Minimized"},
            {tag: "maximized", window: {minimized: false, maximized: true, fullscreen: false}, state: "Maximized"},
            {tag: "fullscreen", window: {minimized: false, maximized: false, fullscreen: true}, state: "Fullscreen"},
            {tag: "normal", window: {minimized: false, maximized: false, fullscreen: false}, state: "None"}
        ]
    }
    function test_windowStateLabel(data) {
        windows.windows = [{id: 7, title: "Terminal window", appId: "terminal.desktop", active: false,
            minimized: data.window.minimized, maximized: data.window.maximized, fullscreen: data.window.fullscreen}]
        shell.topBar.windowsRequested("")
        const list = findChild(shell.tasks, "windowList")
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        compare(findChild(list.itemAtIndex(0), "windowState").text, data.state)
    }
    function test_iconMenuSingle() {
        const win = {id: 7, title: "Terminal window", appId: "terminal.desktop", active: true, maximized: false, minimized: false, fullscreen: false}
        windows.windows = [win]
        windows.groups = [{key: "terminal", appId: "terminal.desktop", active: true, windows: [win]}]
        const taskbar = findChild(shell.topBar, "taskbar")
        const button = findChild(taskbar, "taskbarApp-terminal.desktop")
        verify(button !== null)
        shell.topBar.show()
        tryVerify(function() { return shell.topBar.visible })
        waitForRendering(button)
        const menu = findChild(button, "taskbarIconMenu")
        verify(menu !== null)
        mouseClick(button, button.width / 2, button.height / 2, Qt.RightButton)
        tryCompare(menu, "visible", true)
        // Offscreen pins Window popups at 0,0, so real below-icon placement
        // is a device check; here we pin the declared left-edge intent.
        compare(menu.x, 0)
        findChild(menu, "menuMinimize").triggered()
        compare(windows.minimizedCalls.length, 1)
        compare(windows.minimizedCalls[0].id, 7)
        verify(windows.minimizedCalls[0].value)
        tryCompare(menu, "visible", false)
        mouseClick(button, button.width / 2, button.height / 2, Qt.RightButton)
        tryCompare(menu, "visible", true)
        findChild(menu, "menuCenter").triggered()
        compare(windows.centeredIds, [7])
        tryCompare(menu, "visible", false)
    }
    function test_iconMenuLeftAligned() {
        const win = {id: 7, title: "Terminal window", appId: "terminal.desktop", active: true, maximized: false, minimized: false, fullscreen: false}
        windows.windows = [win]
        windows.groups = [{key: "terminal", appId: "terminal.desktop", active: true, windows: [win]}]
        const taskbar = findChild(shell.topBar, "taskbar")
        const button = findChild(taskbar, "taskbarApp-terminal.desktop")
        verify(button !== null)
        shell.topBar.show()
        tryVerify(function() { return shell.topBar.visible })
        waitForRendering(button)
        const menu = findChild(button, "taskbarIconMenu")
        verify(menu !== null)
        mouseClick(button, 10, button.height / 2, Qt.RightButton)
        tryCompare(menu, "visible", true)
        compare(menu.x, 0)
        menu.close()
        tryCompare(menu, "visible", false)
        mouseClick(button, 40, button.height / 2, Qt.RightButton)
        tryCompare(menu, "visible", true)
        compare(menu.x, 0)
        menu.close()
        tryCompare(menu, "visible", false)
    }
    function test_iconMenuDismissPolicy() {
        // Offscreen delivers no cross-window outside press to Window popups,
        // so real outside-click dismissal is a device check; here we pin the
        // close policy that drives it.
        const win = {id: 7, title: "Terminal window", appId: "terminal.desktop", active: true, maximized: false, minimized: false, fullscreen: false}
        windows.windows = [win]
        windows.groups = [{key: "terminal", appId: "terminal.desktop", active: true, windows: [win]}]
        const taskbar = findChild(shell.topBar, "taskbar")
        const button = findChild(taskbar, "taskbarApp-terminal.desktop")
        verify(button !== null)
        shell.topBar.show()
        tryVerify(function() { return shell.topBar.visible })
        waitForRendering(button)
        const menu = findChild(button, "taskbarIconMenu")
        verify(menu !== null)
        verify((menu.closePolicy & Popup.CloseOnPressOutside) !== 0)
        verify((menu.closePolicy & Popup.CloseOnEscape) !== 0)
        mouseClick(button, button.width / 2, button.height / 2, Qt.RightButton)
        tryCompare(menu, "visible", true)
        menu.close()
        tryCompare(menu, "visible", false)
        compare(windows.minimizedCalls.length, 0)
        compare(windows.closedIds.length, 0)
    }
    function test_iconMenuGroup() {
        const first = {id: 7, title: "First", appId: "terminal.desktop", active: true, maximized: false, minimized: false, fullscreen: false}
        const second = {id: 9, title: "Second", appId: "terminal.desktop", active: false, maximized: false, minimized: false, fullscreen: false}
        windows.windows = [first, second]
        windows.groups = [{key: "terminal", appId: "terminal.desktop", active: true, windows: [first, second]}]
        const taskbar = findChild(shell.topBar, "taskbar")
        const button = findChild(taskbar, "taskbarApp-terminal.desktop")
        verify(button !== null)
        shell.topBar.show()
        tryVerify(function() { return shell.topBar.visible })
        waitForRendering(button)
        const menu = findChild(button, "taskbarIconMenu")
        verify(menu !== null)
        mouseClick(button, button.width / 2, button.height / 2, Qt.RightButton)
        tryCompare(menu, "visible", true)
        compare(menu.x, 0)
        verify(!findChild(menu, "menuMinimize").visible)
        const firstSub = findChild(menu, "iconMenuSub-7")
        const secondSub = findChild(menu, "iconMenuSub-9")
        verify(firstSub !== null)
        verify(secondSub !== null)
        verify(firstSub.title.indexOf("First") >= 0)
        verify(secondSub.title.indexOf("Second") >= 0)
        findChild(secondSub, "menuMaximize-9").triggered()
        compare(windows.maximizedCalls.length, 1)
        compare(windows.maximizedCalls[0].id, 9)
        verify(windows.maximizedCalls[0].value)
        tryCompare(menu, "visible", false)
    }
    function test_orientationSwitchDismissesTaskUi() {
        barScreens.targets = [{screen: null, name: "test", portrait: true, width: 420}]
        tryVerify(function() { return shell.topBar !== null && shell.topBar.portrait })
        windows.windows = [{id: 7, title: "Terminal window", appId: "terminal.desktop", active: true, maximized: false, minimized: false, fullscreen: false}]
        shell.topBar.windowsRequested("")
        verify(shell.tasks.visible)
        barScreens.targets = [{screen: null, name: "test", portrait: false, width: 1000}]
        tryVerify(function() { return shell.topBar !== null && !shell.topBar.portrait })
        verify(!shell.tasks.visible)
    }
    function test_categorySelection() {
        shell.launcher.currentTab = 1
        toggleLauncher()
        const chips = findChild(shell.launcher, "appCategories")
        const utility = chips.children.find(function(child) { return child.objectName === "categoryChip-Utility" })
        const all = chips.children.find(function(child) { return child.objectName === "categoryChip-" })
        verify(utility !== null)
        mouseClick(utility, utility.width / 2, utility.height / 2)
        compare(applications.category, "Utility")
        verify(utility.checked)
        verify(!all.checked)
        mouseClick(all, all.width / 2, all.height / 2)
        compare(applications.category, "")
        verify(all.checked)
        verify(!utility.checked)
    }
    function test_appSectionsAndDescription() {
        shell.launcher.currentTab = 1
        toggleLauncher()
        const list = findChild(shell.launcher, "applicationsList")
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        const description = findChild(list.itemAtIndex(0), "applicationDescription")
        compare(description.text, "Run commands in a terminal")
        verify(description.visible)
        const section = findChild(list, "appSection-T")
        verify(section !== null)
        compare(section.text, "T")
    }
    function test_launcherClockIsLarge() {
        const time = findChild(shell.launcher, "launcherTime")
        const date = findChild(shell.launcher, "launcherDate")
        const clock = findChild(shell.launcher, "launcherClock")
        tryCompare(clock, "collapseProgress", 0)
        verify(time.font.pixelSize >= 64)
        verify(date.text.length > 0)
    }
    function test_allAppsClockAnimation_data() {
        return [{tag: "landscape", w: 1000, h: 700}, {tag: "portrait", w: 420, h: 900}]
    }
    function test_allAppsClockAnimation(data) {
        const oldWidth = shell.launcher.width
        const oldHeight = shell.launcher.height
        try {
            shell.launcher.width = data.w
            shell.launcher.height = data.h
            toggleLauncher()
            const clock = findChild(shell.launcher, "launcherClock")
            const time = findChild(shell.launcher, "launcherTime")
            const header = findChild(shell.launcher, "launcherHeader")
            const list = findChild(shell.launcher, "applicationsList")
            const favorites = findChild(shell.launcher, "favoritesView")
            tryCompare(clock, "collapseProgress", 0)
            const expandedHeight = header.height
            const expandedFavoritesHeight = favorites.height
            const expandedPageSize = favorites.pageSize
            shell.launcher.currentTab = 1
            wait(80)
            verify(clock.collapseProgress > 0 && clock.collapseProgress < 1)
            const intermediateListHeight = list.height
            tryCompare(clock, "collapseProgress", 1)
            compare(time.font.pixelSize, 32)
            compare(favorites.pageSize, expandedPageSize)
            verify(header.height < expandedHeight)
            verify(list.height > intermediateListHeight)
            shell.launcher.currentTab = 0
            wait(80)
            verify(clock.collapseProgress > 0 && clock.collapseProgress < 1)
            tryCompare(clock, "collapseProgress", 0)
            tryCompare(header, "height", expandedHeight)
            compare(favorites.height, expandedFavoritesHeight)
        } finally {
            shell.launcher.width = oldWidth
            shell.launcher.height = oldHeight
        }
    }
    function test_powerMenu() {
        toggleLauncher()
        const power = findChild(shell.launcher, "powerButton")
        const menu = findChild(power, "powerMenu")
        verify(!menu.visible)
        mouseClick(power, power.width / 2, power.height / 2)
        tryCompare(menu, "visible", true)
        tryCompare(menu, "opened", true)
        findChild(power, "logoutAction").triggered()
        const confirmation = findChild(shell.launcher, "sessionConfirmation")
        tryCompare(confirmation, "visible", true)
        confirmation.reject()
        verify(!confirmation.visible)
    }
    function test_blankBackgroundCloses() {
        toggleLauncher()
        const background = findChild(shell.launcher, "launcherBackground")
        mouseClick(background, 5, 5)
        tryCompare(shell.launcher, "visible", false)
        shell.launcher.currentTab = 1
        toggleLauncher()
        const list = findChild(shell.launcher, "applicationsList")
        mouseClick(list, list.width - 30, list.height - 20)
        tryCompare(shell.launcher, "visible", false)
        shell.launcher.currentTab = 0
        toggleLauncher()
        const view = findChild(shell.launcher, "favoritesView")
        mouseClick(view, view.width - 30, view.height - 20)
        tryCompare(shell.launcher, "visible", false)
    }
    function test_revealAndMatchingColors() {
        shell.toggleLauncher()
        const reveal = findChild(shell.launcher, "launcherReveal")
        const clip = findChild(shell.launcher, "launcherRevealClip")
        verify(reveal.progress < 1)
        compare(reveal.backgroundColor, shell.topBar.color)
        wait(40)
        verify(reveal.progress > 0 && reveal.progress < 1)
        verify(clip.width < shell.launcher.width && clip.height < shell.launcher.height)
        tryCompare(reveal, "progress", 1)
        compare(clip.width, shell.launcher.width)
        compare(clip.height, shell.launcher.height)
        shell.launcher.hide()
        shell.toggleLauncher()
        verify(reveal.progress < 1)
        tryCompare(reveal, "progress", 1)
    }
    function test_favoriteDrag_data() {
        return [{tag: "landscape", w: 1000, h: 700, touch: false},
                {tag: "portrait", w: 420, h: 900, touch: false},
                {tag: "touch", w: 1000, h: 700, touch: true}]
    }
    function test_favoriteDrag(data) {
        const oldWidth = shell.launcher.width
        const oldHeight = shell.launcher.height
        try {
            shell.launcher.width = data.w
            shell.launcher.height = data.h
            applications.favorites = [
                {appId: "first", name: "First", iconName: "", iconSource: "", favorite: true},
                {appId: "second", name: "Second", iconName: "", iconSource: "", favorite: true}]
            toggleLauncher()
            const view = findChild(shell.launcher, "favoritesView")
            const tile = findChild(view, "favoriteTile-first")
            const target = findChild(view, "favoriteTile-second")
            const destination = target.mapToItem(tile, target.width / 2, target.height / 2)
            const contact = data.touch ? touchEvent(tile) : null
            if (contact) contact.press(0, tile).commit()
            else mousePress(tile, tile.width / 2, tile.height / 2)
            wait(1000)
            verify(view.dragApp !== null)
            if (contact) contact.move(0, tile, destination.x, destination.y).commit()
            else mouseMove(tile, destination.x, destination.y)
            compare(applications.favorites[0].appId, "first")
            if (contact) contact.release(0, tile, destination.x, destination.y).commit()
            else mouseRelease(tile, destination.x, destination.y)
            compare(applications.favorites[0].appId, "second")
            compare(applications.lastLaunchedRow, -1)
            verify(shell.launcher.visible)
            compare(view.dragApp, null)
        } finally {
            shell.launcher.width = oldWidth
            shell.launcher.height = oldHeight
        }
    }
    function test_blankSwipeDoesNotClose() {
        toggleLauncher()
        const background = findChild(shell.launcher, "launcherBackground")
        mousePress(background, 5, 5)
        mouseMove(background, 100, 5)
        mouseRelease(background, 100, 5)
        verify(shell.launcher.visible)
    }
    function test_dragScrollsToAnotherPage() {
        toggleLauncher()
        const view = findChild(shell.launcher, "favoritesView")
        const pages = findChild(shell.launcher, "favoritePages")
        let items = []
        for (let i = 0; i <= view.pageSize; ++i)
            items.push({appId: "app" + i, name: "App " + i, iconName: "", iconSource: "", favorite: true})
        applications.favorites = items
        const tile = findChild(view, "favoriteTile-app0")
        mousePress(tile, tile.width / 2, tile.height / 2)
        wait(1000)
        verify(view.dragApp !== null)
        const edge = view.portrait ? tile.mapFromItem(view, tile.width / 2, view.height - 8)
                                   : tile.mapFromItem(view, view.width - 8, tile.height / 2)
        mouseMove(tile, edge.x, edge.y)
        tryVerify(function() { return view.portrait ? pages.contentY > 0 : pages.contentX > 0 })
        mouseRelease(tile, edge.x, edge.y)
        verify(shell.launcher.visible)
        compare(applications.lastLaunchedRow, -1)
        verify(applications.favorites[0].appId !== "app0")
    }
    function test_closingAnimationAndReversal() {
        toggleLauncher()
        const reveal = findChild(shell.launcher, "launcherReveal")
        compare(reveal.animationDuration, 200)
        shell.launcher.dismiss()
        verify(shell.launcher.visible)
        verify(reveal.closing)
        wait(60)
        verify(reveal.progress > 0 && reveal.progress < 1)
        const shrinking = reveal.progress
        shell.toggleLauncher()
        verify(shell.launcher.requestedOpen)
        verify(shell.launcher.visible)
        verify(reveal.progress > 0)
        tryVerify(function() { return reveal.progress === 1 && !reveal.animating })
        shell.launcher.dismiss()
        tryCompare(shell.launcher, "visible", false)
        compare(reveal.progress, 0)
    }
    function test_headerAndChipTabs_data() {
        return [{tag: "landscape", w: 1000, h: 700}, {tag: "portrait", w: 420, h: 900}]
    }
    function test_headerAndChipTabs(data) {
        const oldWidth = shell.launcher.width
        const oldHeight = shell.launcher.height
        try {
            shell.launcher.width = data.w
            shell.launcher.height = data.h
            toggleLauncher()
            const header = findChild(shell.launcher, "launcherHeader")
            const tabs = findChild(shell.launcher, "launcherTabs")
            const power = findChild(shell.launcher, "powerButton")
            const powerBottom = power.mapToItem(header, 0, power.height)
            const tabsTop = tabs.mapToItem(header, 0, 0)
            verify(tabsTop.y > powerBottom.y)
            verify(tabs.width < header.width)
            verify(Math.abs(tabsTop.x + tabs.width / 2 - header.width / 2) < 2)
            const first = tabs.children.find(function(child) { return child.objectName === "launcherTab-0" })
            const second = tabs.children.find(function(child) { return child.objectName === "launcherTab-1" })
            verify(first.background.color !== shell.launcher.shellBackground)
            verify(second.background.color !== shell.launcher.shellBackground)
            verify(first.background.color !== second.background.color)
            mouseClick(second, second.width / 2, second.height / 2)
            compare(shell.launcher.currentTab, 1)
            verify(second.checked)
            verify(shell.launcher.visible)
        } finally {
            shell.launcher.width = oldWidth
            shell.launcher.height = oldHeight
        }
    }
    function test_windowSelection() {
        windows.windows = [{id: 7, title: "Terminal window", appId: "terminal.desktop", active: true}]
        shell.topBar.windowsRequested("")
        verify(shell.tasks.visible)
        const list = findChild(shell.tasks, "windowList")
        compare(list.count, 1)
        tryVerify(function() { return list.itemAtIndex(0) !== null })
        list.itemAtIndex(0).clicked()
        compare(windows.activated, 7)
        verify(!shell.tasks.visible)
    }
    function test_favoritePagesChangeDirection() {
        const view = findChild(shell.launcher, "favoritePages")
        verify(view !== null)
        compare(view.flickableDirection, shell.launcher.portrait ? Flickable.VerticalFlick : Flickable.HorizontalFlick)
        applications.toggleFavorite("terminal.desktop")
        compare(applications.favorites.length, 1)
    }
    function test_clockRefreshes() {
        const clock = findChild(shell.topBar, "clock")
        verify(clock !== null)
        clock.currentTime = new Date(2000, 0, 1, 0, 0)
        tryVerify(function() { return clock.currentTime.getFullYear() > 2000 }, 2000)
        verify(clock.text.length > 0)
    }
}
