# Shell Concept
## TopBar
TopBar contains LauncherButton, Taskbar and ControlPanel button
As Windows after Windows 7 or moder KDE, Taskbar manages icons per apps.

For horizontal screen, taskbar remains as normal taskbar.
For vertical screen, taskbar changes into tasklist button. If user clicks tasklist, then window list should pop up.

## Launcher
Launcher must have same background color to TopBar. So it can be seen as the extended area of TopBar.
Launcher is fullscreen by default and looks similar to **Windows 8's start menu**.
Launcher has 2 tabs, favorites and all.

Overall screen should follow this scheme.
<Launcher direction="column">
    <LauncherTopArea direction="column">
        <LauncherTopToolsArea direction="row">
            <Clock/>
            <SessionController>
                <UserIcon/>
                <LogoutButton/>
                <SuspendButton/>
                <PowerOffButton/>
            </SessionController>
        </LauncherTopToolsArea>
        <TabSelector/>
    </LauncherTopArea>
    <LauncherTabArea/>
</Launcher>

Favorite apps can be added by right click(or touching for long time) an app icon and add it to favorite.

### Favorites Tab
For favorites tab, it looks like windows 8 start menu, but all icons have same size. 
Also, as in GNOME 40, small dots on app icon notate that the application is running.

For horizontal screen, one page doesn't exceed 2/3 of its screen so that some parts of next page can be seen slightly on the right side of the screen. Even if the current page is 1st page, icons in 2nd page can be clicked.

For vertical screen, Do similar as horizontal screen, but in height. (Next page will be placed under the current page.)

### All Apps Tab
Overall structure is like below.
For all apps tab, just as in KDE's "all apps" in its start menu, All apps are sorted in alphabetic order and be shown as a list.
But, there is a search bar and app type selector.
By app type selector, users can do same things as clicking "Game" tab in KDE's start menu to find games. 
<Tab direction="column">
    <SearchBar/>
    <AppTypeSelector/>
    <AppList/>
</Tab>

## Control Panel

The control panel doubles as the notification center. Its role is almost the
same as the right-side panel of Windows 10 (Action Center).

Basic idea of the layout: a combination of GNOME's quick settings and the
Windows 10 notification center (Action Center).

- Top: quick controls (Wi-Fi, Bluetooth, auto rotate, ..., volume, brightness).
- Below them, the rest of the panel: the list of received notifications.

User's words (2026-12-20): "윈도우 10의 그 우측 패널하고 역할이 거의 비슷한 거야.",
"제어 패널의 배치가 기본적으로 GNOME과 윈 10의 알림센터를 조합한 것이 기본 아이디어".
Details: `docs/design/ControlPanel.md` D49, `docs/design/Notifications.md`.