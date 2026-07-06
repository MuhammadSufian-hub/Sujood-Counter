# Sujood Counter

A prayer mat embedded device for Muslim worshippers. Two force sensors under the mat detect when the head touches down for sujood, an ESP32-S2 counts each contact, and four LEDs show how far through a four rakat prayer the worshipper is. After a full four rakat prayer (eight contacts) the device flashes and resets.

Read `CASE_STUDY.pdf` first for the engineering write up. The rest of this README tells you where the code and the enclosure files live.

## What it solves

The project sits in consumer religious assistance hardware. A Muslim praying namaz can lose count of how many rakats they have completed, especially in the longer prayers (zuhr, asr and isha are four rakats each with eight sajdas in total) and especially when the worshipper is tired or distracted. Losing count means the worshipper either prays an extra rakat or stops short, both of which invalidate the prayer in the strict view. Paper counters and tasbih beads need a free hand, phone apps cannot be touched during prayer. This device sits silently under the prayer mat, every sujood counts itself, four LEDs show the progress, and at the end of a four rakat prayer the device resets so the next prayer starts clean.

## Folders

| Folder | What it is |
|---|---|
| `firmware/` | The Arduino sketch for the ESP32-S2. Reads two FSRs, runs the auto calibration on boot, drives the debounce and sustained press state machine, drives the four LEDs. |
| `tests/` | Python host side simulator for the state machine. Mirrors the C state machine exactly and drives it with synthetic mV traces. Six assertions covering valid sujood, brief press, single sensor, polarity flip, two contact LED and full cycle reset. Runs without the hardware. |
| `Visuals/` | SolidWorks main assembly, main body, back cover, foam liner, assembly drawing, twelve angle render set, GLB model for the client website. |

## Stack

ESP32-S2 in Arduino core, two FSR (force sensing resistor) channels on the ADC at 11 dB attenuation and 12 bit resolution, four indicator LEDs on GPIO, polarity agnostic baseline delta detection, four sample debounce, 250 ms sustain confirmation, slow baseline drift to absorb temperature and FSR creep.

## Build sketch

Open `firmware/sujood_counter.ino` in the Arduino IDE with the ESP32 board package installed, pick the ESP32-S2 target, flash. On first boot the device calibrates for about one second, the worshipper must keep the mat unloaded during that window.

To run the host side tests do `cd tests && python test_state_machine.py`. All six tests should report ok and the script ends with `all tests passed`.
