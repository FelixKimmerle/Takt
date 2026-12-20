#!/bin/sh
# System development packages for portable Linux builds inside manylinux_2_28_x86_64 (AlmaLinux 8).
# SDL3 dynamically loads X11, Wayland, libdecor, ALSA, and PulseAudio at runtime; none of them
# become hard shared-library dependencies of the resulting binaries.
set -eu

dnf install -y --enablerepo=powertools \
    unzip \
    libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXi-devel libXScrnSaver-devel \
    libXtst-devel libxkbcommon-devel wayland-devel wayland-protocols-devel mesa-libEGL-devel \
    alsa-lib-devel pulseaudio-libs-devel \
    cairo-devel pango-devel dbus-devel

# Build libdecor headers/pkgconfig so SDL3 enables dynamic Wayland window decorations (GNOME, etc.)
/opt/python/cp312-cp312/bin/python -m pip install --quiet meson ninja
curl -sSfL --retry 6 --retry-delay 20 \
    https://gitlab.freedesktop.org/libdecor/libdecor/-/archive/0.2.2/libdecor-0.2.2.tar.gz | tar xz -C /tmp
PATH="/opt/python/cp312-cp312/bin:$PATH" meson setup /tmp/libdecor-0.2.2/build /tmp/libdecor-0.2.2 \
    -Ddemo=false -Dgtk=disabled --prefix=/usr --libdir=lib64 --buildtype=release
PATH="/opt/python/cp312-cp312/bin:$PATH" ninja -C /tmp/libdecor-0.2.2/build install
pkg-config --modversion libdecor-0
