#!/usr/bin/env python3
"""
can_logger.py

Reads logged CAN frames (as printed by the STM32 master over its debug UART,
or captured from a serial terminal into a text/CSV file) and decodes them by
arbitration ID.

Expected input line format, one frame per line (adjust `parse_line` if your
capture format differs):

    0x123,2,01,00
    0x345,2,02,01
    0x201,1,07
    0x202,1,12

i.e.  <hex_id>,<dlc>,<data_byte_0>,<data_byte_1>,...  (data bytes in hex)

Usage:
    python can_logger.py capture.log
    python can_logger.py --serial /dev/ttyUSB0 --baud 115200   # live tail
"""

import argparse
import sys

CAN_ID_NAMES = {
    0x123: "LED_CMD",
    0x345: "PRINT_CMD",
    0x201: "SENSOR_DATA",
    0x202: "HEARTBEAT",
}


def parse_line(line: str):
    line = line.strip()
    if not line or line.startswith("#"):
        return None
    parts = [p.strip() for p in line.split(",")]
    if len(parts) < 2:
        return None
    try:
        can_id = int(parts[0], 16) if parts[0].lower().startswith("0x") else int(parts[0])
        dlc = int(parts[1])
        data = [int(b, 16) for b in parts[2:2 + dlc]]
    except ValueError:
        return None
    return can_id, dlc, data


def decode_frame(can_id: int, data: list) -> str:
    name = CAN_ID_NAMES.get(can_id, f"UNKNOWN(0x{can_id:X})")

    if can_id in (0x123, 0x345) and len(data) >= 2:
        fc, value = data[0], data[1]
        return f"{name}: function_code=0x{fc:02X} value={value}"

    if can_id in (0x201, 0x202) and len(data) >= 1:
        return f"{name}: counter={data[0]}"

    return f"{name}: data={['0x%02X' % b for b in data]}"


def process_stream(lines):
    counts = {}
    for raw in lines:
        parsed = parse_line(raw)
        if parsed is None:
            continue
        can_id, dlc, data = parsed
        counts[can_id] = counts.get(can_id, 0) + 1
        print(decode_frame(can_id, data))

    print("\n--- Summary ---")
    for can_id, count in sorted(counts.items()):
        name = CAN_ID_NAMES.get(can_id, f"0x{can_id:X}")
        print(f"{name}: {count} frame(s)")


def main():
    parser = argparse.ArgumentParser(description="Decode logged CAN frames by ID.")
    parser.add_argument("logfile", nargs="?", help="Path to a captured log/CSV file")
    parser.add_argument("--serial", help="Serial port to tail live (e.g. /dev/ttyUSB0)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate for --serial")
    args = parser.parse_args()

    if args.serial:
        try:
            import serial  # pyserial
        except ImportError:
            sys.exit("pyserial is required for --serial mode: pip install pyserial")

        ser = serial.Serial(args.serial, args.baud, timeout=1)
        print(f"Listening on {args.serial} @ {args.baud} baud (Ctrl+C to stop)...")
        try:
            while True:
                line = ser.readline().decode(errors="replace")
                if line:
                    process_stream([line])
        except KeyboardInterrupt:
            pass
        return

    if args.logfile:
        with open(args.logfile, "r") as f:
            process_stream(f.readlines())
    else:
        process_stream(sys.stdin.readlines())


if __name__ == "__main__":
    main()
