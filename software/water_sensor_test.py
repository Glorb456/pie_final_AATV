# water_sensor_test.py — Arduino-style water sensor on GP10, LED shows "wet" (MicroPython, Raspberry Pi Pico)
#
# Wiring (bench test):
#   Sensor "+" (VCC) -> Pico 3V3 OUT (physical pin 36)
#   Sensor "-" (GND) -> Pico GND     (e.g. physical pin 13, right next to GP10)
#   Sensor "S" (sig) -> GP10         (physical pin 14)
#
#   Power the sensor from 3V3, NOT from VBUS/5 V. The Pico's pins are not 5 V
#   tolerant: a sensor on 5 V can push its signal above 3.3 V and damage GP10.
#
# What it does:
#   GP10 is read as a digital input with the internal pull-down on, so a dry
#   (or unplugged) sensor reads 0. When the sensor's signal goes high (water
#   across the traces), the on-board LED turns on. The reading has to hold for
#   DEBOUNCE_READS samples in a row before the LED changes, so a drip or splash
#   doesn't make it flicker. Every change is printed with a timestamp.
#
# Notes on the sensor:
#   - The common red "water level" board (S / + / -) has an analog output. A
#     digital pin calls it HIGH above about 2 V, so with a 3.3 V supply it may
#     only trigger once the traces are well wetted, not from a single drop. If
#     it needs to be more sensitive, move S to an ADC pin (GP27, pin 32 is free)
#     and compare against a threshold instead.
#   - Modules with a comparator and a "DO" pin (blue pot on the board) usually
#     pull DO LOW when wet. For those, set WET_LEVEL = 0 below.
#
# Run once without saving:   ./flash_pico.sh run water_sensor_test.py
# Stop with Ctrl-C; the LED goes off when the script stops.

from machine import Pin
import time

# ---- pins ----------------------------------------------------------------
SENSOR_PIN = 10         # GP10 (physical pin 14)

# ---- settings ------------------------------------------------------------
WET_LEVEL = 1           # pin level that means "water"; 0 for active-low DO modules
POLL_MS = 20            # time between reads
DEBOUNCE_READS = 5      # reads in a row needed to change state (5 x 20 ms = 100 ms)
HEARTBEAT_S = 5         # print the current state this often even if nothing changes

# ---- set-up --------------------------------------------------------------
pull = Pin.PULL_DOWN if WET_LEVEL == 1 else Pin.PULL_UP   # unplugged sensor reads "dry"
sensor = Pin(SENSOR_PIN, Pin.IN, pull)
try:
    led = Pin("LED", Pin.OUT, value=0)   # Pico and Pico W
except (TypeError, ValueError):
    led = Pin(25, Pin.OUT, value=0)      # very old firmware


def is_wet():
    return sensor.value() == WET_LEVEL


def stamp(t0):
    return time.ticks_diff(time.ticks_ms(), t0) / 1000


def run():
    print("Water sensor test on GP%d (wet = %d). LED on = water detected. Ctrl-C to stop."
          % (SENSOR_PIN, WET_LEVEL))
    t0 = time.ticks_ms()
    wet = is_wet()                  # start from whatever the sensor reads now
    led.value(1 if wet else 0)
    print("[%7.2f s] start: %s (GP%d = %d)"
          % (stamp(t0), "WET" if wet else "DRY", SENSOR_PIN, sensor.value()))

    count = 0                       # consecutive reads that disagree with the current state
    last_beat = time.ticks_ms()
    while True:
        if is_wet() != wet:
            count += 1
            if count >= DEBOUNCE_READS:
                wet = not wet
                count = 0
                led.value(1 if wet else 0)
                print("[%7.2f s] %s  -> LED %s"
                      % (stamp(t0), "WATER DETECTED" if wet else "dry again",
                         "ON" if wet else "OFF"))
        else:
            count = 0

        if time.ticks_diff(time.ticks_ms(), last_beat) >= HEARTBEAT_S * 1000:
            last_beat = time.ticks_ms()
            print("[%7.2f s] %s (GP%d = %d)"
                  % (stamp(t0), "WET" if wet else "dry", SENSOR_PIN, sensor.value()))

        time.sleep_ms(POLL_MS)


try:
    run()
except KeyboardInterrupt:
    print("Interrupted")
finally:
    led.value(0)
    print("LED off, test stopped")
