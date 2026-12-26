#!/bin/bash
# gpu.sh usage|vram (AMD only)

for card in /sys/class/drm/card*/device; do
    [[ -r $card/gpu_busy_percent && -r $card/mem_info_vram_total ]] && break
    card=
done
[[ $card ]] || exit

temp_file=("$card"/hwmon/hwmon*/temp1_input)
read -r vram_total <"$card/mem_info_vram_total"

gib() { printf -v "$1" '%d.%d' $(($2 >> 30)) $((($2 & 0x3fffffff) * 10 >> 30)); }
total=""
gib total "$vram_total"

usage() {
    local busy temp sample sum=0 class=""
    read -r busy <"$card/gpu_busy_percent"
    # The driver reports the load of an instant, so average the last few
    samples+=("$busy")
    ((${#samples[@]} > 4)) && samples=("${samples[@]:1}")
    for sample in "${samples[@]}"; do ((sum += sample)); done
    read -r temp <"${temp_file[0]}"
    ((temp >= 90000)) && class=critical
    printf -v json '{"text":"%2d%%","class":"%s","tooltip":"<b>GPU</b>  %d°"}' \
        $((sum / ${#samples[@]})) "$class" $((temp / 1000))
}

vram() {
    local bytes used pct class=""
    read -r bytes <"$card/mem_info_vram_used"
    gib used "$bytes"
    pct=$((bytes * 100 / vram_total))
    ((pct >= 80)) && class=warning
    ((pct >= 95)) && class=critical
    printf -v json '{"text":"%2d%%","class":"%s","tooltip":"<b>VRAM</b>\\n%s of %s GiB"}' \
        "$pct" "$class" "$used" "$total"
}

# Waiting on an empty pipe instead of running "sleep" keeps this to one process
exec 3<> <(:)

while kill -0 "$PPID" 2>/dev/null; do
    "$1"
    [[ $json != "$last" ]] && printf '%s\n' "$json"
    last=$json
    read -r -t 2 -u 3
done
