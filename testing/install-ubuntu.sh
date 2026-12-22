#!/bin/bash
# Installs what is needed to build and test on Ubuntu.
set -e
SUDO=$([ "$(id -u)" = 0 ] || echo sudo)
$SUDO apt-get update
$SUDO env DEBIAN_FRONTEND=noninteractive apt-get install --assume-yes \
	build-essential ca-certificates pkg-config python3-pip \
	libasound2-dev libpulse-dev libpipewire-0.3-dev libjack-dev libsndio-dev \
	libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev \
	libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev libdecor-0-dev \
	libdrm-dev libgbm-dev libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev \
	libdbus-1-dev libudev-dev libibus-1.0-dev liburing-dev \
	xauth xvfb
