# Sourced by the AppImage's AppRun before Headroom starts.
# X11 (XWayland on Wayland desktops): the AppImage doesn't carry Qt's Wayland plugins
export QT_QPA_PLATFORM=xcb
# Light and dark mode from the desktop's settings portal; the AppImage doesn't
# carry Plasma's or GNOME's own Qt integration
export QT_QPA_PLATFORMTHEME=xdgdesktopportal
