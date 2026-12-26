#!/bin/bash
# Focus btop if this script already opened it, otherwise start it

focused=$(hyprctl dispatch 'hl.dsp.focus({ window = "class:^(btop)$" })')
[[ $focused == ok ]] || exec kitty --class btop btop
