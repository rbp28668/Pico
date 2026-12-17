"""Serial monitor for the RP2350-Matrix demo (or any Pico using USB serial).

Tries each serial port in turn until one opens, then prints everything the
board sends, with a timestamp on each line. If the board is unplugged or
resets, it goes back to trying ports and reconnects automatically. Press
Ctrl+C to stop.

Ports from Raspberry Pi devices (USB vendor ID 2E8A) are tried first.

Usage:
    python serial_monitor.py                  try every port
    python serial_monitor.py --port COM5      try only COM5 (repeatedly)
    python serial_monitor.py --log out.txt    also append output to a file
    python serial_monitor.py --list           list the ports and exit

Needs pyserial (BSD licence):  pip install pyserial
"""

import argparse
import sys
import time
from datetime import datetime

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    sys.exit("pyserial is not installed. Install it with:  pip install pyserial")

RASPBERRY_PI_VID = 0x2E8A
RETRY_SECONDS = 0.5


def candidate_ports(only_port):
    """Ports to try, Raspberry Pi devices first. Duplicates are removed."""
    ports = list(serial.tools.list_ports.comports())
    if only_port:
        ports = [p for p in ports if p.device.upper() == only_port.upper()]
        if not ports:
            # Not currently listed (for example while the board resets); try it anyway.
            return [(only_port, "not currently listed")]
    ports.sort(key=lambda p: (p.vid != RASPBERRY_PI_VID, p.device))
    seen = set()
    result = []
    for p in ports:
        if p.device not in seen:
            seen.add(p.device)
            result.append((p.device, f"{p.description} [{p.hwid}]"))
    return result


def list_ports():
    ports = list(serial.tools.list_ports.comports())
    if not ports:
        print("No serial ports found.")
    for p in ports:
        pico = "  <- Raspberry Pi device" if p.vid == RASPBERRY_PI_VID else ""
        print(f"{p.device}: {p.description} [{p.hwid}]{pico}")


def open_first(only_port):
    """Loops over the ports until one opens. Returns (serial, name)."""
    waiting_shown = False
    while True:
        tried = []
        for device, description in candidate_ports(only_port):
            try:
                # USB serial ignores the baud rate. The Pico only sends output
                # while DTR is set, which marks the port as open.
                port = serial.Serial(device, 115200, timeout=0.5)
                port.dtr = True
                return port, f"{device} ({description})"
            except (serial.SerialException, OSError) as error:
                tried.append(f"{device}: {error}")
        if not waiting_shown:
            print("Waiting for a serial port to open...", flush=True)
            for line in tried:
                print(f"  {line}", flush=True)
            waiting_shown = True
        time.sleep(RETRY_SECONDS)


def stamp():
    return datetime.now().strftime("%H:%M:%S.%f")[:-3]


def monitor(only_port, log_path):
    log = open(log_path, "a", encoding="utf-8") if log_path else None

    def emit(text):
        print(text, flush=True)
        if log:
            log.write(text + "\n")
            log.flush()

    try:
        while True:
            port, name = open_first(only_port)
            emit(f"--- {stamp()} connected to {name}")
            partial = b""
            try:
                while True:
                    data = port.read(port.in_waiting or 1)
                    if not data:
                        continue
                    partial += data
                    *lines, partial = partial.split(b"\n")
                    for line in lines:
                        text = line.rstrip(b"\r").decode("utf-8", errors="replace")
                        emit(f"{stamp()}  {text}")
            except (serial.SerialException, OSError) as error:
                emit(f"--- {stamp()} disconnected ({error}); reconnecting")
            finally:
                try:
                    port.close()
                except Exception:
                    pass
            time.sleep(RETRY_SECONDS)
    except KeyboardInterrupt:
        emit(f"--- {stamp()} stopped")
    finally:
        if log:
            log.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", help="only try this port, for example COM5")
    parser.add_argument("--log", help="also append output to this file")
    parser.add_argument("--list", action="store_true", help="list serial ports and exit")
    args = parser.parse_args()
    if args.list:
        list_ports()
    else:
        monitor(args.port, args.log)


if __name__ == "__main__":
    main()
