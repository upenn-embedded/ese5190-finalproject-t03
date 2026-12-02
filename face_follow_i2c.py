#!/usr/bin/env python3
"""
Face following on Raspberry Pi 4 + OV5647 (Picamera2) -> ATmega328PB over I2C.

The Pi is the I2C master; the ATmega328PB must run as an I2C slave.

I2C packet written to the ATmega (7-bit address I2C_ADDR, default 0x12):
    byte 0     : command = 0x01 (set motors)
    bytes 1-2  : left  speed, signed 16-bit little-endian, -255..255
    bytes 3-4  : right speed, signed 16-bit little-endian, -255..255
(On the wire this is: [0x01, L_lo, L_hi, R_lo, R_hi])

Run:
  python3 face_follow_i2c.py            # headless
  python3 face_follow_i2c.py --show     # preview window (needs a desktop/VNC)
  python3 face_follow_i2c.py --dry-run  # no I2C, just prints commands
"""

import argparse
import os
import signal
import struct
import sys
import time

import cv2
from picamera2 import Picamera2

try:
    from smbus2 import SMBus
except ImportError:
    SMBus = None

# ----------------------------- Configuration -----------------------------
I2C_BUS = 1                        # /dev/i2c-1 (GPIO2 = SDA, GPIO3 = SCL)
I2C_ADDR = 0x12                    # ATmega slave address
CMD_MOTORS = 0x01

FRAME_W, FRAME_H = 640, 480        # camera capture size
DETECT_W, DETECT_H = 320, 240      # downscaled size used for detection

SEND_HZ = 25                       # command rate (keeps ATmega watchdog fed)
LOST_TIMEOUT = 0.5                 # s without a face -> stop motors

# Control gains (tune on the real robot)
KP_TURN = 220.0                    # PWM per unit of normalized x error (-1..1)
KP_FWD = 260.0                     # PWM per unit of normalized size error
TARGET_FACE_FRAC = 0.30            # desired face width as fraction of frame width
DEADBAND_X = 0.08
DEADBAND_SIZE = 0.10

MAX_PWM = 150                      # speed limit (max 255); start low
MIN_PWM = 60                       # minimum PWM that actually moves the motors
MAX_STEP = 20                      # max PWM change per command

# Flip these if the robot turns/drives the wrong way
INVERT_TURN = False
INVERT_FWD = False
SWAP_MOTORS = False
INVERT_LEFT = False
INVERT_RIGHT = False

SMOOTHING = 0.5                    # 0..1, higher = more smoothing of face position
# -------------------------------------------------------------------------


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def apply_min_pwm(v):
    """Small non-zero commands jump to MIN_PWM (stiction compensation)."""
    if v == 0:
        return 0
    sign = 1 if v > 0 else -1
    return sign * clamp(abs(v), MIN_PWM, MAX_PWM)


def ramp(current, target, step):
    if target > current + step:
        return current + step
    if target < current - step:
        return current - step
    return target


def load_cascade():
    name = "haarcascade_frontalface_default.xml"
    candidates = []
    if hasattr(cv2, "data"):
        candidates.append(cv2.data.haarcascades + name)
    candidates += [
        "/usr/share/opencv4/haarcascades/" + name,
        "/usr/share/opencv/haarcascades/" + name,
    ]
    for path in candidates:
        if os.path.exists(path):
            cascade = cv2.CascadeClassifier(path)
            if not cascade.empty():
                return cascade
    sys.exit("Cascade file not found. Run: sudo apt install opencv-data")


class MotorLink:
    """Sends motor commands to the ATmega over I2C."""

    def __init__(self, bus_num, addr, dry_run=False):
        self.addr = addr
        self.dry_run = dry_run
        self.bus = None
        self.fail_count = 0
        self.last_warn = 0.0

        if dry_run:
            return
        if SMBus is None:
            sys.exit("smbus2 missing: sudo apt install python3-smbus2 "
                     "(or pip install smbus2)")
        try:
            self.bus = SMBus(bus_num)
        except FileNotFoundError:
            sys.exit(f"/dev/i2c-{bus_num} not found. Enable I2C in "
                     "sudo raspi-config -> Interface Options -> I2C, then reboot.")
        # Check the ATmega answers before starting
        try:
            self._write(0, 0)
        except OSError:
            sys.exit(f"No response from I2C address 0x{addr:02X}. Check wiring, "
                     "common GND, ATmega firmware, and run: i2cdetect -y 1")

    def _write(self, left, right):
        payload = struct.pack("<hh", int(left), int(right))
        self.bus.write_i2c_block_data(self.addr, CMD_MOTORS, list(payload))

    def send(self, left, right):
        if SWAP_MOTORS:
            left, right = right, left
        if INVERT_LEFT:
            left = -left
        if INVERT_RIGHT:
            right = -right

        if self.dry_run:
            print(f"M,{int(left)},{int(right)}")
            return
        try:
            self._write(left, right)
        except OSError:
            # Don't crash on a dropped transfer; warn at most once per second
            self.fail_count += 1
            now = time.time()
            if now - self.last_warn > 1.0:
                print(f"I2C write failed ({self.fail_count} total)")
                self.last_warn = now

    def stop(self):
        for _ in range(3):
            try:
                if self.dry_run:
                    print("M,0,0")
                else:
                    self._write(0, 0)
            except OSError:
                pass
            time.sleep(0.02)
        if self.bus:
            self.bus.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--show", action="store_true", help="show preview window")
    ap.add_argument("--dry-run", action="store_true", help="do not use I2C")
    args = ap.parse_args()

    link = MotorLink(I2C_BUS, I2C_ADDR, args.dry_run)
    face_cascade = load_cascade()

    cam = Picamera2()
    config = cam.create_preview_configuration(
        main={"size": (FRAME_W, FRAME_H), "format": "RGB888"}
    )
    cam.configure(config)
    cam.start()
    time.sleep(1.0)  # let auto exposure settle

    running = True

    def handle_signal(signum, frame):
        nonlocal running
        running = False

    signal.signal(signal.SIGINT, handle_signal)
    signal.signal(signal.SIGTERM, handle_signal)

    scale = FRAME_W / DETECT_W
    period = 1.0 / SEND_HZ

    cur_left = cur_right = 0
    last_seen = 0.0
    sm_cx = sm_w = None

    print("Running. Ctrl+C to stop.")
    try:
        while running:
            t0 = time.time()

            frame = cam.capture_array()  # RGB888 in picamera2 is BGR order in memory
            gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
            small = cv2.resize(gray, (DETECT_W, DETECT_H))
            small = cv2.equalizeHist(small)

            faces = face_cascade.detectMultiScale(
                small, scaleFactor=1.15, minNeighbors=5, minSize=(30, 30)
            )

            target_left = target_right = 0

            if len(faces) > 0:
                x, y, w, h = max(faces, key=lambda f: f[2] * f[3])  # largest face
                cx = (x + w / 2) * scale
                fw = w * scale

                if sm_cx is None:
                    sm_cx, sm_w = cx, fw
                else:
                    sm_cx = SMOOTHING * sm_cx + (1 - SMOOTHING) * cx
                    sm_w = SMOOTHING * sm_w + (1 - SMOOTHING) * fw
                last_seen = t0

                err_x = (sm_cx - FRAME_W / 2) / (FRAME_W / 2)     # -1 left .. +1 right
                target_w = TARGET_FACE_FRAC * FRAME_W
                err_size = (target_w - sm_w) / target_w           # + = too far

                turn = 0.0 if abs(err_x) < DEADBAND_X else KP_TURN * err_x
                fwd = 0.0 if abs(err_size) < DEADBAND_SIZE else KP_FWD * err_size

                if INVERT_TURN:
                    turn = -turn
                if INVERT_FWD:
                    fwd = -fwd

                target_left = clamp(fwd + turn, -MAX_PWM, MAX_PWM)
                target_right = clamp(fwd - turn, -MAX_PWM, MAX_PWM)
                target_left = apply_min_pwm(round(target_left)) if abs(target_left) > 5 else 0
                target_right = apply_min_pwm(round(target_right)) if abs(target_right) > 5 else 0

                if args.show:
                    cv2.rectangle(frame,
                                  (int(x * scale), int(y * scale)),
                                  (int((x + w) * scale), int((y + h) * scale)),
                                  (0, 255, 0), 2)
            else:
                if t0 - last_seen > LOST_TIMEOUT:
                    sm_cx = sm_w = None
                    target_left = target_right = 0
                else:
                    target_left, target_right = cur_left, cur_right  # brief dropout

            cur_left = ramp(cur_left, target_left, MAX_STEP)
            cur_right = ramp(cur_right, target_right, MAX_STEP)
            link.send(cur_left, cur_right)

            if args.show:
                cv2.line(frame, (FRAME_W // 2, 0), (FRAME_W // 2, FRAME_H), (255, 0, 0), 1)
                cv2.putText(frame, f"L={cur_left} R={cur_right}", (10, 25),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 255, 255), 2)
                cv2.imshow("face_follow", frame)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break

            dt = time.time() - t0
            if dt < period:
                time.sleep(period - dt)
    finally:
        print("Stopping motors.")
        link.stop()
        cam.stop()
        if args.show:
            cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
