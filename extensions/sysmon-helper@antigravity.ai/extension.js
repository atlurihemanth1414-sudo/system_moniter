import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import { Extension } from 'resource:///org/gnome/shell/extensions/extension.js';

const InterfaceXml = `
<node>
  <interface name="com.antigravity.SystemMonitor">
    <method name="GetActiveApp">
      <arg type="s" direction="out" name="app_name"/>
    </method>
    <property name="ActiveApp" type="s" access="read"/>
  </interface>
</node>`;

export default class SystemMonitorHelper extends Extension {
    enable() {
        this._dbusImpl = Gio.DBusExportedObject.makeProxyWrapper(InterfaceXml);
        this._activeApp = '';
        
        this._ownerId = Gio.DBus.session.own_name(
            'com.antigravity.SystemMonitor',
            Gio.BusNameOwnerFlags.NONE,
            null,
            null
        );

        this._dbusId = Gio.DBus.session.export_object(
            '/com/antigravity/SystemMonitor',
            Gio.DBusNodeInfo.new_for_xml(InterfaceXml).interfaces[0],
            (connection, sender, path, interfaceName, methodName, parameters, invocation) => {
                if (methodName === 'GetActiveApp') {
                    invocation.return_value(GLib.Variant.new('(s)', [this._activeApp]));
                }
            },
            (connection, sender, path, interfaceName, propertyName) => {
                if (propertyName === 'ActiveApp') {
                    return GLib.Variant.new_string(this._activeApp);
                }
                return null;
            }
        );

        this._focusId = global.display.connect('notify::focus-window', () => {
            this._updateFocus();
        });

        this._updateFocus();
    }

    disable() {
        if (this._ownerId) {
            Gio.DBus.session.unown_name(this._ownerId);
            this._ownerId = null;
        }
        if (this._dbusId) {
            Gio.DBus.session.unexport_object(this._dbusId);
            this._dbusId = null;
        }
        if (this._focusId) {
            global.display.disconnect(this._focusId);
            this._focusId = null;
        }
    }

    _updateFocus() {
        const win = global.display.focus_window;
        let appName = '';
        if (win) {
            // Prefer WM_CLASS (class-instance) for better consistency with the app's normalization
            appName = win.get_wm_class() || win.get_wm_class_instance() || '';
        }
        
        if (this._activeApp !== appName) {
            this._activeApp = appName;
            
            // Emit property changed signal
            Gio.DBus.session.emit_signal(
                null,
                '/com/antigravity/SystemMonitor',
                'org.freedesktop.DBus.Properties',
                'PropertiesChanged',
                GLib.Variant.new('(sa{sv}as)', [
                    'com.antigravity.SystemMonitor',
                    { 'ActiveApp': GLib.Variant.new_string(this._activeApp) },
                    []
                ])
            );
        }
    }
}
