#!/bin/bash

bat=
for d in /sys/class/power_supply/ps-controller-battery-*; do
    [[ -e "$d" ]] && {
        bat=$d
        break
    }
done
pct=$([[ -n "$bat" ]] && cat "$bat/capacity" 2>/dev/null)
status=$([[ -n "$bat" ]] && cat "$bat/status" 2>/dev/null)

if ! [[ "$pct" =~ ^[0-9]+$ ]]; then
    printf '{"text":"\u200b","tooltip":"No controller connected","class":"disconnected"}\n'
    exit 0
fi

state=${status,,} # Charging/Discharging/Full

if [[ "$state" == "charging" ]]; then
    icon="󰂄"
elif ((pct <= 10)); then
    icon="󰁺"
elif ((pct <= 20)); then
    icon="󰁻"
elif ((pct <= 30)); then
    icon="󰁼"
elif ((pct <= 40)); then
    icon="󰁽"
elif ((pct <= 50)); then
    icon="󰁾"
elif ((pct <= 60)); then
    icon="󰁿"
elif ((pct <= 70)); then
    icon="󰂀"
elif ((pct <= 80)); then
    icon="󰂁"
elif ((pct <= 90)); then
    icon="󰂂"
else
    icon="󰁹"
fi

STATE_FILE="$HOME/.cache/dualsense-lightbar-state"
[[ -f "$STATE_FILE" ]] && lightbar=$(<"$STATE_FILE") || lightbar="unknown"

printf '{"text":" %s %s%%","tooltip":"Battery: %s%%\\nState: %s\\nLightbar: %s","class":"connected"}\n' \
    "$icon" "$pct" "$pct" "$state" "${lightbar^^}"
