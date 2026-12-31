#!/usr/bin/python3 -I
"""Optional desktop integration for org.freedesktop.FileManager1."""
from pathlib import Path
from gi.repository import Gio, GLib

name = 'org.freedesktop.FileManager1'
binary = str(Path(__file__).with_name('foliofm'))
methods = ''.join(
    f'<method name="{method}"><arg type="as" direction="in"/>'
    '<arg type="s" direction="in"/></method>'
    for method in ('ShowFolders', 'ShowItems', 'ShowItemProperties')
)
node = Gio.DBusNodeInfo.new_for_xml(f'<node><interface name="{name}">{methods}</interface></node>')
loop = GLib.MainLoop()


def show(bus, sender, path, interface, method, params, invocation):
    uris, _ = params.unpack()
    try:
        for uri in dict.fromkeys(uris):
            if not GLib.uri_parse_scheme(uri):
                raise ValueError('Expected a URI')
            args = [binary] if method == 'ShowFolders' else [binary, '--select']
            Gio.Subprocess.new(args + [uri], Gio.SubprocessFlags.NONE)
    except (GLib.Error, ValueError) as error:
        invocation.return_dbus_error(name + '.Error', str(error))
        return
    invocation.return_value(None)


def register(bus, service):
    bus.register_object('/org/freedesktop/FileManager1', node.interfaces[0], show)


flags = Gio.BusNameOwnerFlags.REPLACE | Gio.BusNameOwnerFlags.DO_NOT_QUEUE
Gio.bus_own_name(Gio.BusType.SESSION, name, flags, register, None, lambda *_: loop.quit())
loop.run()
