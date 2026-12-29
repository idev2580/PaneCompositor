# SPDX-License-Identifier: LicenseRef-MITNC-1.0
import dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
# Claim this before advertising readiness. Otherwise shell startup can
# activate the host's portal backends, which inherit CTest's output pipes.
# This mock's main loop answers unsupported portal calls with D-Bus errors.
desktop = dbus.service.BusName("org.freedesktop.portal.Desktop", bus, do_not_queue=True)
name = dbus.service.BusName("org.pane.Settings", bus)

class MockShellSettings(dbus.service.Object):
    def __init__(self, bus):
        super().__init__(bus, "/org/pane/Settings/Shell")
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetBarPosition(self): return "top"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetBarMonitors(self): return "all"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetColorScheme(self): return "dark"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetMainColor(self): return "purple"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetWallpaperType(self): return "color"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetWallpaperPath(self): return ""
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetWallpaperColor(self): return "#1e2430"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="s")
    def GetWallpaperFit(self): return "cover"
    @dbus.service.method("org.pane.Settings.Shell", out_signature="a{sv}")
    def GetPanelTransparency(self): return dbus.Dictionary({}, signature="sv")

obj = MockShellSettings(bus)
GLib.MainLoop().run()
