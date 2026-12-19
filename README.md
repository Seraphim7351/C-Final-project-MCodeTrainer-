# MCodeTrainer — Two-Button Morse Code Trainer & Translator
![Physical Prototype](Prototype-real.jpg)
A Raspberry Pi Pico 2 W embedded C++ prototype that translates two-button Morse code input (`. ` and `-`) into readable English text over USB Serial, paired with synchronized multi-color LED feedback, PWM audio tones, and an adjustable speed dial. (yellow wires between +lanes are just to hold the boards together, the conection slot is loose)

---

## Purpose & Features

### Purpose
Learning Morse code or using assistive/emergency signaling devices often requires precise timing and immediate feedback. **MCodeTrainer** removes the steep single-key timing barrier by separating dots and dashes onto two dedicated tactile buttons while giving users real-time visual, audio, and serial feedback.

### Key Features
* **Two-Button Input:** Dedicated pushbuttons for **Dot (`.`)** and **Dash (`-`)** with a few ms to buffer sequence.

* **Real-Time A–Z & 0–9 Translation:** Automatically decodes buffered symbol sequences into English characters after a configurable pause and streams live status updates to a USB Serial terminal.

* **Dual-Button Gesture Controls:**
  * (Time can be adjusted to users prefrence, ms values for taps are arbitray and only dual press combos are locked)
  * **Tap Both Buttons:** Commits the active letter (if valid) and inserts a single word space.
  * **Hold Both Buttons:** Smart backspace—clears the active `.` / `-` symbol buffer first, or deletes the last decoded character/space if the buffer is empty.

* **Instant Invalid-Sequence Detection:** Validates symbol prefixes on every keypress and immediately clears impossible sequences without waiting for the pause timer.

* **Adjustable Speed Dial:** Trimmer potentiometer scales the letter-gap auto-decode timeout smoothly from **1500 ms** (beginner) down to **200 ms** (advanced) and logs speed percentage changes to the terminal.

* **Multi-Sensory Feedback (LEDs + PWM Speaker):**
  * **Red LED (`GP5`):** Flashes on Dot input; double-flashes on invalid sequences.
  * **Yellow LED (`GP10`):** Flashes on Dash input (lights together with Red during dual-button chords).
  * **Green LED (`GP15`):** Flashes when a valid character is decoded or a word space is added.
  * **8 Ω Speaker (`GP18`):** Plays distinct PWM audio tones for Dots (`700 Hz`, `90 ms`), Dashes (`700 Hz`, `220 ms`), Valid Decodes (`1050 Hz`), Spaces (`950 Hz`), Deletes (`400 Hz`), and Errors (`280 Hz` double buzz).

---

## Hardware Component List & GPIO Assignments
![Physical Prototype](Diagram.PNG)
| Component | Quantity | Pico 2 W GPIO | Physical Pin | Wiring Notes |
| :--- | :---: | :--- | :---: | :--- |
| **Raspberry Pi Pico 2 W** | 1 | — | — | Powered and programmed via Micro-USB |
| **Red LED** | 1 | `GP5` | Pin 7 | `GP5` → `220 Ω` resistor → Anode (`+`); Cathode (`-`) → `GND` |
| **Yellow LED** | 1 | `GP10` | Pin 14 | `GP10` → `220 Ω` resistor → Anode (`+`); Cathode (`-`) → `GND` |
| **Green LED** | 1 | `GP15` | Pin 20 | `GP15` → `220 Ω` resistor → Anode (`+`); Cathode (`-`) → `GND` |
| **Pushbutton 1 (Dot `.`)** | 1 | `GP16` | Pin 21 | Active-low (`gpio_pull_up`); wired between `GP16` and `GND` |
| **Pushbutton 2 (Dash `-`)** | 1 | `GP17` | Pin 22 | Active-low (`gpio_pull_up`); wired between `GP17` and `GND` |
| **Passive Speaker (`FBS50D`, 8 Ω, 0.5 W)** | 1 | `GP18` | Pin 24 | `GP18` → `330 Ω` current-limiting resistor → Speaker (`+`); Speaker (`-`) → `GND` |
| **Trimmer Potentiometer** | 1 | `GP26` (`ADC0`) | Pin 31 | Wiper → `GP26`; Outer pins → `3V3` (Pin 36) and `GND` |
| **Resistors (`220 Ω` × 3, `330 Ω` × 1)** | 4 | — | — | Current limiting for LEDs (`220 Ω`) and 8 Ω speaker (`330 Ω`) |
| **Solderless Breadboard & Jumper Wires** | 1 set | `GND` | Pin 3 / 23 / 38 | Common ground shared across left and right breadboard rails |

---

## Required Libraries & Dependencies

This project is built with the **Raspberry Pi Pico C/C++ SDK (v2.3.1)** using C++17 and requires no external third-party packages.

### Pico SDK Libraries Linked in `CMakeLists.txt`
* `pico_stdlib` — Core GPIO, sleep/timing, and USB stdio initialization
* `hardware_adc` — Analog-to-digital conversion for reading the potentiometer on `ADC0` (`GP26`)
* `hardware_pwm` — Hardware PWM frequency generation for the passive speaker on `GP18`

### Project Header Files (Included in Repository)
* `LED.h` — Digital output wrapper class for status and signal LEDs
* `button.h` — Active-low debounced pushbutton class (`25 ms` debounce window)
* `potentiometer.h` — `ADC0` analog input wrapper returning `0–4095`
* `timer.h` — Non-blocking millisecond elapsed timer class

### Obtaining Dependencies
1. Install **Visual Studio Code** with the official **Raspberry Pi Pico Project** extension (which automatically installs the Pico SDK, ARM GCC toolchain, CMake, and Ninja).
2. Clone or download this repository and open the folder in VS Code.

---

## Build, Upload, and Operating Instructions

### 1. Build the Firmware
1. Open the `MCodeTrainer` project folder in **Visual Studio Code**.
2. Open the **Raspberry Pi Pico Project** sidebar and click **Compile Project** (or run `cmake -B build && cmake --build build`).
3. Verify that `build/MCodeTrainer.uf2` is generated cleanly.

### 2. Upload to the Raspberry Pi Pico 2 W
1. Hold down the **BOOTSEL** button on the Pico 2 W while plugging it into your computer via USB, then release **BOOTSEL**.
2. Drag and drop `build/MCodeTrainer.uf2` onto the **`RP2350`** USB mass-storage drive.
3. The Pico will reboot automatically and start running `MCodeTrainer`.

### 3. Operating Instructions
1. Open a Serial Monitor (such as the VS Code **Serial Monitor** tab) set to **Serial** mode on your Pico's COM port (`115200` baud).
2. **Enter Dots & Dashes:** Press the **Dot button (`GP16`)** for `.` or the **Dash button (`GP17`)** for `-`.
3. **Decode a Letter:** Pause briefly (between `200 ms` and `1500 ms`, depending on the potentiometer dial). The Pico automatically decodes the character, flashes the **Green LED**, plays a confirmation chime, and prints the updated message.
4. **Add a Space:** Tap **both buttons simultaneously**.
5. **Delete / Backspace:** Hold **both buttons simultaneously** until the low `400 Hz` tone sounds.
6. **Adjust Speed:** Turn the **trimmer potentiometer (`GP26`)** to change the letter-gap timeout; the Serial Monitor prints the new percentage and millisecond delay whenever the dial moves.
