#!/bin/bash
# Title: xscorch
# Description: Artillery duel: tanks, wind and far too many weapons
# Author: @lmacken
# Version: 1.0
# Category: Games

# xscorch 0.2.1, by Jacob Luna Lundberg and Justin David Smith, after the DOS
# game of 1991, on the Pager. Everything it needs is in this folder; the
# settings are kept in "settings" here.
#
# Copyright (C) 2026 Luke Macken. GNU General Public License version 2 or
# later; see COPYING, and NOTICE.txt for the game's own terms.
#
#   Left, right    turn the barrel
#   Up, down       power: a tap for a little, held for more
#   Red            fire
#   Green          choose a weapon; held, while the computers play: faster
#   Power          menu: shield, battery, drive, scores, sound, quit
#
#   In a menu: the D-pad chooses, Green takes, Red goes back.
#
# With an empty file called fpslog beside it, the game writes down once a second
# how fast it runs: fps.log.

PAYLOAD_DIR="/root/payloads/user/games/xscorch"
[ -n "$_PAYLOAD_HOME" ] && [ -f "$_PAYLOAD_HOME/xscorch" ] && PAYLOAD_DIR="$_PAYLOAD_HOME"
GAME_LOG="${TMPDIR:-/tmp}/xscorch.log"
ENGINE="$PAYLOAD_DIR/xscorch"

# service: the Pager's own program is stopped for the game; ui: see below
: "${TAKEOVER:=service}"

# The screen's light goes up to this for the game, of 16, unless the Pager's own
# setting is higher.
: "${BRIGHT:=12}"

fail() {
    LOG red "ERROR: $1"
    command -v ERROR_DIALOG >/dev/null 2>&1 && ERROR_DIALOG "xscorch: $1" >/dev/null 2>&1
    exit 1
}

cd "$PAYLOAD_DIR" || fail "$PAYLOAD_DIR not found"
[ -f "$ENGINE" ] || fail "the program xscorch not found"
chmod +x "$ENGINE"
[ -f data/weapons.def ] || fail "the game's data is not in $PAYLOAD_DIR/data"

# (no more and no longer lines than the Doom payload shows: 8 of 34)
LOG "xscorch
D-pad=Aim and power
Red=Fire  Green=Weapons
Power=Menu: shield, drive, quit
Hold Green=Faster
In menus: Green=OK  Red=Back
Press any button to start..."
WAIT_FOR_INPUT >/dev/null 2>&1

[ "$TAKEOVER" != service ] || START_SPINNER "Loading xscorch..." >/dev/null 2>&1

# >>> the screen, the buttons and the buzzer go to the game >>>
# The Pager's own program is stopped for the game and started again after it.
# Bluetooth and PineAP's scanning stop as well: they share one small processor
# with the game.
#
# TAKEOVER=ui, set ahead of these lines, is another way that firmware 1.1.2
# and later have: they hand the screen and the buttons to a payload
# (UI_TAKEOVER) and take them back (UI_RELEASE) with the Pager's program still
# running, and the web interface stays up. But its idle timers run on and see
# no buttons, the game having them: it dims the screen after dim_timeout and
# switches it off after lcd_timeout. If the Pager says no, its program is
# stopped after all.
#
# (INITD, LIGHTS: where the services' scripts and the lights are. The tests
# put stand-ins there.)
: "${INITD:=/etc/init.d}"
: "${LIGHTS:=/sys/class/leds}"

# the D-pad lights as they are now, to put back afterwards
LEDS=$(for f in "$LIGHTS"/*-led-*/brightness; do [ -f "$f" ] && echo "$f=$(cat "$f")"; done)
TOOK=

# the screen's light: as the Pager is set (now, it may be dimmed)
: "${BACKLIGHT:=/sys/class/backlight/backlight_pwm/brightness}"
LIGHT=$(uci -q get system.@pager[0].lcd_brightness 2>/dev/null || cat "$BACKLIGHT" 2>/dev/null)

# and which services run now: the others are not started after the game.
# (A script that does not know "running" shows its help and says yes.)
WERE=" "
for s in php8-fpm nginx pineapd bluetoothd; do
    "$INITD/$s" running >/dev/null 2>&1 && WERE="$WERE$s "
done
again() { case "$WERE" in *" $1 "*) "$INITD/$1" start 2>/dev/null & ;; esac; }

# However this script ends from here on, the Pager gets its screen and its
# services back, the motor is off and all lights are as they were. (bash
# acts on a signal only once the game has ended: to stop a game that
# hangs, kill the game.)
restore() {
    trap - EXIT
    trap : HUP INT TERM         # (this is not to be interrupted)
    { echo 0 > /sys/class/gpio/vibrator/value; } 2>/dev/null
    for kv in $LEDS; do { echo "${kv##*=}" > "${kv%=*}"; } 2>/dev/null; done
    [ -n "$LIGHT" ] && { echo "$LIGHT" > "$BACKLIGHT"; } 2>/dev/null
    if [ "$TOOK" = ui ]; then
        PINEAPPLE_PINEAPD_RESPAWN on >/dev/null 2>&1
        # (should the Pager's program not answer, starting it again gives
        # the screen back as well)
        UI_RELEASE >/dev/null 2>&1 || "$INITD/pineapplepager" restart 2>/dev/null
    elif [ "$TOOK" = service ]; then
        again php8-fpm
        again nginx
        "$INITD/pineapplepager" start 2>/dev/null &
        again pineapd
    fi
    again bluetoothd
    TOOK=
}
trap restore EXIT
trap 'exit 1' HUP INT TERM

"$INITD/bluetoothd" stop 2>/dev/null
if [ "${TAKEOVER:-ui}" != service ] && command -v UI_TAKEOVER >/dev/null 2>&1 && UI_TAKEOVER >/dev/null 2>&1; then
    TOOK=ui
    PINEAPPLE_PINEAPD_STOP >/dev/null 2>&1
else
    TOOK=service
    # (the web interface of firmware 1.x; later ones have these two only if
    # something has installed them)
    "$INITD/php8-fpm" stop 2>/dev/null
    "$INITD/nginx" stop 2>/dev/null
    "$INITD/pineapplepager" stop 2>/dev/null
    "$INITD/pineapd" stop 2>/dev/null
fi
sleep 0.5
[ "${LIGHT:-$BRIGHT}" -lt "$BRIGHT" ] 2>/dev/null && { echo "$BRIGHT" > "$BACKLIGHT"; } 2>/dev/null
# <<< from here on the Pager gets them back however this ends <<<

ARGS=()
[ -e fpslog ] && ARGS+=(--fpslog "$GAME_LOG.fps")
"$ENGINE" "${ARGS[@]}" >"$GAME_LOG" 2>&1
RC=$?
[ -e fpslog ] && mv "$GAME_LOG.fps" fps.log 2>/dev/null

HOW=$TOOK
restore
if [ $RC != 0 ]; then
    LOG red "xscorch stopped (exit $RC): $(tail -n 1 "$GAME_LOG")"
fi
if [ "$HOW" = service ]; then
    LOG "xscorch exited. Press any button..."
    WAIT_FOR_INPUT >/dev/null 2>&1
fi
