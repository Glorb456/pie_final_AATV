# ADS1115 battery test (Arduino Nano)

Reads a 3S LiPo (Zeee 5200 mAh, 11.1 V) through an ADS1115 and three voltage dividers on
the balance lead, and prints each cell, the pack and a status on the serial monitor.
This is a bench test of the battery monitor idea, not the vehicle firmware.

## Wiring

| From | To |
|---|---|
| Balance tap 1 (cell 1, about 4.2 V) | 20k, then the ADS pin A0, then 10k to ground |
| Balance tap 2 (cells 1+2, about 8.4 V) | 20k, then the ADS pin A1, then 10k to ground |
| Balance tap 3 (whole pack, about 12.6 V) | 20k, then the ADS pin A2, then 10k to ground |
| Balance ground, ADS GND, Nano GND | all joined together |
| ADS SDA | Nano A4 |
| ADS SCL | Nano A5 |
| ADS VDD | Nano 5V (it must be 5 V, see below) |
| ADS ADDR | GND (address 0x48) |

A 20k over 10k divider divides by 3, so the ADS pins see about 1.4 V, 2.8 V and 4.2 V on
a full pack.

## Before you connect the battery

1. Check the balance plug with a multimeter. Measured from the ground wire, the taps should
   read about 4.2 V, 8.4 V and 12.6 V on a full pack. Wire the ADS inputs in that order.
2. With the divider built but not yet joined to the ADS, check each divider output. It must
   be under 4.3 V. Anything higher means a wrong resistor or a wrong tap.
3. The ADS1115 must be powered from 5 V. An input must never go above VDD + 0.3 V, so a
   3.3 V supply would be damaged by the 4.2 V on A2.
4. Join all grounds before you connect the battery.

The dividers draw about 0.4 mA from the pack all the time (30k across 12.6 V), so unplug the
balance lead when you store the battery.

## Run it

```bash
cd ~/Documents/Courses/PIE/AATV/test_scripts/ads1115_battery_test
~/.platformio/penv/bin/pio run -t upload
~/.platformio/penv/bin/pio device monitor
```

If the upload fails with "programmer is not responding" or "not in sync", your Nano has the
old bootloader. Use the other board:

```bash
~/.platformio/penv/bin/pio run -e nano_old -t upload
```

Close the serial monitor before you upload again. Set `CSV_OUTPUT` to 1 in `src/main.cpp`
to print CSV lines for a spreadsheet.

## What you should see

For a full pack (12.6 V) the ADS pins should read about this:

| Channel | Pin voltage | Raw count |
|---|---|---|
| A0 | 1.400 V | about 7467 |
| A1 | 2.800 V | about 14933 |
| A2 | 4.200 V | about 22400 |

The range is +-6.144 V, which is 0.1875 mV per count. The cells are found by subtracting
the taps, so cell 2 is the A1 tap minus the A0 tap, and cell 3 is the A2 tap minus the A1 tap.

## Calibrate

Resistors are not exact, and cells 2 and 3 come from subtraction, so small errors add up. For
each tap, measure with the multimeter, divide the multimeter reading by the tap voltage the
program prints, and put the three results in `CAL` in `src/main.cpp`, then upload again.

## Status messages

| Status | Meaning |
|---|---|
| OK | All cells look sensible and the pack is above 10.8 V |
| LOW: warn | Pack under 10.8 V |
| STOP: battery too low | Pack under 10.2 V, or any cell under 3.3 V |
| CELLS OUT OF RANGE | A cell reads under 2.0 V or over 4.4 V. Check the A0, A1, A2 order and the plug |
| NEGATIVE | An input reads below zero. Check the ground connection |
| OVERRANGE | An input is at the top of the range. Check the divider and the 5 V supply |

The limits are the same as in `CLAUDE.md`. Note that the vehicle design there uses different
dividers (100k/200k, 200k/100k, 100k/30k) on a Pico at 3.3 V. This test uses 20k/10k on a 5 V
Nano, so the scale factors are different.
