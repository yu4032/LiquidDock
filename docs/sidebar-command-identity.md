# Sidebar command bridge (Security Center :ui)

The optional Launcher 4.50 side-slide extension is independent of native sidebar glass.
Its command receiver is registered only while both the module and the side-slide setting
are enabled, a Dock service owner exists, and Android is API 34 or later. A command must
come from `com.miui.home` as reported by Android's
[BroadcastReceiver.getSentFromPackage](https://developer.android.com/reference/android/content/BroadcastReceiver#getSentFromPackage()).
An action, Intent target or package-name extra is not sender identity.

This OS4 branch has no matching Launcher-side command sender. A compatible sender must
share its framework identity, e.g. with
[BroadcastOptions.setShareIdentityEnabled](https://developer.android.com/reference/android/app/BroadcastOptions#setShareIdentityEnabled(boolean)).
If identity isn't available or the vendor endpoint isn't ready, the stock handle stays
visible; normal vendor sidebar glass doesn't require the command bridge. Disabling the
setting or destroying the service unregisters the receiver, releases its service
connection and restores the stock handle. Re-enabling creates a new registration.
