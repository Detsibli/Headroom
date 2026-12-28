# Sourced by the AppImage's AppRun before Headroom starts.
# Native Wayland where there is one, else X11 (both are bundled); a choice
# already made (QT_QPA_PLATFORM=offscreen, say) stays
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-wayland;xcb}"
# Light and dark mode from the desktop's settings portal; the AppImage doesn't
# carry Plasma's or GNOME's own Qt integration
export QT_QPA_PLATFORMTHEME=xdgdesktopportal
