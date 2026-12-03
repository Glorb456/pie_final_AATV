# gp13_high.py — hold GP13 high for bench testing (Raspberry Pi Pico, MicroPython)
#
# GP13 is physical pin 17 on the Pico (pin 18, right next to it, is GND).
# The on-board LED lights while GP13 is held high.
#
# Expected readings with the MOSFET board connected (black probe on Q source):
#   GP13 pad on the Pico  -> about 3.3 V, steady
#   Q gate (left leg)     -> about 3.3 V, steady
#   Q drain (middle leg)  -> under 0.1 V, and the load is on
#
# Run once without saving:   ./flash_pico.sh run gp13_high.py
# Stop with Ctrl-C; GP13 goes back low when the script stops.

from machine import Pin
import time

TEST_PIN = 13      # GPIO number (GP13, physical pin 17)

out = Pin(TEST_PIN, Pin.OUT, value=0)
try:
    led = Pin("LED", Pin.OUT, value=0)   # Pico and Pico W
except (TypeError, ValueError):
    led = Pin(25, Pin.OUT, value=0)      # very old firmware

try:
    out.value(1)
    led.value(1)
    while True:   # keep running so the pin stays high
        print("GP%d HIGH (reads back %d)" % (TEST_PIN, out.value()))
        time.sleep(2)
except KeyboardInterrupt:
    print("Interrupted")
finally:
    out.value(0)
    led.value(0)
    print("GP%d LOW" % TEST_PIN)
