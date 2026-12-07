#!/usr/bin/env python3
"""
Face following on Raspberry Pi 4 + OV5647 (Picamera2) -> ATmega328PB over UART,
with automatic Mode 3 Sleep / Wakeup via GPIO!

Wiring (ATmega pins stay 100% IDENTICAL to before — only move wires on the Pi header!):
  - Pi Physical Pin 8  (GPIO14 / UART TXD) --> ATmega A4 (PC4, UART RX)
  - Pi Physical Pin 11 (GPIO17, Wakeup In) <-- ATmega A5 (PC5, active-LOW open-drain)
  - Pi Physical Pin 6  (GND)               <-> ATmega GND

One-time setup on Raspberry Pi:
  sudo raspi-config nonint do_serial_cons 1   # disable Linux login shell on UART
  sudo raspi-config nonint do_serial_hw 0     # enable /dev/serial0 hardware UART
  sudo apt install -y python3-serial python3-gpiozero
  sudo reboot

UART Frame (9600 baud, 8N1, 6 bytes @ 25 Hz):
  [0xAA, 0x55, dir_bits, left_mag, right_mag, checksum]
    dir_bits : bit0 = 1 if left < 0, bit1 = 1 if right < 0
    left_mag : 0..255
    right_mag: 0..255
    checksum : (dir_bits ^ left_mag ^ right_mag ^ 0x5A) & 0xFF

Run:
  python3 face_follow_uart.py                  # auto sleep/wake via A5 -> GPIO17
  python3 face_follow_uart.py --always-active  # run immediately without wakeup wire
  python3 face_follow_uart.py --show           # preview window
"""

import argparse
import os
import signal
import sys
import time

import cv2
from picamera2 import Picamera2

try:
    import serial
except ImportError:
    serial = None

# ----------------------------- Configuration -----------------------------
SERIAL_PORT = "/dev/serial0"       # Pi hardware UART TXD on Physical Pin 8 (GPIO14)
BAUD_RATE = 9600                   # Matches ATmega Timer2/USART1 9600 8N1
DEFAULT_WAKE_GPIO = 17             # Physical Pin 11 (BCM GPIO17) <- ATmega A5 (PC5)

SYNC_1 = 0xAA
SYNC_2 = 0x55

FRAME_W, FRAME_H = 640, 480
DETECT_W, DETECT_H = 320, 240

SEND_HZ = 25
LOST_TIMEOUT = 0.5
WAKE_WAIT_SEC = 0.20

KP_TURN = 220.0
KP_FWD = 260.0
TARGET_FACE_FRAC = 0.30
DEADBAND_X = 0.08
DEADBAND_SIZE = 0.10

MAX_PWM = 150
MIN_PWM = 60
MAX_STEP = 20

INVERT_TURN = False
INVERT_FWD = False
SWAP_MOTORS = False
INVERT_LEFT = False
INVERT_RIGHT = False

SMOOTHING = 0.5
# -------------------------------------------------------------------------


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def apply_min_pwm(v):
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


class WakePin:
    """Listens to ATmega A5 (PC5) open-drain wakeup (LOW = Mode 3 active, HIGH = Sleep)."""

    def __init__(self, gpio_num, disabled=False):
        self.pin = None
        if disabled or gpio_num is None:
            return
        try:
            from gpiozero import Button
            self.pin = Button(gpio_num, pull_up=True)
        except Exception as exc:
            sys.exit(f"Failed to configure wake GPIO {gpio_num}: {exc}")

    def is_awake(self):
        return True if self.pin is None else self.pin.is_pressed

    def wait_until_awake(self, timeout_s=0.20):
        if self.pin is not None:
            self.pin.wait_for_press(timeout=timeout_s)
        else:
            time.sleep(timeout_s)


class MotorUartLink:
    """Streams 6-byte checksummed motor frames to ATmega over UART."""

    def __init__(self, port, baud, dry_run=False):
        self.dry_run = dry_run
        self.ser = None
        if dry_run:
            return
        if serial is None:
            sys.exit("pyserial missing: sudo apt install -y python3-serial")
        try:
            self.ser = serial.Serial(port=port, baudrate=baud, timeout=0.05, write_timeout=0.05)
        except Exception as exc:
            sys.exit(f"Cannot open {port}: {exc}\n"
                     "Enable UART via: sudo raspi-config nonint do_serial_cons 1 && "
                     "sudo raspi-config nonint do_serial_hw 0 && sudo reboot")

    def _pack_frame(self, left, right):
        l_val = clamp(int(left), -255, 255)
        r_val = clamp(int(right), -255, 255)
        dir_bits = (0x01 if l_val < 0 else 0x00) | (0x02 if r_val < 0 else 0x00)
        l_mag = abs(l_val) & 0xFF
        r_mag = abs(r_val) & 0xFF
        chk = (dir_bits ^ l_mag ^ r_mag ^ 0x5A) & 0xFF
        return bytes([SYNC_1, SYNC_2, dir_bits, l_mag, r_mag, chk])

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
            self.ser.write(self._pack_frame(left, right))
        except Exception as exc:
            print(f"UART write warning: {exc}")

    def send_stop_burst(self):
        for _ in range(3):
            self.send(0, 0)
            time.sleep(0.02)

    def close(self):
        self.send_stop_burst()
        if self.ser and self.ser.is_open:
            self.ser.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default=SERIAL_PORT, help="UART device (default /dev/serial0)")
    ap.add_argument("--wake-gpio", type=int, default=DEFAULT_WAKE_GPIO,
                    help="BCM GPIO wired to ATmega A5 wakeup (default GPIO17 / Pin 11)")
    ap.add_argument("--always-active", action="store_true",
                    help="run immediately without waiting for A5 wakeup signal")
    ap.add_argument("--show", action="store_true", help="show preview window")
    ap.add_argument("--dry-run", action="store_true", help="print commands without UART")
    args = ap.parse_args()

    link = MotorUartLink(args.port, BAUD_RATE, args.dry_run)
    wake_pin = WakePin(args.wake_gpio, disabled=(args.always_active or args.dry_run))
    face_cascade = load_cascade()

    cam = Picamera2()
    config = cam.create_preview_configuration(
        main={"size": (FRAME_W, FRAME_H), "format": "RGB888"}
    )
    cam.configure(config)
    cam_started = False

    running = True

    def handle_signal(signum, frame):
        nonlocal running
        running = False

    signal.signal(signal.SIGINT, handle_signal)
    signal.signal(signal.SIGTERM, handle_signal)

    scale = FRAME_W / DETECT_W
    period = 1.0 / SEND_HZ

    print(f"Pikachu UART Mode 3 Daemon ready on {args.port} @ {BAUD_RATE} baud.")

    try:
        while running:
            # -------------------- SLEEP STATE (Modes 1 & 2) --------------------
            if not wake_pin.is_awake():
                if cam_started:
                    print("Mode 3 exited -> stopping motors & putting camera to sleep.")
                    link.send_stop_burst()
                    cam.stop()
                    cam_started = False
                    if args.show:
                        cv2.destroyAllWindows()

                wake_pin.wait_until_awake(timeout_s=WAKE_WAIT_SEC)
                continue

            # -------------------- WAKEUP TRANSITION (Mode 3) --------------------
            if not cam_started:
                print("Mode 3 active! Waking up camera & starting UART face chase...")
                cam.start()
                cam_started = True
                for _ in range(6):
                    if not running:
                        break
                    link.send(0, 0)
                    time.sleep(0.05)

                cur_left = cur_right = 0
                last_seen = 0.0
                sm_cx = sm_w = None

            # -------------------- ACTIVE FACE-FOLLOWING LOOP --------------------
            t0 = time.time()

            frame = cam.capture_array()
            gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
            small = cv2.resize(gray, (DETECT_W, DETECT_H))
            small = cv2.equalizeHist(small)

            faces = face_cascade.detectMultiScale(
                small, scaleFactor=1.15, minNeighbors=5, minSize=(30, 30)
            )

            target_left = target_right = 0

            if len(faces) > 0:
                x, y, w, h = max(faces, key=lambda f: f[2] * f[3])
                cx = (x + w / 2) * scale
                fw = w * scale

                if sm_cx is None:
                    sm_cx, sm_w = cx, fw
                else:
                    sm_cx = SMOOTHING * sm_cx + (1 - SMOOTHING) * cx
                    sm_w = SMOOTHING * sm_w + (1 - SMOOTHING) * fw
                last_seen = t0

                err_x = (sm_cx - FRAME_W / 2) / (FRAME_W / 2)
                target_w = TARGET_FACE_FRAC * FRAME_W
                err_size = (target_w - sm_w) / target_w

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
                    target_left, target_right = cur_left, cur_right

            cur_left = ramp(cur_left, target_left, MAX_STEP)
            cur_right = ramp(cur_right, target_right, MAX_STEP)
            link.send(cur_left, cur_right)

            if args.show:
                cv2.line(frame, (FRAME_W // 2, 0), (FRAME_W // 2, FRAME_H), (255, 0, 0), 1)
                cv2.putText(frame, f"L={cur_left} R={cur_right}", (10, 25),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 255, 255), 2)
                cv2.imshow("face_follow_uart", frame)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break

            dt = time.time() - t0
            if dt < period:
                time.sleep(period - dt)
    finally:
        print("Shutting down UART link.")
        link.close()
        if cam_started:
            cam.stop()
        cam.close()
        if args.show:
            cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
