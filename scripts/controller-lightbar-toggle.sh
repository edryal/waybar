#!/bin/bash
# Usage: controller-lightbar-toggle.sh on|off|toggle

STATE_FILE="$HOME/.cache/dualsense-lightbar-state"

notify() { dunstify -r 999 -u low "DualSense" "$1"; }

# The controller can't be asked for its state, so remember the last one we set
state=on
[[ -r $STATE_FILE ]] && read -r state <"$STATE_FILE"

case "$1" in
on | off) new=$1 ;;
toggle) [[ $state == on ]] && new=off || new=on ;;
*)
    notify "Usage: on | off | toggle"
    exit 1
    ;;
esac

if dualsensectl lightbar "$new"; then
    echo "$new" >"$STATE_FILE"
    notify "Lightbar ${new^^}"
else
    notify "Couldn't reach the controller"
    exit 1
fi
