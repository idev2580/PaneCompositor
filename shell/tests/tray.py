# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Run with dbus-run-session -- python3 tray.py /path/to/pane-shell-ui-test."""
import os
import subprocess
import sys

try:
    import dbus
    import dbus.service
    from dbus.mainloop.glib import DBusGMainLoop
    from gi.repository import GLib
except ImportError as error:
    print(error)
    sys.exit(77)

SNI = "org.kde.StatusNotifierItem"
MENU = "com.canonical.dbusmenu"
WATCHER = "org.kde.StatusNotifierWatcher"
DBusGMainLoop(set_as_default=True)
loop = GLib.MainLoop()
bus = dbus.SessionBus(private=True)
calls = []


class Item(dbus.service.Object):
    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        color = [255, 32, 204, 160] if "activate" in calls else [255, 248, 122, 70]
        return {"Status": "Active", "Title": "Tray test", "Menu": dbus.ObjectPath("/Menu"),
                "IconPixmap": dbus.Array([(16, 16, dbus.ByteArray(color * 256))], signature="(iiay)")}

    @dbus.service.signal(SNI, signature="")
    def NewIcon(self):
        pass

    @dbus.service.method(SNI, in_signature="ii", out_signature="")
    def Activate(self, x, y):
        calls.append("activate")
        self.NewIcon()

    @dbus.service.method(SNI, in_signature="ii", out_signature="")
    def SecondaryActivate(self, x, y):
        calls.append("middle")


class Menu(dbus.service.Object):
    @dbus.service.method(MENU, in_signature="i", out_signature="b")
    def AboutToShow(self, node):
        calls.append("about")
        return True

    @dbus.service.method(MENU, in_signature="iias", out_signature="u(ia{sv}av)")
    def GetLayout(self, node, depth, names):
        calls.append("layout")
        def entry(i, **props):
            return dbus.Struct((i, dbus.Dictionary(props, signature="sv"), dbus.Array([], signature="v")),
                               signature="ia{sv}av", variant_level=1)
        if node == 1:
            return 1, (1, {}, [entry(5, label="Details")])
        return 1, (0, {}, [entry(1, label="_Open", **{"children-display": "submenu"}),
                           entry(2, type="separator"),
                           entry(3, label="Unavailable", enabled=False), entry(4, label="_Quit")])

    @dbus.service.method(MENU, in_signature="isvu", out_signature="")
    def Event(self, node, event, data, time):
        calls.append((int(node), str(event)))
        loop.quit()


class ExistingWatcher(dbus.service.Object):
    @dbus.service.method(WATCHER, in_signature="s", out_signature="")
    def RegisterStatusNotifierHost(self, host):
        calls.append("host")

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="ss", out_signature="v")
    def Get(self, interface, prop):
        if interface == WATCHER and prop == "RegisteredStatusNotifierItems":
            return dbus.Array([bus.get_unique_name() + "/TestItem"], signature="s")
        raise dbus.exceptions.DBusException("Unknown property")


existing = "--existing-watcher" in sys.argv
if existing:
    owner = dbus.service.BusName(WATCHER, bus=bus)
    existing_watcher = ExistingWatcher(bus, "/StatusNotifierWatcher")
item = Item(bus, "/TestItem")
menu = Menu(bus, "/Menu")
test = subprocess.Popen([sys.argv[1], "-platform", "offscreen", "ShellInteractions::test_tray"],
                        env=dict(os.environ, QT_QUICK_BACKEND="software", PANE_TEST_TRAY="1"))


def register():
    if not bus.name_has_owner(WATCHER):
        return test.poll() is None
    watcher = dbus.Interface(bus.get_object(WATCHER, "/StatusNotifierWatcher"), WATCHER)
    watcher.RegisterStatusNotifierItem("/TestItem")
    watcher.RegisterStatusNotifierItem("/TestItem")
    return False


if not existing:
    GLib.timeout_add(50, register)
GLib.timeout_add_seconds(12, loop.quit)
loop.run()
bus.close()
result = test.wait(timeout=10)
print("existing-watcher" if existing else "default", "Qt exit", result, "calls", calls)
expected = ["host"] if existing else []
expected += ["activate", "middle"] + ["about", "layout"] * 3 + [(4, "clicked")]
if result != 0 or calls != expected:
    print("Expected calls", expected, file=sys.stderr)
    sys.exit(1)
