# Exercise Bike Firmware (ESP32-C6)

Custom PlatformIO / Arduino firmware for the `esp32-c6-devkitc-1` that drives a motorized exercise bike resistance actuator, reads potentiometer position, rotary encoder input, and reed-switch cadence, and exposes Bluetooth Low Energy (BLE) fitness services (Echelon BLE, FTMS, CPS, and CSC).

See [`docs/pinouts.md`](docs/pinouts.md) for wiring and GPIO assignments and [`platformio.ini`](platformio.ini) for build and test environments.

---

> [!CAUTION]
> **READ THIS DISCLAIMER CAREFULLY BEFORE BUILDING, WIRING, FLASHING, OR OPERATING THIS PROJECT.**
> Modifying exercise equipment and connecting custom electronics involves serious risks of electrical damage, mechanical failure, fire, and personal injury. By using any code, schematics, pinouts, or documentation in this repository, you assume all risks and full responsibility for your actions.

## Disclaimer, Warranty, and Limitation of Liability

### 1. Use at Your Own Risk
This project—including all source code, firmware, wiring tables, pinouts, specifications, and documentation—is an experimental, hobbyist DIY project provided strictly for educational and informational purposes. You are solely responsible for verifying all electrical connections, voltage levels, current limits, polarity, mechanical end-stops, and firmware behavior before applying power or riding any modified equipment.

### 2. Electrical, Mechanical, and Personal Safety Hazards
- **Electrical & Fire Risk:** Incorrect wiring, reverse polarity, short circuits, improper voltage regulation (such as applying 5V or 12V to 3.3V logic/ADC pins), or stalled/overdriven motors can permanently destroy microcontrollers, motor drivers, sensors, or power supplies and may create an overheating or fire hazard.
- **Mechanical & Riding Risk:** Software bugs, sensor faults, potentiometer wear, or unexpected BLE commands can cause the resistance motor to move unexpectedly, bind against physical stops, or abruptly change pedaling resistance while in use, which may cause mechanical damage or personal injury.
- **Manufacturer Warranty:** Opening, rewiring, or modifying a commercial exercise bike will likely void the manufacturer's warranty and may violate the manufacturer's terms of use.

### 3. Not Certified / Not for Medical or Safety-Critical Use
This hardware and firmware design has **not** been tested, certified, or approved by any regulatory, safety, or standards body (including UL, CE, FCC, or medical device authorities). Reported fitness metrics (including cadence, resistance level, and estimated power) are approximations and are not guaranteed to be accurate. Do not rely on this project for medical, diagnostic, therapeutic, or safety-critical applications.

### 4. No Affiliation & Trademarks
This is an independent, unofficial project and is **not** affiliated with, endorsed by, sponsored by, or associated with Echelon Fitness Multimedia, LLC or any other equipment or fitness-app manufacturer. All product names, logos, brands, and trademarks referenced in this repository are the property of their respective owners and are used solely for identification and interoperability purposes.

### 5. Disclaimer of Warranty
THE SOFTWARE, FIRMWARE, HARDWARE DESIGNS, PINOUTS, AND DOCUMENTATION IN THIS REPOSITORY ARE PROVIDED **"AS IS"** AND **"AS AVAILABLE"**, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, TITLE, ACCURACY, RELIABILITY, SAFETY, AND NON-INFRINGEMENT. THE AUTHOR(S) AND CONTRIBUTORS MAKE NO REPRESENTATIONS OR WARRANTIES THAT THIS PROJECT WILL MEET YOUR REQUIREMENTS, OPERATE WITHOUT INTERRUPTION OR ERROR, OR BE COMPATIBLE WITH ANY SPECIFIC HARDWARE OR THIRD-PARTY APPLICATION.

### 6. Limitation of Liability
TO THE MAXIMUM EXTENT PERMITTED BY APPLICABLE LAW, IN NO EVENT SHALL THE AUTHOR(S), CONTRIBUTORS, OR MAINTAINERS OF THIS REPOSITORY BE LIABLE FOR ANY CLAIM, DAMAGES, OR OTHER LIABILITY—WHETHER IN AN ACTION OF CONTRACT, TORT (INCLUDING NEGLIGENCE), STRICT LIABILITY, OR OTHERWISE—ARISING FROM, OUT OF, OR IN CONNECTION WITH THE USE, MODIFICATION, OR INABILITY TO USE THIS PROJECT. THIS INCLUDES, WITHOUT LIMITATION, ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, PUNITIVE, OR CONSEQUENTIAL DAMAGES, PERSONAL INJURY, PROPERTY DAMAGE, EQUIPMENT OR HARDWARE DESTRUCTION, DATA LOSS, OR LOSS OF PROFITS, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.

---

## License

Copyright (C) 2026 Eric Fossum

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)**. See the [`LICENSE`](LICENSE) file for the full license text.
