import QtQuick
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
        function activate(id) { activated = id }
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
    Main { id: shell; applications: applications; windows: windows; session: session }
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
        applications.launchResult = false
        applications.lastLaunchedRow = -1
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
            tryCompare(clock, "collapseProgress", 0)
            const expandedHeight = header.height
            shell.launcher.currentTab = 1
            wait(80)
            verify(clock.collapseProgress > 0 && clock.collapseProgress < 1)
            const intermediateListHeight = list.height
            tryCompare(clock, "collapseProgress", 1)
            compare(time.font.pixelSize, 32)
            verify(header.height < expandedHeight)
            verify(list.height > intermediateListHeight)
            shell.launcher.currentTab = 0
            wait(80)
            verify(clock.collapseProgress > 0 && clock.collapseProgress < 1)
            tryCompare(clock, "collapseProgress", 0)
            tryCompare(header, "height", expandedHeight)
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
