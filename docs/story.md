# Why I Built an Open-Source Controller for My Stationary Bike

This project started with a dead resistance motor and a dead-end support call. When the magnetic resistance on my Echelon EX-5s stationary bike stopped adjusting, the manufacturer diagnosed the problem as a faulty "Bluetooth module"—the upper control board that drives the resistance actuator. Their solution? They didn't have a replacement part.

Just like that, a heavy, mechanically sound piece of fitness equipment—complete with a steel frame, flywheel, belt drive, working motor, and built-in display—was effectively written off as e-waste. Rather than haul a perfectly good bike to the landfill over a single unavailable circuit board, I decided to open it up and build a replacement myself.

## What This Means for Right to Repair

Connected fitness equipment is a poster child for why the Right to Repair matters. Companies take simple, durable mechanical machines that should last decades and tether them to proprietary circuit boards, locked-down Bluetooth protocols, and kiosk-mode tablets. When a single $1 surface-mount component fails—and the manufacturer stops stocking the board—the entire machine becomes a paperweight.

Rebuilding this controller proved two things:

* **Repairability is a design choice, not a technical impossibility.** Inside the bike's plastic shrouds, there is no magic—just a standard brushed DC worm-gear motor, a 5kΩ potentiometer, a rotary encoder knob, a magnetic reed switch for cadence, and off-the-shelf JST-XH wiring connectors.
* **True ownership means going beyond just "working again."** When you control the hardware and firmware, you aren't stuck inside a walled garden. Replacing the proprietary board didn't just bring the bike back to life; it opened the door to universal fitness standards like Bluetooth FTMS, Cycling Power, and Wi-Fi Over-The-Air updates—turning a discontinued, locked-down bike into an open smart trainer.

## The Development Journey

### 1. Playing Detective with a Multimeter
Before writing a line of code or buying parts, I needed to know what was actually broken. Bench-testing the resistance actuator with external DC power showed the brushed DC motor and worm-gearbox spun smoothly in both directions. Probing the 5kΩ position potentiometer confirmed it was healthy too—just parked near the end of its travel.

Pulling the original green PCB (`CHANG YOW SI0018-A01a`) out of its housing revealed the real culprit. The 3.3V logic regulator was working and the Bluetooth chip (a Raytac MDBT42Q) was awake, holding the H-bridge control pins at 3.3V. The problem was the dedicated step-down buck circuit (`U3`) responsible for powering the motor driver: it was outputting 0V. One tiny dead power rail had bricked the entire bike.

### 2. Non-Destructive Hardware & Moving to a Custom PCB
My main hardware goal was to build a drop-in replacement without cutting or tampering with the bike's factory wiring harness. Every plug on the original board turned out to be a standard 2.5mm-pitch JST-XH connector (2-pin, 6-pin, and 8-pin), meaning I could mate the factory harness straight into my own controller.

The core hardware stack came together on a breadboard using:
* An **ESP32-C6-DevKitC-1** for Bluetooth 5 (BLE), Wi-Fi, and analog/digital I/O
* A **TB6612FNG** dual brushed DC H-bridge motor driver (after a quick detour checking a spare stepper driver from my parts bin)
* A **12V-to-5V buck converter** to step down the bike's native power supply

Like any real hardware build, the breadboard phase taught a few practical lessons. Motor startup current caused voltage sag and ground bounce that interfered with the logic and analog readings, which led to adding bulk electrolytic and decoupling ceramic capacitors alongside PWM soft-start control. I also caught and separated an accidental solder bridge between the potentiometer and encoder lines before translating the whole breadboard into a self-contained **KiCad schematic and PCB** with custom breakout footprints.

### 3. Firmware, Protocols, and Unlocking the Screen
On the software side, I set up a PlatformIO project using the `pioarduino` core for ESP32-C6 Arduino 3.x support. I built the firmware layer by layer:
1. Averaged 12-bit ADC readings from the potentiometer to map the actuator's physical travel into 32 resistance levels with a deadband to prevent motor jitter
2. Hardware interrupts for the handlebar rotary encoder and magnetic cadence reed switch
3. Onboard `LittleFS` flash storage paired with the ESP32-C6's second USB-C port so calibration settings (`config.json`) can be read and updated live without reflashing

Once the bike responded physically to the knob, I tackled connectivity. First, I implemented the reverse-engineered Echelon BLE protocol (`0xF0`-framed packets, checksums, and custom GATT UUIDs) so the board could speak directly to the factory display. From there, the project expanded into open standards—BLE **FTMS**, **Cycling Power (CPS)**, and **Cycling Speed & Cadence (CSC)**—so the bike can talk to third-party apps and wearables like a Garmin Enduro 2, plus Wi-Fi OTA updates.

Finally, to escape the last piece of vendor lock-in, I booted the bike's kiosk-locked Android 9 tablet into Android Recovery and used wireless ADB to disable the Echelon updater and restore a standard Android launcher.

This repository exists so the next person who gets told "we don't carry that part anymore" has another option. If you bought the hardware, you should be able to fix it, understand it, and keep it running for as long as you want to ride it.