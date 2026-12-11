# The AppImage's launch hook: linuxdeploy's AppRun (bash, set -e) sources
# every file in AppDir/apprun-hooks before it starts AppRun.wrapped, the
# app, with $this_dir set to the AppDir. It replaces linuxdeploy-plugin-qt's
# hook, whose gtk2 theme Qt 6 does not have and which overrides a theme
# the session names.
# shellcheck shell=bash disable=SC2154 # this_dir is AppRun's

# The libraries linuxdeploy leaves out on purpose (the graphics stack's
# libOpenGL.so.0 among them) come from the system. Without one the loader
# stops with a message only a terminal shows; name the missing library and
# the package that brings it instead, in a dialog when there is no terminal.
calcu_missing=""
if command -v ldd > /dev/null 2>&1; then
    calcu_missing=$(ldd "$this_dir/AppRun.wrapped" 2> /dev/null \
        | sed -n 's/^[[:space:]]*\([^[:space:]]*\) => not found.*/\1/p' | sort -u) || true
fi
if [ -n "$calcu_missing" ]; then
    calcu_app=$(basename "$(readlink -f "$this_dir/AppRun.wrapped")")
    calcu_os=""
    if [ -r /etc/os-release ]; then
        # shellcheck disable=SC1091 # the running system's
        calcu_os=$(. /etc/os-release && echo "$ID $ID_LIKE")
    fi
    calcu_packages=""
    calcu_install=""
    for calcu_lib in $calcu_missing; do
        calcu_package=""
        case "$calcu_lib:$calcu_os" in
            libOpenGL.so.0:*debian*|libOpenGL.so.0:*ubuntu*) calcu_package=libopengl0; calcu_install="sudo apt install" ;;
            libOpenGL.so.0:*fedora*|libOpenGL.so.0:*rhel*)   calcu_package=libglvnd-opengl; calcu_install="sudo dnf install" ;;
            libOpenGL.so.0:*arch*)                           calcu_package=libglvnd; calcu_install="sudo pacman -S" ;;
            libOpenGL.so.0:*suse*)                           calcu_package=libOpenGL0; calcu_install="sudo zypper install" ;;
        esac
        if [ -n "$calcu_package" ]; then calcu_packages="$calcu_packages $calcu_package"; fi
    done
    calcu_message="$calcu_app cannot start: the system lacks $(printf '%s' "$calcu_missing" | tr '\n' ',' | sed 's/,/, /g')."
    if [ -n "$calcu_packages" ]; then
        calcu_message="$calcu_message

Install it with:
$calcu_install$calcu_packages"
    else
        calcu_message="$calcu_message

Install the system package that provides it, then start $calcu_app again."
    fi
    echo "$calcu_message" >&2
    # Started from the desktop, nobody sees stderr.
    if [ ! -t 2 ]; then
        if command -v zenity > /dev/null 2>&1; then
            zenity --error --no-markup --title="$calcu_app" --text="$calcu_message" 2> /dev/null || true
        elif command -v kdialog > /dev/null 2>&1; then
            kdialog --title "$calcu_app" --error "$calcu_message" 2> /dev/null || true
        elif command -v notify-send > /dev/null 2>&1; then
            notify-send "$calcu_app" "$calcu_message" 2> /dev/null || true
        fi
    fi
    exit 127
fi
unset calcu_missing

# Qt loads a platform theme only when QT_QPA_PLATFORMTHEME names one: gtk3
# (the desktop's palette, dark or light, and its dialogs) unless the session
# names its own (Raspberry Pi OS's PIXEL sets qt5ct, which the bundled
# qt6ct plugin answers to).
export QT_QPA_PLATFORMTHEME="${QT_QPA_PLATFORMTHEME:-gtk3}"
