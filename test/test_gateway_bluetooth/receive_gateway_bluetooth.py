#!/usr/bin/env python3
"""Read validated WT32 E22 gateway measurements from a Bluetooth SPP COM port."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime
import math
import socket
import sys

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None
    list_ports = None


DEFAULT_BLUETOOTH_PORT = "COM5"
TELEPLOT_ADDRESS = ("127.0.0.1", 47269)


@dataclass
class TemperatureReading:
    sequence: int
    terminal_ms: int
    temperature_c: float


@dataclass
class VibrationReading:
    sequence: int
    terminal_ms: int
    rms_g: float
    peak_g: float


def parse_uint32(text: str) -> int:
    value = int(text)
    if value < 0 or value > 0xFFFFFFFF:
        raise ValueError("integer is outside uint32 range")
    return value


def list_serial_ports() -> None:
    if list_ports is None:
        raise RuntimeError("pyserial is not installed")

    ports = sorted(list_ports.comports(), key=lambda port: port.device)
    if not ports:
        print("No serial ports found.")
        return

    for port in ports:
        print(f"{port.device}: {port.description}")


def parse_line(line: str) -> TemperatureReading | VibrationReading:
    fields = line.split(",")
    if len(fields) == 4 and fields[0] == "TEMP":
        temperature = TemperatureReading(
            sequence=parse_uint32(fields[1]),
            terminal_ms=parse_uint32(fields[2]),
            temperature_c=float(fields[3]),
        )
        if not math.isfinite(temperature.temperature_c) or not (
            -55.0 <= temperature.temperature_c <= 125.0
        ):
            raise ValueError("temperature is outside the accepted range")
        return temperature

    if len(fields) == 5 and fields[0] == "VIB":
        vibration = VibrationReading(
            sequence=parse_uint32(fields[1]),
            terminal_ms=parse_uint32(fields[2]),
            rms_g=float(fields[3]),
            peak_g=float(fields[4]),
        )
        if (
            not math.isfinite(vibration.rms_g)
            or not math.isfinite(vibration.peak_g)
            or not (0.0 <= vibration.rms_g <= 4.0)
            or not (0.0 <= vibration.peak_g <= 4.0)
        ):
            raise ValueError("vibration is outside the accepted range")
        return vibration

    raise ValueError("unexpected CSV format")


def parse_stream_line(line: str) -> TemperatureReading | VibrationReading | None:
    if line.startswith(">"):
        return None
    return parse_line(line)


def format_status(
    temperature: TemperatureReading | None,
    vibration: VibrationReading | None,
) -> str:
    timestamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    temperature_text = "TEMP --"
    vibration_text = "VIB --"

    if temperature is not None:
        temperature_text = (
            f"TEMP {temperature.temperature_c:.4f} C "
            f"(seq={temperature.sequence}, terminal_ms={temperature.terminal_ms})"
        )

    if vibration is not None:
        vibration_text = (
            f"VIB rms={vibration.rms_g:.4f} g, peak={vibration.peak_g:.4f} g "
            f"(seq={vibration.sequence}, terminal_ms={vibration.terminal_ms})"
        )

    return f"[{timestamp}] {temperature_text} | {vibration_text}"


def publish_to_teleplot(
    teleplot_socket: socket.socket,
    reading: TemperatureReading | VibrationReading,
) -> None:
    if isinstance(reading, TemperatureReading):
        messages = [f"gateway_temperature_c:{reading.temperature_c:.4f}|g"]
    else:
        messages = [
            f"gateway_vibration_rms_g:{reading.rms_g:.4f}|g",
            f"gateway_vibration_peak_g:{reading.peak_g:.4f}|g",
        ]

    for message in messages:
        teleplot_socket.sendto(message.encode("ascii"), TELEPLOT_ADDRESS)


def receive(port: str, raw: bool) -> None:
    if serial is None:
        raise RuntimeError("pyserial is not installed")

    latest_temperature: TemperatureReading | None = None
    latest_vibration: VibrationReading | None = None

    print(f"Opening Bluetooth SPP serial port {port}. Press Ctrl+C to stop.")
    print(
        "Forwarding measurements to Teleplot over UDP "
        f"{TELEPLOT_ADDRESS[0]}:{TELEPLOT_ADDRESS[1]}."
    )
    with (
        socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as teleplot_socket,
        serial.Serial(port=port, baudrate=115200, timeout=1) as connection,
    ):
        while True:
            raw_line = connection.readline()
            if not raw_line:
                continue

            line = raw_line.decode("ascii", errors="replace").strip()
            if not line:
                continue

            try:
                reading = parse_stream_line(line)
            except (ValueError, TypeError) as error:
                print(f"Ignored malformed line ({error}): {line!r}", file=sys.stderr)
                continue

            if reading is None:
                continue

            publish_to_teleplot(teleplot_socket, reading)

            if raw:
                print(f"RAW {line}")

            if isinstance(reading, TemperatureReading):
                latest_temperature = reading
            else:
                latest_vibration = reading

            print(format_status(latest_temperature, latest_vibration))


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Receive WT32 E22 temperature and vibration data over Bluetooth SPP."
    )
    parser.add_argument(
        "--port",
        default=DEFAULT_BLUETOOTH_PORT,
        help=f"Windows Bluetooth outgoing COM port (default: {DEFAULT_BLUETOOTH_PORT})",
    )
    parser.add_argument(
        "--list-ports",
        action="store_true",
        help="list available serial ports and exit",
    )
    parser.add_argument("--raw", action="store_true", help="also print each received CSV line")
    args = parser.parse_args()

    if serial is None:
        print(
            "Missing dependency: install pyserial with "
            "'python -m pip install pyserial'.",
            file=sys.stderr,
        )
        return 2

    if args.list_ports:
        list_serial_ports()
        return 0

    try:
        receive(args.port, args.raw)
    except serial.SerialException as error:
        print(f"Serial port error: {error}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nStopped.")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
