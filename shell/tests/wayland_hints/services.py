# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Private session services for the bar, based on focus/settings.py and tray.py."""
import sys

import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

SETTINGS = "org.pane.Settings.Shell"
WATCHER = "org.kde.StatusNotifierWatcher"
SNI = "org.kde.StatusNotifierItem"


class Settings(dbus.service.Object):
    @dbus.service.method(SETTINGS, out_signature="s")
    def GetBarPosition(self): return sys.argv[1]

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetBarMonitors(self): return "all"

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetColorScheme(self): return "dark"

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetMainColor(self): return "purple"

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetWallpaperType(self): return "color"

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetWallpaperPath(self): return ""

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetWallpaperColor(self): return "#1e2430"

    @dbus.service.method(SETTINGS, out_signature="s")
    def GetWallpaperFit(self): return "cover"

    @dbus.service.method(SETTINGS, out_signature="a{sv}")
    def GetPanelTransparency(self): return dbus.Dictionary({}, signature="sv")


class Item(dbus.service.Object):
    def __init__(self, bus, name, color):
        super().__init__(bus, "/" + name)
        self.name = name
        self.color = color

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        title = "Long tray title " * 20 if self.name == "Orange" else "Green"
        icon = (16, 16, dbus.ByteArray(([255] + self.color) * 256))
        return {"Status": "Active", "Title": title,
                "IconPixmap": dbus.Array([icon], signature="(iiay)")}

    @dbus.service.method(SNI, in_signature="ii")
    def Activate(self, x, y):
        print(self.name, "Activate", flush=True)

    @dbus.service.method(SNI, in_signature="ii")
    def ContextMenu(self, x, y):
        print(self.name, "ContextMenu", flush=True)


def register():
    if not bus.name_has_owner(WATCHER):
        return True
    watcher = dbus.Interface(bus.get_object(WATCHER, "/StatusNotifierWatcher"), WATCHER)
    for item in items:
        watcher.RegisterStatusNotifierItem(item.__dbus_object_path__)
    return False


DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
desktop = dbus.service.BusName("org.freedesktop.portal.Desktop", bus, do_not_queue=True)
settings = Settings(bus, "/org/pane/Settings/Shell")
items = [Item(bus, "Orange", [248, 122, 70]), Item(bus, "Green", [32, 204, 160])]
owner = dbus.service.BusName("org.pane.Settings", bus, do_not_queue=True)
GLib.timeout_add(50, register)
GLib.MainLoop().run()
