#!/usr/bin/env bash
# [AI-GENERATED: Claude Code]
# bt.sh - pair the HC-06 and keep its Bluetooth link open on macOS; watch what the board sends.
#
# One background logger holds the link and writes everything to a log file; you watch the file, so closing a terminal
# window never drops the link. Two ways to reach the module:
#   - serial port /dev/cu.*HC-06* if macOS made one (read with cat), or
#   - direct RFCOMM link with the small Swift helper tools/bt_rfcomm.swift (built on first use with swiftc), used when
#     macOS made no serial port for the module (seen 2026-12-03). In this mode the logger reconnects by itself when
#     the board resets or goes out of range.
#
#   tools/bt.sh pair      pair the HC-06 once (uses blueutil: brew install blueutil; HC-06 PIN 1234)
#   tools/bt.sh start     start the background logger
#   tools/bt.sh watch     show the live stream (Ctrl-C or close the window: the link stays up)
#   tools/bt.sh stop      stop the logger (this ends the Bluetooth link)
#   tools/bt.sh status    is it running, how it is connected, which log file
#   tools/bt.sh record ARGS   record training data: tools/recorder.py on the live link (see tools/RECORDING.md);
#                         ARGS go to recorder.py, e.g. --out data/s1.npz --subject 1 --session 0 --plan "none:30,..."
#
# Overrides: BT_PORT=/dev/cu.NAME (use that serial port), BT_ADDR=xx-xx-xx-xx-xx-xx (use that device), BT_NAME
# (default HC-06) and BT_PIN (default 1234) for pair. Logs: ~/bt_logs/bt_YYYYmmdd_HHMMSS.txt, ~/bt_logs/latest.txt
# points at the newest. Connection messages of the direct link go to ~/bt_logs/link.txt, not into the data log.
# The terminal app needs Bluetooth access (System Settings > Privacy & Security > Bluetooth) for pair and the direct
# link. Use only one program on the module at a time (not screen too).
set -u

LOG_DIR="${HOME}/bt_logs"
PID_FILE="${LOG_DIR}/logger.pid"
MODE_FILE="${LOG_DIR}/logger.mode"      # "port /dev/cu.X" or "direct xx-xx-..."
LATEST="${LOG_DIR}/latest.txt"
LINK_LOG="${LOG_DIR}/link.txt"
PAIRED_ADDR="${LOG_DIR}/paired.addr"    # address saved by `pair`
HELPER="${LOG_DIR}/bt_rfcomm"           # compiled tools/bt_rfcomm.swift
HELPER_SRC="$(cd "$(dirname "$0")" && pwd)/bt_rfcomm.swift"

# Print the HC-06 serial port (BT_PORT, else one /dev/cu.*HC-06* / *DevB* port), or fail quietly if there is none.
find_port() {
    if [ -n "${BT_PORT:-}" ]; then
        echo "${BT_PORT}"
        return 0
    fi
    local ports
    ports=$(ls /dev/cu.* 2>/dev/null | grep -iE 'hc-?0?6|devb' || true)
    [ -n "${ports}" ] && [ "$(echo "${ports}" | grep -c .)" = "1" ] && echo "${ports}"
}

# Print the device address for the direct link (BT_ADDR, else the one saved by pair), or fail.
find_addr() {
    if [ -n "${BT_ADDR:-}" ]; then
        echo "${BT_ADDR}"
    elif [ -f "${PAIRED_ADDR}" ]; then
        cat "${PAIRED_ADDR}"
    else
        return 1
    fi
}

# True if the logger recorded in PID_FILE is still running.
running() {
    [ -f "${PID_FILE}" ] && kill -0 "$(cat "${PID_FILE}")" 2>/dev/null
}

# Pick the HC-06 from blueutil JSON on stdin and print its address. Match order: BT_ADDR, exact name BT_NAME, then
# exactly one device whose address starts with an HC-05/HC-06 module prefix (00-21-13 or 98-d3; the scan often
# returns no name for these modules, only the address). Prints nothing if there is no unique match.
pick_addr() {
    python3 -c '
import json, sys
want_addr, want_name = sys.argv[1].lower().replace(":", "-"), sys.argv[2].lower()
devs = json.load(sys.stdin)
for d in devs:
    if want_addr and d["address"].lower() == want_addr:
        print(d["address"]); sys.exit()
for d in devs:
    if (d.get("name") or "").lower() == want_name:
        print(d["address"]); sys.exit()
hc = [d for d in devs if d["address"].lower().startswith(("00-21-13", "98-d3"))]
if len(hc) == 1:
    print(hc[0]["address"])
' "${BT_ADDR:-}" "${BT_NAME:-HC-06}"
}

# Pair the HC-06 with blueutil (search 10 s, pair with BT_PIN) and remember its address for start.
cmd_pair() {
    local pin="${BT_PIN:-1234}" addr
    mkdir -p "${LOG_DIR}"
    if ! command -v blueutil >/dev/null 2>&1; then
        echo "blueutil not found: brew install blueutil" >&2
        return 1
    fi
    if ! blueutil --power >/dev/null 2>&1; then
        echo "blueutil cannot reach Bluetooth: allow your terminal app in System Settings > Privacy & Security > Bluetooth" >&2
        return 1
    fi
    addr=$(blueutil --format json --paired 2>/dev/null | pick_addr)
    if [ -n "${addr}" ]; then
        echo "Already paired: ${addr}."
    else
        echo "Searching 10 s for the HC-06 (board powered, HC-06 LED blinking)..."
        addr=$(blueutil --format json --inquiry 10 2>/dev/null | pick_addr)
        if [ -z "${addr}" ]; then
            echo "HC-06 not found (or more than one candidate). Devices seen:" >&2
            blueutil --inquiry 5 2>/dev/null >&2
            echo "Pick its address: BT_ADDR=xx-xx-xx-xx-xx-xx tools/bt.sh pair" >&2
            return 1
        fi
        echo "Pairing ${addr} with PIN ${pin}..."
        if ! blueutil --pair "${addr}" "${pin}"; then
            echo "Pairing failed: is the board on, and is no other device connected to the HC-06? Try again." >&2
            return 1
        fi
    fi
    echo "${addr}" > "${PAIRED_ADDR}"
    echo "Saved ${addr}. Next: tools/bt.sh start"
}

# Build the direct-link helper if it is missing or older than its source.
build_helper() {
    if [ ! -x "${HELPER}" ] || [ "${HELPER_SRC}" -nt "${HELPER}" ]; then
        echo "Building the direct Bluetooth helper (first time only)..."
        if ! swiftc -O "${HELPER_SRC}" -o "${HELPER}"; then
            echo "Could not build ${HELPER_SRC} (needs swiftc: xcode-select --install)" >&2
            return 1
        fi
    fi
}

# Start the link in the background, appending the board's bytes to OUT; sets LINK_PID and LINK_MODE.
# Serial port if there is one, else the direct RFCOMM helper in a reconnect loop. Returns 1 if neither is possible.
start_link() {
    local out="$1" port addr
    if port=$(find_port); then
        LINK_MODE="port ${port}"
        # The Bluetooth port is virtual: its baud setting does not matter, so plain cat is enough.
        nohup cat "${port}" >> "${out}" 2>/dev/null &
    elif addr=$(find_addr); then
        build_helper || return 1
        LINK_MODE="direct ${addr}"
        : > "${LINK_LOG}"
        # Reconnect loop: the helper exits when the link drops (board reset, out of range); try again every 3 s.
        nohup bash -c 'while true; do "$1" "$2" >> "$3" 2>> "$4"; echo "$(date +%T) reconnecting" >> "$4"; sleep 3; done' \
            _ "${HELPER}" "${addr}" "${out}" "${LINK_LOG}" >/dev/null 2>&1 &
    else
        echo "No HC-06 serial port and no paired address. Run: tools/bt.sh pair" >&2
        return 1
    fi
    LINK_PID=$!
}

# Stop a link started by start_link (the cat, or the reconnect loop and its helper).
stop_link() {
    kill "$1" 2>/dev/null
    pkill -f "${HELPER}" 2>/dev/null
    return 0
}

cmd_start() {
    mkdir -p "${LOG_DIR}"
    if running; then
        echo "Already running ($(cat "${MODE_FILE}"), pid $(cat "${PID_FILE}")). Log: $(readlink "${LATEST}")"
        return 0
    fi
    local log prev mode
    prev=$(readlink "${LATEST}" 2>/dev/null || true)
    log="${LOG_DIR}/bt_$(date +%Y%m%d_%H%M%S).txt"
    : > "${log}"
    if ! start_link "${log}"; then
        rm -f "${log}"
        return 1
    fi
    mode="${LINK_MODE}"
    echo "${LINK_PID}" > "${PID_FILE}"
    echo "${mode}" > "${MODE_FILE}"
    ln -sf "${log}" "${LATEST}"
    sleep 4
    if ! running; then
        echo "The logger exited at once: is the HC-06 powered and in range, and the port free (no screen open)?" >&2
        rm -f "${PID_FILE}" "${MODE_FILE}" "${log}"   # drop the empty log and point latest.txt back
        if [ -n "${prev}" ]; then ln -sf "${prev}" "${LATEST}"; else rm -f "${LATEST}"; fi
        return 1
    fi
    echo "Logging (${mode}) -> ${log}"
    if [ "${mode%% *}" = "direct" ]; then
        echo "Link: $(tail -n 1 "${LINK_LOG}" 2>/dev/null)"
    fi
    echo "Watch it with: tools/bt.sh watch"
}

cmd_watch() {
    if ! running; then
        echo "Not running. Start it first: tools/bt.sh start" >&2
        return 1
    fi
    echo "Watching $(readlink "${LATEST}"). Ctrl-C stops watching only; the link stays up."
    tail -n 20 -F "${LATEST}"
}

cmd_stop() {
    if running; then
        stop_link "$(cat "${PID_FILE}")"
        echo "Stopped. Log kept: $(readlink "${LATEST}")"
    else
        echo "Not running."
    fi
    rm -f "${PID_FILE}" "${MODE_FILE}"
}

cmd_status() {
    if running; then
        echo "Running ($(cat "${MODE_FILE}"), pid $(cat "${PID_FILE}"))."
        echo "Log: $(readlink "${LATEST}") ($(wc -l < "${LATEST}" | tr -d ' ') lines)"
        if [ -s "${LINK_LOG}" ] && [ "$(cut -d' ' -f1 "${MODE_FILE}")" = "direct" ]; then
            echo "Link: $(tail -n 1 "${LINK_LOG}")"
        fi
    else
        echo "Not running."
    fi
}

# Record training data over the link: run tools/recorder.py on a FIFO fed by the link. Arguments after `record` go
# to recorder.py unchanged (--out, --plan / --label, --subject, --session, --samples, ...). The recorder only reads,
# so a FIFO is enough. The background logger is stopped first (only one program can hold the link).
cmd_record() {
    local rc
    REC_FIFO="${LOG_DIR}/record.fifo"   # global: the EXIT trap runs after this function has returned
    mkdir -p "${LOG_DIR}"
    if running; then
        echo "Stopping the background logger: the recorder needs the link."
        cmd_stop >/dev/null
    fi
    rm -f "${REC_FIFO}"
    mkfifo "${REC_FIFO}" || return 1
    exec 3<>"${REC_FIFO}"   # hold a writer open so the recorder never sees end-of-file when the link reconnects
    LINK_PID=""
    trap 'trap - EXIT INT TERM; [ -n "${LINK_PID}" ] && stop_link "${LINK_PID}"; exec 3>&-; rm -f "${REC_FIFO}"' EXIT INT TERM
    start_link "${REC_FIFO}" || return 1
    disown "${LINK_PID}" 2>/dev/null   # no "Terminated" job message when it is stopped at the end
    echo "Link: ${LINK_MODE}. Starting the recorder (Ctrl-C stops it; the file is saved after every window)."
    python3 "$(dirname "${HELPER_SRC}")/recorder.py" --input "${REC_FIFO}" "$@"
    rc=$?
    return "${rc}"
}

case "${1:-}" in
    pair)   cmd_pair ;;
    start)  cmd_start ;;
    watch)  cmd_watch ;;
    stop)   cmd_stop ;;
    status) cmd_status ;;
    record) shift; cmd_record "$@"; exit $? ;;
    *)
        echo "usage: tools/bt.sh pair | start | watch | stop | status | record RECORDER_ARGS..." >&2
        exit 2
        ;;
esac
# [END AI-GENERATED]
