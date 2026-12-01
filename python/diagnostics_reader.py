#!/usr/bin/env python3
"""
USART CSV logger.

Listens on a serial port and writes received lines to timestamped CSV files.

  * Everything received before the first 0xFF is discarded.
  * Each 0xFF starts a new log session: any partial line received since the
    last '\\n' is discarded, "Starting log session {timestamp}" is printed,
    and a new file log_{timestamp}.csv is created.
  * Each '\\n' appends everything received since the previous '\\n' (including
    the '\\n') to the current log file.

Timestamps have millisecond resolution (YYYYMMDD_HHMMSS_mmm) so that sessions
started within the same second get different files.

Requires: pyserial
    pip install pyserial
"""

import os
from datetime import datetime, timedelta

import serial

# ----------------------------------------------------------------------------
# Configuration
# ----------------------------------------------------------------------------
SERIAL_PORT = "COM4"   # e.g. "COM3" on Windows
BAUD_RATE = 576000

# Folder the log files are written to (created if it doesn't exist).
# Relative paths are relative to where you run the script; "~" is expanded.
#   e.g. "." / "logs" / "~/serial_logs" / r"C:\Users\me\logs"
LOG_DIR = "diagnostics"

START_BYTE = 0xFF              # starts a new log session
NEWLINE = 0x0A                 # '\n' ends a log line


class SessionLogger:
    """Splits an incoming byte stream into log sessions and lines."""

    def __init__(self, log_dir):
        self.log_dir = log_dir
        self.file = None           # current log file, None until the first 0xFF
        self.line = bytearray()    # bytes received since the last '\n'

    def _start_session(self):
        self.close()
        self.line.clear()          # drop any partial line from the old session
        now = datetime.now()
        while True:
            timestamp = now.strftime("%Y%m%d_%H%M%S_%f")[:-3]  # ms resolution
            path = os.path.join(self.log_dir, f"log_{timestamp}.csv")
            try:
                # "x" never reuses an existing file; raw bytes are written
                # exactly as received.
                self.file = open(path, "xb")
                break
            except FileExistsError:
                # Another session already used this millisecond: nudge the
                # timestamp forward so every session gets its own file.
                now += timedelta(milliseconds=1)
        print(f"Starting log session {timestamp}")

    def close(self):
        if self.file is not None:
            self.file.close()
            self.file = None

    def feed(self, data):
        """Process newly received bytes."""
        for byte in data:
            if byte == START_BYTE:
                self._start_session()
            elif self.file is None:
                continue               # no session yet: discard input
            elif byte == NEWLINE:
                self.line.append(byte)
                self.file.write(self.line)
                self.file.flush()      # keep the file current if we get killed
                self.line.clear()
            else:
                self.line.append(byte)


def main():
    log_dir = os.path.abspath(os.path.expanduser(LOG_DIR))
    os.makedirs(log_dir, exist_ok=True)

    # Raises serial.SerialException if the port can't be opened.
    ser = serial.Serial(
        port=SERIAL_PORT,
        baudrate=BAUD_RATE,
        bytesize=serial.EIGHTBITS,
        parity=serial.PARITY_NONE,
        stopbits=serial.STOPBITS_ONE,
        timeout=0.1,
    )
    logger = SessionLogger(log_dir)
    print(f"Listening on {SERIAL_PORT} at {BAUD_RATE} baud. "
          f"Logs will be written to {log_dir}")
    print("Waiting for 0xFF to start a log session...")

    try:
        while True:
            data = ser.read(ser.in_waiting or 1)
            if data:
                logger.feed(data)
    except KeyboardInterrupt:
        print("\nStopping.")
    finally:
        logger.close()
        ser.close()


if __name__ == "__main__":
    main()