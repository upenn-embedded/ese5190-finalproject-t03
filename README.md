# Final Project

Team Number:**3**

**Team Name: Power Rangers**

| Team Member Name        | Email Address                 |
| ----------------------- | ----------------------------- |
| Charu Shah              | charu26@engineering.upenn.edu |
| Prabhmeet Singh Chilana | prabhm@engineering.upenn.edu  |
| Sujal Makwana           | sujalm@engineering.upenn.edu  |

**GitHub Repository URL:[https://github.com/upenn-embedded/power_rangers.git](https://github.com/upenn-embedded/ese5190-finalproject-t03.git)**

**GitHub Pages Website URL:[https://upenn-embedded.github.io/ese5190-finalproject-t03/](https://upenn-embedded.github.io/ese5190-finalproject-t03/)**

## Final Project Proposal

# Project Proposal

## 1. Abstract

The Pikachu Battlebot is an interactive, multi-mode autonomous bot. Powered by an ATmega328PB microcontroller running bare-metal C, the robot features four analog IR sensors for proximity and obstacle detection, touch-reactive tail haptics, cheek LEDs, PCM digital audio playback, and a punching solenoid. The device operates across three distinct modes: an interactive excitation mode, an autonomous obstacle avoiding navigation mode, and a face tracking mode offloaded to a Raspberry Pi that controls the motors on the bot and follows the face.

## 2. Motivation

**Problem:** Standard toy robotics often lack real-time reactivity, multi-modal sensor fusion, and seamless transitions between interactive play state machines and autonomous navigation algorithms.

**Why Interesting:** Integrating real-time motor control, analog signal processing, external interrupts, I2C digital-to-analog conversion, and offloaded high-level computer vision creates a complete embedded systems design challenge.

**Intended Purpose:** To develop an engaging, physical robotic toy platform that demonstrates clean bare-metal firmware design, noise-isolated power regulation, and multi-subsystem hardware integration.

## 3. System Block Diagram & Power Architecture

<img width="1242" height="1122" alt="block" src="block.jpeg" />

The robot cycles through three distinct operating modes via a debounced push-button (`PB4` / `D12` or onboard `SW0` / `PB7`):

| Mode             | Name                                                   | Status Byte (`0x12`) | Active Subsystems                                                                                                                                                                                                                                                                                                                                    | Inactive Subsystems                                                                                  |
| :--------------- | :----------------------------------------------------- | :--------------------: | :--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :--------------------------------------------------------------------------------------------------- |
| **Mode 1** | **Stationary Interactive** *(Startup Default)* |        `0x01`        | • Front IR proximity trigger (`PC2`)• $2\times$ 16 kHz Pikachu PCM audio (`PD1`) w/ $1\text{ s}$ gap• $2\text{ Hz}$ (50% duty) cheek/eye LED blink for $5\text{ s}$ (`PD6`, `PB3`)• $100\text{ ms}$ punch solenoid pulse (`PD7`) after 2nd sound• Capacitive tail touch (`PC0`) $\rightarrow$ Vibration motor (`PB0`) | • Drive motors stopped• Raspberry Pi sleeps (camera OFF, ~0% CPU)                                  |
| **Mode 2** | **Obstacle Avoidance**                           |        `0x02`        | • 4x digital LM393 IR sensors (`PC1`–`PC3`, `PD0`)• TB6612FNG dual DC motor PWM (`PB1`, `PB2`)• Short-braking, reverse-on-clear-back, $90^\circ$/$180^\circ$ differential pivots                                                                                                                                                   | • Audio, Cheek LEDs, Capacitive Touch, Vibration Motor, Solenoid• Raspberry Pi sleeps (camera OFF) |
| **Mode 3** | **Raspberry Pi I2C Face Following**              |        `0x03`        | • Wakes Raspberry Pi (`0x03` I2C status + optional open-drain `PE0`)• Pi streams 5-byte motor packets at $25\text{ Hz}$ over I2C (`0x12`)• Soft-start slew ramping ($+3$/$-12$ PWM per $10\text{ ms}$, max $\pm 150$)• $300\text{ ms}$ hardware safety watchdog stop                                                           | • Audio, Cheek LEDs, Capacitive Touch, Vibration Motor, Solenoid, 4x IR sensors                     |

| ATmega328PB Port       | Arduino / Board Pin | Peripheral / Timer        | Connected Component              | Notes & Electrical Interface                                                               |
| :--------------------- | :------------------ | :------------------------ | :------------------------------- | :----------------------------------------------------------------------------------------- |
| `PD0`                | `D0`              | GPIO Input                | Back IR Sensor `OUT`           | Moved from `A4` to keep `PC4` free for I2C `SDA0`                                    |
| `PD1`                | `D1`              | `OC4A` (Timer4 PWM)     | PAM8302 Audio `A+`             | $62.5\text{ kHz}$ Fast PWM via passive RC low-pass filter (`A-` to `GND`)            |
| `PD2`                | `D2`              | GPIO Output               | TB6612FNG `AIN1`               | Left motor direction 1                                                                     |
| `PD3`                | `D3`              | GPIO Output               | TB6612FNG `AIN2`               | Left motor direction 2                                                                     |
| `PD4`                | `D4`              | GPIO Output               | TB6612FNG `BIN1`               | Right motor direction 1                                                                    |
| `PD5`                | `D5`              | GPIO Output               | TB6612FNG `BIN2`               | Right motor direction 2                                                                    |
| `PD6`                | `D6`              | GPIO Output               | Cheek / Eye LED 1                | Current-limited anode (`+`) to `GND`                                                   |
| `PD7`                | `D7`              | GPIO Output               | Punch Solenoid N-MOSFET Gate     | $220\,\Omega$ series gate resistor, $10\text{ k}\Omega$ pull-down, flyback diode       |
| `PB0`                | `D8`              | GPIO Output               | Vibration Motor N-MOSFET Gate    | $220\,\Omega$ series gate resistor, $10\text{ k}\Omega$ pull-down, flyback diode       |
| `PB1`                | `D9`              | `OC1A` (Timer1 PWM)     | TB6612FNG `PWMA`               | Left motor speed PWM                                                                       |
| `PB2`                | `D10`             | `OC1B` (Timer1 PWM)     | TB6612FNG `PWMB`               | Right motor speed PWM                                                                      |
| `PB3`                | `D11`             | GPIO Output               | Cheek / Eye LED 2                | Current-limited anode (`+`) to `GND`                                                   |
| `PB4` / `PB7`      | `D12` / `SW0`   | GPIO Input (Pull-Up)      | Mode Cycle Push-Button           | Active-LOW to `GND` ($40\text{ ms}$ software debounce)                                 |
| `PB5`                | `D13`             | `LED0` (Onboard)        | Mode / Activity Status LED       | Off in Mode 1 (on during touch), Solid in Mode 2, Blinking in Mode 3                       |
| `PC0`                | `A0`              | `ADC0`                  | Capacitive Tail Touch Wire       | Bare wire; CVD pre-charges internal `PE2` (`ADC6`)                                     |
| `PC1`                | `A1`              | GPIO Input (Pull-Up)      | Right IR Sensor `OUT`          | Active-LOW LM393 obstacle detector                                                         |
| `PC2`                | `A2`              | GPIO Input (Pull-Up)      | Front IR Sensor `OUT`          | Active-LOW LM393 obstacle detector (Mode 1 & Mode 2)                                       |
| `PC3`                | `A3`              | GPIO Input (Pull-Up)      | Left IR Sensor `OUT`           | Active-LOW LM393 obstacle detector                                                         |
| `PC4`                | `A4`              | `SDA0` (`TWI0` Slave) | Raspberry Pi `GPIO2` (Pin 3)   | **5V internal pull-up disabled**; Pi provides $3.3\text{ V}$ pull-up               |
| `PC5`                | `A5`              | `SCL0` (`TWI0` Slave) | Raspberry Pi `GPIO3` (Pin 5)   | **5V internal pull-up disabled**; Pi provides $3.3\text{ V}$ pull-up               |
| `PE0` *(Optional)* | —                  | Open-Drain Output         | Raspberry Pi `GPIO17` (Pin 11) | Driven LOW ($0\text{ V}$) in Mode 3; High-Z float in Modes 1 & 2 ($3.3\text{ V}$ safe) |

**Power Strategy:** A standard USB Power Bank delivers a main 5V supply that powers the ATmega328PB MCU, analog sensors, and low-power digital logic. High-current switching paths for the DC motors and punch solenoid are powered by seperate power bank and they are driven by MOSFET on a separate 12V rail to prevent voltage dips and ground bounce on the analog sensing lines.

**Microcontroller:** ATmega328PB running bare-metal register-level C.

**Communication Protocols:**

**I2C:** MCU - RaspberryPi.

**PWM:** H-Bridge motor speed control, LED pulse modulation, and haptic motor drive.

**PCM:** to send audio signal to PAM8302.

**ADC:** Capacitve touch input.

**External Interrupts / PCINT:** Low-latency triggers for the capacitive tail touch sensor and mode selection switch.

## 4. Design Sketches & Form Factor

<img width="1191" height="896" alt="sketch" src="sketch.jpeg" />
<img src="Pikachu Block Diagram.jpg" />

**Form Factor:** Compact 2-wheel differential drive rover with front and rear omnidirectional caster wheels, styled after Pikachu.

**Key Features:** Glowing red cheek LEDs, a front-mounted solenoid punch arm mechanism, a touch-sensitive tail, audio output "Pikachu".

**Manufacturing & Fabrication:** 3D-printed outer chassis housing and head components fabricated in the AddLab/Tangen Hall facilities, and standard hand tools for mechanical assembly.

### 5. Software Requirements Specification (SRS) Results

| ID               | Description                                                                                                                                                                                                                                                                                                                                                                                                     | Validation Outcome                                                                                                                                                                                                                                                                                                                                                                          |
| :--------------- | :-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| **SRS-01** | **4-Sensor Digital IR Polling:** The MCU shall poll all 4 active-LOW LM393 IR obstacle sensors (`PC2` Front, `PC3` Left, `PC1` Right, `PD0` Back) across `PINC` and `PIND` without consuming ADC channels.                                                                                                                                                                                    | **Confirmed.** Bench testing verified clean active-LOW transitions across all four directional channels, reliably triggering Mode 1 front proximity reactions and Mode 2 multi-directional obstacle avoidance without interfering with `ADC0` or `TWI0`.                                                                                                                          |
| **SRS-02** | **Mode 1 Interactive Cascade:** Upon detecting an active-LOW Front IR trigger (`PC2`) in Mode 1, the non-blocking state machine shall blink both LEDs (`PD6`, `PB3`) at $2\,\text{Hz}$ (50% duty cycle) for $5.0\,\text{s}$, play the Pikachu PCM audio twice with a $1.0\,\text{s}$ gap, and actuate a $100\,\text{ms}$ solenoid punch (`PD7`) followed by a $1.0\,\text{s}$ cooldown. | **Confirmed.** Verified full sequential execution on hardware: front proximity detection triggers the 5-second dual-LED blink alongside two distinct "Pika" vocalizations separated by a $1.0\,\text{s}$ pause, culminating in a crisp $100\,\text{ms}$ solenoid punch.                                                                                                           |
| **SRS-03** | **Capacitive Tail Touch CVD & Haptic Trigger:** Every $10\,\text{ms}$, the MCU shall execute a Capacitive Voltage Divider (CVD) ADC sequence on `PC0` (`ADC0`) and drive the haptic motor gate (`PB0`) high when filtered counts drop more than `TOUCH_THRESHOLD` (15 counts) below baseline.                                                                                                   | **Confirmed.** Oscilloscope capture of `PC0` ([`validation/srs03_capacitive_touch_cvd.mp4`](validation/srs03_capacitive_touch_cvd.mp4)) confirms periodic $10\,\text{ms}$ CVD charge-transfer bursts and a clear voltage drop on the sense capacitor when the tail wire is touched, immediately actuating the haptic vibration motor (`PB0`) without false triggers.           |
| **SRS-04** | **PWM Motor Speed & Avoidance Control:** The MCU shall generate independent hardware PWM signals on Timer1 (`OC1A` / `PB1` and `OC1B` / `PB2`) to control TB6612FNG motor speeds during Mode 2 obstacle avoidance and Mode 3 face following.                                                                                                                                                      | **Confirmed.** Oscilloscope capture of the TB6612FNG PWM control line ([`validation/srs04_pwm_motor_control.mp4`](validation/srs04_pwm_motor_control.mp4), $100\,\mu\text{s/div}$) confirms a clean $\sim 7.8\,\text{kHz}$ ($16\,\text{MHz} / 8 / 256$) square-wave PWM signal with variable duty cycle (`DRIVE_SPEED = 110`, `BACKUP_SPEED = 100`, `TURN_SPEED = 110`). |
| **SRS-05** | **16 kHz Bare-Metal PCM Audio Synthesis:** The MCU shall stream 8-bit unsigned PCM audio (`pikahappy.h`) from `PROGMEM` via a $16,000\,\text{Hz}$ Timer3 CTC ISR into Timer4 8-bit Fast PWM (`OC4A` / `PD1`), returning to `0x80` mid-rail silence when idle.                                                                                                                                 | **Confirmed.** Oscilloscope capture of `PD1` ([`validation/srs05_pikachu_voice_pwm.mp4`](validation/srs05_pikachu_voice_pwm.mp4), $10\,\mu\text{s/div}$) confirms a $62.5\,\text{kHz}$ ($16\,\mu\text{s}$ period) PWM carrier whose duty cycle modulates at $16\,\text{kHz}$ during "Pika" playback and settles cleanly to a 50% (`0x80`) mid-rail duty cycle when idle. |
| **SRS-06** | **I2C Slave Telemetry, Slew Ramping & Watchdog:** The MCU shall operate `TWI0` (`0x12`) to report active mode status (`0x01`–`0x03`), parse 5-byte motor packets (`[0x01, L_lo, L_hi, R_lo, R_hi]`) in Mode 3 with soft-start slew ramping ($\pm 150$ PWM cap), and coast-stop motors within $300\,\text{ms}$ if I2C traffic stops.                                                        | **Confirmed.** Verified bidirectional `0x12` I2C communication with the Raspberry Pi, smooth motor ramp-up without supply droop, and automatic motor coast-stop within $300\,\text{ms}$ when the Pi stream is halted or switched out of Mode 3.                                                                                                                                   |
| **SRS-07** | **Raspberry Pi OpenCV Face-Tracking Daemon:** `face_follow_i2c.py` shall sleep with the camera off during Modes 1 and 2, wake automatically upon reading status byte `0x03`, stream proportional face-tracking motor commands at $25\,\text{Hz}$, and stop motors when exiting Mode 3.                                                                                                              | **Confirmed.** Verified low-power camera sleep in Modes 1 and 2, automatic camera wakeup upon pressing the ATmega mode button into Mode 3, live face centering/distance tracking at $25\,\text{Hz}$, and clean stop bursts on exit.                                                                                                                                                 |

### 6. Hardware Requirements Specification (HRS) Results

| ID               | Description                                                                                                                                                                                                                                                                                                                    | Validation Outcome                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| :--------------- | :----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| **HRS-01** | **Multi-Rail Power & $3.3\,\text{V}$ I2C Domain Isolation:** The power architecture shall isolate high-current actuator switching from the $5\,\text{V}$ logic rail and ensure Raspberry Pi I2C/wakeup lines (`PC4`, `PC5`, `PE0`) never exceed $3.3\,\text{V}$.                                             | **Confirmed.** Disabling internal $5\,\text{V}$ pull-ups on `PC4`/`PC5` and using open-drain signaling on `PE0` maintained safe $3.3\,\text{V}$ I2C logic levels while preventing MCU brownouts during simultaneous motor and solenoid switching.                                                                                                                                                                                       |
| **HRS-02** | **IR Obstacle Detection Range:** The directional LM393 IR sensor modules shall reliably detect physical obstacles within $5\text{–}20\,\text{cm}$ and output a clean logic-low transition ($< 0.8\,\text{V}$) for MCU polling. *(Adapted from Sharp analog IR range specification.)*                              | **Confirmed.** Bench testing with a tape measure and oscilloscope ([`validation/hrs02_ir_sensor_validation.jpg`](validation/hrs02_ir_sensor_validation.jpg), $5.00\,\text{V/div}$) verified that placing an obstacle at $\sim 2\,\text{in}$ ($5\,\text{cm}$) transitions the LM393 output cleanly from $\sim 5.0\,\text{V}$ (clear) to $\sim 0\,\text{V}$ (detected), reliably triggering Mode 1 reactions and Mode 2 avoidance turns. |
| **HRS-03** | **TB6612FNG Dual H-Bridge Motor Drive:** The TB6612FNG motor driver shall cleanly drive both N20 DC gear motors under bidirectional PWM control without thermal shutdown or logic rail brownout.                                                                                                                         | **Confirmed.** Sustained forward, reverse, short-brake, and differential pivot maneuvers in Modes 2 and 3 operated continuously without driver thermal cutoff or ATmega328PB/Raspberry Pi resets.                                                                                                                                                                                                                                                 |
| **HRS-04** | **RC-Filtered PAM8302 Class-D Audio Output:** The passive RC low-pass filter on `PD1` (`OC4A`) and PAM8302 Class-D amplifier shall attenuate the $62.5\,\text{kHz}$ PWM carrier and produce clear, intelligible "Pikachu" speaker playback.                                                                        | **Confirmed.** Filtering `PD1` prior to the PAM8302 input suppressed high-frequency switching noise and produced clear, audible "Pika" playback during Mode 1 proximity triggers.                                                                                                                                                                                                                                                               |
| **HRS-05** | **Solenoid Low-Side MOSFET Driver:** The N-channel MOSFET switching circuit (`PD7` gate with $220\,\Omega$ gate resistor, $10\,\text{k}\Omega$ pull-down, and flyback diode) shall safely switch the $5\,\text{V}$ push-pull solenoid ($100\,\text{ms}$ pulse) without inductive voltage damage or MCU resets. | **Confirmed.** Oscilloscope capture of the solenoid MOSFET switching node ([`validation/hrs05_solenoid_nmos.png`](validation/hrs05_solenoid_nmos.png), $2.00\,\text{V/div}$, $100\,\text{ns/div}$) verified clean turn-on/turn-off switching ($\Delta Y = -4.61\,\text{V}$) with inductive flyback clamped safely by the parallel diode and zero MCU brownouts.                                                                            |
| **HRS-06** | **Haptic Vibration Motor MOSFET Driver:** The low-side N-channel MOSFET circuit (`PB0` gate) shall cleanly actuate the coin vibration motor upon tail touch events without introducing supply noise onto the `ADC0` capacitive sense line.                                                                           | **Confirmed.** Oscilloscope capture of the haptic MOSFET driver ([`validation/hrs06_haptic_nmos.png`](validation/hrs06_haptic_nmos.png), $1.28\,\text{V/div}$, $100\,\text{ns/div}$) confirmed clean switching ($\Delta Y = -4.61\,\text{V}$) and reliable tactile vibration feedback during Mode 1 tail touches.                                                                                                                          |
| **HRS-07** | **Raspberry Pi 4 + OV5647 Vision Link:** The Raspberry Pi 4 and OV5647 camera module shall sustain $25\,\text{Hz}$ face-tracking packet streaming over `/dev/i2c-1` without I2C bus errors or undervoltage throttling.                                                                                               | **Confirmed.** Continuous Mode 3 face-tracking runs sustained $25\,\text{Hz}$ packet delivery to slave `0x12` with zero I2C write errors and stable system power.                                                                                                                                                                                                                                                                             |

> **Oscilloscope Video Captures:** See the video recordings in the `validation/` directory for real-time oscilloscope captures of the core firmware behaviors (`SRS-03`, `SRS-04`, and `SRS-05`).

## 7. Bill of Materials (BOM)

The master component inventory is maintained on the course BOM sheet: [ESE 5190 Final Project BOM Google Sheet](https://docs.google.com/spreadsheets/d/1uE4_A4uOGikAzvlBDqJPYYxwfv06tDjYKbSEDIgm-YI/edit?usp=sharing)

| Component                                   | Category     | Description / Model                               | Interface        | Est. Cost              |
| :------------------------------------------ | :----------- | :------------------------------------------------ | :--------------- | :--------------------- |
| **ATmega328PB**                       | MCU          | Main Microcontroller Board                        | Register-level C | Provided / $\$5.00$  |
| **USB Power Bank**                    | Power        | $5\text{ V}$ Output Power Bank                  | USB Power Rail   | Provided / $\$15.00$ |
| **AP2112K-3.3 LDO**                   | Power        | $3.3\text{ V}$ Voltage Regulator                | Power Regulation | $\$1.50$             |
| **XL6019 Boost Convertor**            | Power        | $12V\text{ V}$ Boost Covertor                   | Power Regulation | $\$2.00$             |
| **TB6612FNG**                         | Motor Driver | Dual H-Bridge Driver Module                       | PWM / GPIO       | $\$5.00$             |
| **N20 Gear Motors ($\times 2$)**    | Actuators    | $6\text{ V}$ $200\text{ RPM}$ Micro DC Motors | Motor Outputs    | $\$8.00$             |
| **WWZMDiB IR sensors ($\times 5$)** | Sensors      | Analog IR Distance Sensors                        | ADC Channels     | $\$8.00$             |
| **Vibration Motor**                   | Actuator     | $3\text{ V}$ Haptic Motor                       | MOSFET / GPIO    | $\$2.00$             |
| **12V Push-Pull Solenoid**            | Actuator     | $5\text{ V}$ Solenoid for punching arm          | MOSFET / GPIO    | $\$6.00$             |
| **8-ohm 1W Speaker**                  | Audio        | Mini Enclosed Speaker                             | Amp Output       | $\$3.00$             |
| **Raspberry Pi + Camera**             | Offloader    | Pi 4 + Camera Module                              | UART (USART1)    | Provided               |
| **PAM8302 Audio**                     | Audio        | I2C based Audio module                            | I2C              | $\$4.00$             |

## 8. Final Demo Goals

**Setup:** Tabletop setup in Africk Lab during demo day.

**Demonstration Execution:**

**Default Mode:** Show 4-side proximity detection triggering cheek LED animation, "Pikachu" sound playback using PCM, and single solenoid punch actuation. Demonstrate touching the tail to trigger haptic vibration.

**Mode 2:** Toggle the physical switch to enter obstacle avoidance mode. Demonstrate autonomous obstacle avoidance and dynamic turning routines driven by the IR sensors.

**Mode 3 / Advanced:** Demonstrate face tracking via the Raspberry Pi camera module, streaming navigation vectors over I2C to drive toward the user.

**Constraints:** Requires a flat surface with elevated borders, stable ambient lighting for IR and camera face detection, and power bank charge management.

## 9. Sprint Planning & Work Distribution

### Team Work Distribution

We will do all the work together during lab hours and on Wednesdays after class. Charu will be the designated software manager, Prabhmeet will be the integration manager and Sujal will be the hardware manager. The details of these roles will be mentioned in our Sprints.

### Milestone Schedule and Updates

**Sprint 1 (Nov 13):** Power regulation verified on bench haptic feedback from tail verified using touch ADC and vibration motor.

**Sprint 2 (Nov 20):** 3D model assembly completed; Default Mode integrated with touch interrupt and solenoid drivers; Mode 2 90degree turning logic using Ultrasonic sensors validated.

**MVP Demo (Nov 20):** Fully assembled circuitry capable of autonomous motion, obstacle avoidance via IR feedback, touch response, and audio/visual output.

## 2. Advanced Features

### Advanced Features Breakdown

#### 1. Vision-Based Face Tracking Offloading (Mode 3)

**Architecture:** A Raspberry Pi running lightweight OpenCV performs face detection via an attached camera module.

**UART Communication Protocol:** To keep the system compliant with the regulations, all high-level image processing is offloaded to the Pi, while application logic resides entirely on the ATmega328PB. The Pi sends 8-byte ASCII command packets over UART.

**MCU Action:** The ATmega328PB parses these packets and adjusts motor differential speeds to center the user's face in frame and start the default mode actions.

#### 2. Wireless Mode Selection Bridge (ESP32 Module)

**Architecture:** An Adafruit ESP32 Feather serves as a wireless pass-through bridge.

**Course Compliance:** The ESP32 runs zero application logic (complying with regulations). It simply receives web/Bluetooth commands and relays raw byte flags over UART to the ATmega328PB to switch active state machine modes remotely.

## Sprint Review #1

### Last week's progress

Completed Work
Bare-Metal Touch Firmware: Wrote register-level C code on the ATmega328PB using Capacitive Voltage Divider (CVD) sensing on the internal ADC and pushed the code to GitHub. Instead of an external touch module, the firmware charges the internal sample-and-hold capacitor via PC5, shares charge with the floating sense wire on PC0, and averages 16 ADC samples (sum >> 4) to filter noise.
Haptic & LED Hardware Prototype: Wired the vibration motor (PB1) and indicator LED (PB5) to trigger whenever the filtered reading drops more than 15 counts below the baseline, and recorded a working video of the motor vibrating on touch.
Parts Current Verification: Checked all received BOM components and backups with a multimeter to verify baseline current consumption at 3.3V and 5V.
3D Enclosure Model: Finished the 3D CAD model of Pikachu so it is ready for printing.


Requirement Verification (Sprint #1)
HRS-06 (Tail Touch Sensing): Confirmed on hardware that physical contact with the sense wire produces a clean ADC drop past TOUCH_THRESHOLD (15 counts), reliably distinguishing touch events from idle noise.
SRS-03 (Haptic Motor Response): Verified through firmware testing and video capture that the 10 ms polling loop detects touch events and drives PB1 high to activate the haptic motor immediately.
Observations & Debugging Notes
Implementing CVD directly on the MCU ADC saved a digital interrupt pin and let us tune sensitivity in software (TOUCH_THRESHOLD = 15, chosen for the specific length and thickness of our sense wire).
Adding a 16-sample moving average and gradual baseline drift tracking when idle eliminated false triggers caused by minor ambient capacitance changes.
So far, incoming parts have only been checked for 3.3V and 5V current draw on a multimeter. Functional signal testing for the remaining sensors and actuators has not been done yet.
Time Reflection: Tuning the CVD threshold and baseline drift logic took a bit longer than expected, while the 3D CAD model finished right on schedule.

You can see the STL file and Working Video #1 in the github repository.

### Current state of project

Current State: The touch-to-haptic feedback loop is working end-to-end, all components and backups are checked in, and the 3D model is ready to print.
How Tasks Fit the End Goal: Getting bare-metal ADC sampling and GPIO actuation working gives us the core firmware structure needed for Default Mode's parallel reactions. With the CAD finished and all hardware in hand, we can move straight into 3D printing and integrating the drivetrain, IR sensors, and audio next week.
Hardware Status: All required parts and backup spares have arrived and passed 3.3V and 5V multimeter current checks. Only the capacitive touch input and haptic motor are functionally tested so far; the IR sensors, N20 motors, TB6612FNG driver, MCP4725 DAC, audio amp, speaker, and solenoid will be functionally tested during Sprint #2.

### Next week's plan

| Task Description                                                                                                                                                                                                             | Assigned Role    | Est. Time | Definition of "Done"                                                                                         |
| :--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :--------------- | :-------- | :----------------------------------------------------------------------------------------------------------- |
| **3D Printing & Chassis Assembly:** 3D print the Pikachu shell at RPL or Tangen Hall, cut the base plate, and mount the N20 drive motors and caster wheels.                                                            | Hardware Lead    | 5 hrs     | Enclosure printed, base plate cut, and drive motors physically mounted.                                      |
| **Power Rails & Actuator Bring-Up:** Wire and functionally test the $3.3\text{ V}$ LDO, TB6612FNG motor driver, and $5\text{ V}$ solenoid circuit; verify HRS-01 ($3.3\text{ V}$ ripple under $50\text{ mV}$). | Hardware Lead    | 4 hrs     | $3.3\text{ V}$ ripple verified on an oscilloscope; motors and solenoid fire without resetting the MCU.     |
| **IR Sensors & Mode 2 Navigation:** Functionally test the 5 Sharp IR sensors, write bare-metal ADC drivers, and implement Mode 2 obstacle turning; verify SRS-01 and SRS-04.                                           | Software Lead    | 6 hrs     | ADC sampling rate confirmed on logic analyzer; rover turns away from obstacles closer than $10\text{ cm}$. |
| **I2C Audio & Default Mode Integration:** Functionally test the MCP4725 DAC, amp, and speaker over I2C, and combine audio, LEDs, motor jitter, and the single solenoid punch into Default Mode.                        | Software Lead    | 6 hrs     | Proximity trigger plays audio while flashing LEDs, jittering motors, and firing the solenoid once.           |
| **MVP Integration & Documentation:** Run full system tests, log oscilloscope/logic analyzer captures for Sprint #2 requirements, and update the GitHub README for Gradescope.                                          | Integration Lead | 4 hrs     | Working MVP ready for the Nov 20 demo with Sprint #2 and MVP sections committed and submitted.               |

## Sprint Review #2

### Last week's progress

Completed Work:

Bare-Metal Proximity & Audio Firmware: Wrote register-level C code on the ATmega328PB (without Arduino libraries) and pushed the updated firmware to GitHub. Because our IR sensors had not arrived yet, we implemented the proximity detection functionality using an HC-SR04 ultrasonic sensor (PD2 for TRIG and PD3 for ECHO) configured with a 20 cm detection threshold (PROXIMITY_CM = 20). For audio generation, we overrode the CKDIV8 prescaler in software (CLKPR) to run the internal oscillator at a full 8 MHz, configured Timer0 (PD6 / OC0A) and Timer1 (PB1 / OC1A) for 8-bit Fast PWM, and used a Timer3 CTC interrupt at 16,000 Hz to stream audio samples.

Audio Conditioning & Amplifier Prototype: Wired the PAM8302 Class-D amplifier and 3W speaker using an external 5V rail with a shared common ground to the MCU, tying A- to GND and leaving SD floating. Built an RC low-pass filter and voltage divider ($10\text{ k}\Omega$ series resistor into A+, with $2.2\text{ k}\Omega$ and $10\text{ nF}$ to GND) to attenuate the 0–5V PWM output to line level and smooth out the high-frequency PWM carrier.

Synchronized LED Feedback & Audio Asset Integration: Integrated the uncompressed 8-bit unsigned PCM Pikachu sound effect (pikahappy.h, 14,400 samples at 16 kHz centered at 0x80) into PROGMEM, looping it with a 20 ms silence gap (320 samples) for 3 seconds alongside a 50% duty cycle indicator LED blink (PD4, 250 ms ON / 250 ms OFF) whenever proximity is triggered.

Requirement Verification (Sprint #2):
Proximity Detection (Ultrasonic Workaround): Confirmed on hardware that objects entering within 20 cm of the HC-SR04 reliably trigger the active response loop without false triggers during idle polling (60 ms cycle).

Synchronized Audio & Visual Feedback: Verified through bench testing that detecting an object simultaneously plays the Pikachu audio clip through the PAM8302 speaker and blinks the PD4 LED at a 50% duty cycle for 3 seconds before cleanly returning both outputs to idle.

Observations & Debugging Notes: During initial bring-up, the speaker produced no sound even though the LED blinked for the full response window. Toggling the external 5V line on VIN produced a speaker pop, confirming the amplifier and speaker were functional and isolating the issue to the MCU-to-amp signal path. Speaker also needed additional RC filtering on Audio output pin.

Troubleshooting revealed two key fixes: accounting for the 32-pin ATmega328PB package pinout (where PB1 is physical Pin 13 rather than Pin 15 as on 28-pin DIP variants, prompting us to output PWM on both PD6 and PB1) and ensuring a solid common ground between the external 5V supply and the microcontroller. Using a stripped-down 1 kHz square-wave beep test verified signal continuity before switching back to the 16 kHz PCM audio. Overriding CKDIV8 in software also ensured accurate microsecond echo timing and prevented slow-motion audio playback. So far, the touch input, haptic motor, ultrasonic proximity workaround, LED indicator, PAM8302 amplifier, and speaker have been functionally verified; the IR sensors (once delivered), N20 drivetrain motors, TB6612FNG driver, and solenoid remain to be integrated next.

Time Reflection: Diagnosing the silent audio output (pinout offset, common ground reference, and clock prescaler settings) took longer than anticipated, whereas integrating the HC-SR04 ultrasonic workaround and switching from ADPCM to direct 8-bit PCM playback went smoothly once the analog path was verified.

Artifacts: Updated firmware code as pickachu_sound_led.c file (SRS-02 and SRS-05 completed) and Working Video #2 are available in the GitHub repository.

### Current state of project

Current State: Both the capacitive touch-to-haptic loop (Sprint #1) and the ultrasonic proximity-to-audio/LED reaction loop (Sprint #2) are working end-to-end on bare-metal ATmega328PB firmware, and the 3D CAD model is ready for fabrication.

How Tasks Fit the End Goal: Having bare-metal timers, interrupts, PWM audio output, and sensor polling proven on the ATmega328PB establishes the core hardware abstraction needed for Pikachu's interactive reactions. Validating the proximity logic with the HC-SR04 also ensures our detection state machine is ready to swap over seamlessly once the IR sensors arrive, while we move into 3D printing the enclosure and integrating the drivetrain motors.

Hardware Status:

Verified & Working: All initial BOM components and spares have passed 3.3V and 5V multimeter current checks. Capacitive touch sensing, haptic motor, ultrasonic proximity sensing (temporary HC-SR04 substitute), indicator LEDs, PAM8302 amplifier, and 3W speaker are functionally tested and working.

Pending / In Progress: Awaiting delivery of IR sensors; N20 drivetrain motors, TB6612FNG motor driver, and solenoid remain to be functionally tested and integrated.

### Next week's plan

Top Priority: Integrate locomotion and actuation hardware while transitioning the enclosure from CAD to physical fabrication.

Action Items:

Drivetrain & Actuation Integration: Functionally test and write bare-metal drivers for the N20 motors, TB6612FNG motor driver, and solenoid.

IR Sensor Swap: Once delivered, functionally test the IR sensors and swap them into the existing proximity detection state machine in place of the HC-SR04 workaround.

Enclosure Fabrication: Begin 3D printing the finalized CAD enclosure.

## MVP Demo Summary

## 1. System Block Diagram & Hardware Implementation

![MVP](MVP.png)

- **Microcontroller & Clock:** Bare-metal `ATmega328PB` running at **8 MHz** using software `CLKPR` prescaler override.
- **Mobility & Obstacle Sensing:** Front-mounted `HC-SR04` ultrasonic sensor paired with a `TB6612FNG` dual H-bridge driver powering two DC gear motors.
- **Audio & Visual Feedback:** Hardware PWM audio output feeding a `PAM8302` Class-D mono amplifier and speaker, paired with a current-limited status/cheek LED and a debounced mode-selection push-button.
- **Haptics & Punch Actuation:** Isolated high-current subsystem driven by two logic-level N-channel MOSFETs (`220 Ω` series gate resistors, `10 kΩ` gate-to-ground pull-downs, and parallel flyback diodes across inductive loads) controlling a vibration motor (triggered by a bare capacitive touch wire on `PC0`) and a punch solenoid (triggered by a push-button on `PD4`).
- **Mechanical Chassis:** Custom 3D-printed Pikachu body shell fabricated at UPenn's AddLab.

---

## 2. Firmware Implementation

- **Bare-Metal Register-Level Architecture:** Written in AVR C with explicit `PRR0`/`PRR1` peripheral power management.
- **16 kHz PCM Audio & LED Engine (Default Mode):** `Timer3` operates in CTC mode at **16,000 Hz** to stream 8-bit unsigned PCM samples (`pikahappy.h`) from Flash (`PROGMEM`) into 8-bit Fast PWM (`Timer0 OC0A` on `PD6` / `Timer1 OC1A` on `PB1`), returning to the neutral `0x80` (`128`) mid-rail level when idle. Detecting an object within **20 cm** triggers **3 seconds** of audio playback with **250 ms** square-wave LED blinking on `PD4`.
- **Mode State Machine & Motor Avoidance (Mode 1):** A software-debounced push-button toggles between **Default Mode** (`TB6612FNG` held in low-power `STBY`, audio/LED active) and **Mode 1** (audio muted, `TB6612FNG` enabled). In Mode 1, dual-channel PWM drives both DC motors forward until a front obstacle is detected within **25 cm**, executing a stop-and-pivot-right avoidance maneuver.
- **Touch Haptics & Solenoid Control Firmware:** Separate bare-metal module polling `PC0` via the ADC with a software debounce filter to detect capacitance changes on the touch wire and drive the vibration motor gate (`PD3`), while polling `PD4` (with internal pull-up) to fire the solenoid gate (`PD5`).

---

## 3. Device Demo

For the MVP demonstration, we are showcasing the physical 3D-printed Pikachu shell alongside three validated functional subsystems:

1. **Default Mode (Proximity & Visual Reaction):** Waving a hand within **20 cm** of the front `HC-SR04` triggers a 3-second *"Pikachu"* vocalization through the `PAM8302` speaker while blinking the LED at **2 Hz** and initiates punch solenoid.
2. **Mode 1 (Autonomous Right-Turn Obstacle Avoidance):** Pressing the mode toggle switch disables audio, brings the `TB6612FNG` out of standby, drives both DC wheels forward, and autonomously stops and pivots right whenever an obstacle blocks the front path within **5 cm**.
3. **Capacitive Haptics & Solenoid Bench Demo:** Touching the bare capacitive tail wire activates the vibration motor via MOSFET switching.

![ MVP Demo circuit](mvp-demo-circuit.jpeg)

---

## 4. Software Requirements Specification (SRS) Outcomes

| Req. ID          | Proposal Specification                                                                                                  | MVP Status      | Implementation & Outcome Notes                                                                                                                                                                           |
| :--------------- | :---------------------------------------------------------------------------------------------------------------------- | :-------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **SRS-01** | Sequentially sample all 5 analog IR sensors using ADC interrupts.                                                       | Adapted for MVP | Front proximity and obstacle detection are currently implemented using `1x HC-SR04` ultrasonic sensor (`PD2`/`PD3`); `5x` Sharp IR sensor ADC interrupt scanning is scheduled post-MVP.          |
| **SRS-02** | Obstacle `< 15 cm` in Default Mode triggers jitter motion, LED pulsing, PCM sound, and solenoid punch simultaneously. | Partially Met   | Proximity (`< 20 cm`) triggers 16 kHz PCM *"Pika"* audio and LED blinking for 3 s; solenoid firing works independently via button trigger. Simultaneous motor jitter + solenoid integration is next. |
| **SRS-03** | Active-high signal on tail touch interrupt pin drives haptic motor PWM output.                                          | Met (Polling)   | Bare-wire capacitive touch on `PC0` is sampled via ADC polling with software debounce to drive the vibration motor MOSFET on `PD3`.                                                                  |
| **SRS-04** | In Mode 2 (Mode 1 in MVP), front obstacle (`< 10 cm`) commands turn routine until path clears.                        | Met (MVP)       | Implemented bare-metal `TB6612FNG` dual-motor PWM control with a fixed-duration right-turn pivot when front distance is `< 10 cm`, toggled via physical switch.                                      |
| **SRS-05** | Stream 8-bit PCM audio buffer over I2C to external DAC during trigger events.                                           | Met             | Replaced external I2C DAC with direct Flash `PROGMEM` streaming via `Timer3` CTC ISR (16 kHz) into hardware Fast PWM (`OC0A`/`OC1A`) feeding the `PAM8302` amp.                                |
| **SRS-06** | Parse incoming 8-byte UART telemetry packet frames from Raspberry Pi or ESP32.                                          | Not Started     | Reserved for post-MVP Mode 3 (OpenCV face tracking) and ESP32 wireless mode switching.                                                                                                                   |

---

## 5. Hardware Requirements Specification (HRS) Outcomes

| Req. ID          | Proposal Specification                                                                                       | MVP Status      | Implementation & Outcome Notes                                                                                                                                                          |
| :--------------- | :----------------------------------------------------------------------------------------------------------- | :-------------- | :-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **HRS-01** | 3.3V LDO regulator outputs `3.3V ± 0.1V` with `< 50 mV` ripple.                                         | Pending         | MVP currently operates on 5V logic plus an isolated external battery rail for inductive loads; 3.3V LDO rail and oscilloscope ripple check are pending Sharp IR integration.            |
| **HRS-02** | Analog IR distance sensors generate valid output voltages from `5 cm` to `30 cm`.                        | Adapted for MVP | `HC-SR04` ultrasonic sensor validated for `1–30 cm` detection; `5x` Sharp `GP2Y0A21YK0F` sensors are on hand for multi-directional integration.                                |
| **HRS-03** | `TB6612FNG` supplies `800 mA` continuous per channel at 5V without thermal shutdown.                     | Partially Met   | Dual DC gear motors wired and driven via `TB6612FNG` PWM (`PD5`/`PB2`) and `STBY` control; 30-second stall-current thermal test pending.                                        |
| **HRS-04** | Speaker amplification circuit produces clear audio playback (measured via dB meter at `30 cm`).            | Partially Met   | `PAM8302` + speaker plays 16 kHz *"Pika"* audio, but exact dB measurements are pending.                                                                                             |
| **HRS-05** | Solenoid MOSFET driver safely pulses 5V surge current up to `1.5 A` for `150 ms` without thermal damage. | Met             | Logic-level N-channel MOSFET driver built with `220 Ω` gate resistor, `10 kΩ` pull-down, flyback diode, and isolated external power supply; verified on bench without MCU resets. |
| **HRS-06** | Capacitive tail touch sensor transitions to logic high (`> 0.7 VCC`) within `100 ms` of contact.         | Met             | Bare-wire capacitive touch input (`PC0`) with ADC polling and software debounce reliably detects human touch and actuates the haptic motor.                                           |

---

## 6. Remaining Elements to Make the Project Whole

1. **Unified Firmware & Pin Conflict Resolution:** Merge the haptic/solenoid C file (`PC0` touch, `PD3` vibration MOSFET, `PD4` button, `PD5` solenoid MOSFET) with the audio/motor C file (`PD3` ECHO, `PD4` LED, `PD5` PWMA, `PC0` AIN1) into a single unified firmware image by remapping the colliding pins to open `ATmega328PB` ports (`PE0–PE3`, `PC5`, `PB0`, `PB3–PB5`).
2. **5-Sensor IR Array & Unified Default Mode Reaction:** Integrate the `5x` Sharp analog IR sensors (`SRS-01`) and combine motor jitter, LED pulsing, audio playback, and timed solenoid punching into a single simultaneous Default Mode state machine (`SRS-02`).
3. **Full Mechanical Assembly:** Mount the motors, wheels, caster, battery pack, sensors, `PAM8302` speaker, LEDs, and hinged solenoid punch linkage inside the UPenn AddLab 3D-printed Pikachu chassis.
4. **Mode 3 Vision & Wireless Control (Stretch):** Add Raspberry Pi camera OpenCV face-tracking and ESP32 wireless mode switching over dual UART (`SRS-06`).

---

## 7. Riskiest Remaining Part & De-Risking Plan

### Risk 1: Supply Rail Brownouts & Ground Bounce Under Simultaneous Inductive Loads

- **Why it is risky:** Firing a `1.5 A` punch solenoid while driving two DC motors and a Class-D amplifier can cause severe voltage droop and ground bounce, resetting the `ATmega328PB` or corrupting ADC/ultrasonic readings.
- **De-risking Plan:** Keep the high-current motor/solenoid battery rail electrically isolated from the 5V MCU/sensor rail (sharing only a star ground), add `100 µF` bulk electrolytic + `100 nF` ceramic decoupling capacitors directly across the `TB6612FNG VM` and `PAM8302 VIN` pins, keep flyback diodes on all inductive loads, and briefly brake the drive motors during the `150 ms` solenoid punch pulse so peak current draw does not stack.

### Risk 2: Peripheral, Pin & Flash Contention During Full Integration

- **Why it is risky:** The `14,400-byte` PCM audio array consumes nearly half of the `ATmega328PB`'s `32 KB` Flash, and all three hardware timers (`Timer0`, `Timer1`, `Timer3`) are already utilized.
- **De-risking Plan:** Compile with `-Os` optimization, assign the solenoid and vibration MOSFETs to non-conflicting digital pins (or reuse `Timer0`/`Timer1` PWM channels cleanly), and verify timing margins on a logic analyzer after merging.

### Risk 3: Tight Mechanical Packaging Inside the 3D-Printed Pikachu Shell

- **Why it is risky:** Fitting the power bank/batteries, wiring harness, motors, and solenoid linkage inside the curved AddLab print without pinching wires or overheating drivers.
- **De-risking Plan:** Perform an immediate dry-fit of all boards and actuators inside the 3D-printed shell before soldering permanent harnesses, using JST/header connectors for modular servicing.

---

## 8. Questions & Help Needed from the Teaching Team

1. **Power Bank vs. Dual-Rail Isolation for Solenoid + Motors:** Our proposal specifies powering the system from a single 5V USB power bank with isolated high-current MOSFET switching, while our bench tests used a separate external battery pack for the solenoid/motors. Would the teaching team recommend keeping a dedicated battery pack for the motors/solenoid to prevent USB power bank over-current shutoff during `1.5 A` solenoid pulses?
2. **HRS/SRS Validation Scope:** For the remaining sign-offs (`HRS-01` LDO ripple, `HRS-03` 800 mA stall test, and `HRS-04` 30 cm dB audio test), do we need to capture and submit the instrument data during demo submissions?

## Final Report

### 1. Video

[![Watch the Pikachu Battlebot Final Demo](thumbnail.jpeg)](https://drive.google.com/file/d/1yt_2NsbTGwBhjdtWK83QAtMgFIEnfFBi/view?usp=sharing)

You can also view the demonstration video directly in the repository titled `Final-Demo-Video` (showcasing Mode 1 stationary audio/LED/solenoid reactions, Mode 2 autonomous 4-sensor IR obstacle avoidance, Mode 3 Raspberry Pi OpenCV face tracking over I2C, and capacitive tail touch haptics).

### 2. Images

* **Exterior Views (Front, Side, and Rear):**
  [![Exterior](video-thumbnail.jpeg)](https://drive.google.com/file/d/1PFK_Izket4XTonP52TsjDaFVaDSA-NfF/view?usp=sharing)

  *Custom 3D-printed Pikachu enclosure fabricated at UPenn's AddLab, spray painted and detailed face features at Tangen hall engineering studios, featuring illuminated cheek LEDs, front-mounted solenoid punch arm, 4 directional IR sensors, and capacitive tail touch wire.*
* **Interior Electronics & Wiring Harness:**
  ![](internal1.jpeg)
  ![](internal2.jpeg)
  ![](internal3.jpeg)

  *Internal hardware layouts showing the ATmega328PB Xplained Mini (16 MHz), Raspberry Pi 4 + OV5647 camera module, TB6612FNG dual H-bridge motor driver, PAM8302 Class-D audio amplifier with RC low-pass filter, low-side MOSFET drivers with flyback diodes for the solenoid and coin vibration motor, and isolated power rails powered using power banks.*

### 3. Results

#### 3.1 Software Requirements Specification (SRS) Results

**Overall SRS Performance Commentary:**
Our unified bare-metal `ATmega328PB` firmware (`pikachu_main.c`, running at `16 MHz`) and Raspberry Pi 4 based (`face_follow_i2c.py`) satisfied our real-time motor control, audio processing, capacitive touch sensing, and I2C based communication requirements. Where we adapted from our initial proposal, each change improved deterministic timing and simplified hardware integration:

1. **Directional IR & CVD Touch Integration (`SRS-01`, `SRS-03`):** Instead of interrupt-driven analog Sharp IR scanning, we polled 4 fast digital LM393 IR sensors (`PC1–PC3`, `PD0`) in our non-blocking main loop alongside a `10 ms` bare-metal Capacitive Voltage Divider (CVD) ADC routine (`PC0`/`ADC0` with internal `PE2`/`ADC6` reference pre-charge).
2. **Direct `PROGMEM`-to-PWM Audio (`SRS-05`):** Instead of streaming audio over I2C to an external MCP4725 DAC, we streamed 14,400 samples of 8-bit unsigned PCM audio (`pikahappy.h`) directly from Flash (`PROGMEM`) via a `16,000 Hz` `Timer3` CTC interrupt into `Timer4` 8-bit Fast PWM (`OC4A` / `PD1`), keeping the I2C bus dedicated to vision packets.
3. **Consolidated I2C Vision Protocol (`SRS-06`):** Instead of 8-byte ASCII UART telemetry frames, we implemented a 5-byte binary I2C Slave protocol (`0x12`, `[0x01, L_lo, L_hi, R_lo, R_hi]` at `25 Hz`) with soft-start PWM slewing and a `300 ms` safety watchdog.

See videos titled SRS-03, SRS-04 and SRS-05 in the repository for the oscilloscope behavior in these scenarios.

| ID               | Description                                                                                                                                                                                                                                                                                               | Validation Outcome                                                                                                                                                                                                                                                                                                            |
| :--------------- | :-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **SRS-03** | **Capacitive Tail Touch CVD & Haptic Trigger:** Every `10 ms`, the MCU shall execute a Capacitive Voltage Divider (CVD) ADC sequence on `PC0` (`ADC0`) and drive the haptic motor gate (`PB0`) high when filtered counts drop more than `TOUCH_THRESHOLD` (`15` counts) below baseline. | **Confirmed.** Oscilloscope capture of `PC0` (`validation/srs03_capacitive_touch_cvd.mp4`) confirms periodic `10 ms` CVD charge-transfer bursts and a clear voltage drop on the sense capacitor when the tail wire is touched, immediately actuating the haptic vibration motor (`PB0`) without false triggers. |
| **SRS-04** | **PWM Motor Speed & Avoidance Control:** The MCU shall generate independent hardware PWM signals on `Timer1` (`OC1A` / `PB1` and `OC1B` / `PB2`) to control `TB6612FNG` motor speeds during Mode 2 obstacle avoidance and Mode 3 face following.                                        | **Confirmed.** Oscilloscope capture of the `TB6612FNG` PWM control line (`validation/srs04_pwm_motor_control.mp4`, `100 µs/div`) confirms a clean `~7.8 kHz` (`16 MHz / 8 / 256`) square-wave PWM signal with variable duty cycle (`DRIVE_SPEED = 110`, `BACKUP_SPEED = 100`, `TURN_SPEED = 110`).     |
| **SRS-05** | **16 kHz Bare-Metal PCM Audio Synthesis:** The MCU shall stream 8-bit PCM audio (`pikahappy.h`) from `PROGMEM` via a `16,000 Hz` `Timer3` CTC ISR into `Timer4` 8-bit Fast PWM (`OC4A` / `PD1`), returning to `0x80` mid-rail silence when idle.                                    | **Confirmed.** Oscilloscope capture of `PD1` (`validation/srs05_pikachu_voice_pwm.mp4`, `10 µs/div`) confirms a `62.5 kHz` (`16 µs` period) PWM carrier whose duty cycle modulates at `16 kHz` during *"Pika"* playback and settles cleanly to a `50%` (`0x80`) mid-rail duty cycle when idle.      |
| **SRS-07** | **Raspberry Pi OpenCV Face-Tracking Daemon:** face_follow_i2c.py shall sleep with the camera off during Modes 1 and 2, wake automatically upon reading status byte 0x03, stream proportional face-tracking motor commands at 25Hz                                    | **Confirmed.** Verified low-power camera sleep in Modes 1 and 2, automatic camera wakeup upon pressing the ATmega mode button into Mode 3, live face centering/distance tracking.      |

#### 3.2 Hardware Requirements Specification (HRS) Results

**Overall HRS Performance Commentary:**
Our hardware design successfully isolated high-current inductive actuators (two N20 DC gear motors, a `5V` push-pull solenoid, and a coin vibration motor) from the `5V` ATmega328PB logic rail and `3.3V` peripherals. Using low-side N-channel MOSFET switches (`220 Ω` series gate resistors, `10 kΩ` pull-downs, and flyback diodes) and keeping internal `5V` pull-ups disabled on `PC4`/`PC5` prevented both MCU brownout resets and `3.3V` Raspberry Pi I2C bus damage.

| ID               | Description                                                                                                                                                                                                                                                                                  | Validation Outcome                                                                                                                                                                                                                                                                                                                                    |
| :--------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **HRS-02** | **IR Obstacle Detection Range:** The directional LM393 IR sensor modules shall reliably detect physical obstacles within `5–20 cm` and output a clean logic-low transition (`< 0.8V`) for MCU polling. *(Adapted from Sharp analog IR range specification.)*                    | **Confirmed.** Bench testing with a tape measure and oscilloscope (`validation/hrs02_ir_sensor_validation.jpg`, `5.00 V/div`) verified that placing an obstacle at `~2 in` (`5 cm`) transitions the LM393 output cleanly from `~5.0V` (clear) to `~0V` (detected), reliably triggering Mode 1 reactions and Mode 2 avoidance turns. |
| **HRS-05** | **Solenoid Low-Side MOSFET Driver:** The N-channel MOSFET switching circuit (`PD7` gate with `220 Ω` gate resistor, `10 kΩ` pull-down, and flyback diode) shall safely switch the `5V` push-pull solenoid (`100 ms` pulse) without inductive voltage damage or MCU resets. | **Confirmed.** Oscilloscope capture of the solenoid MOSFET switching node (`validation/hrs05_solenoid_nmos.png`, `2.00 V/div`, `100 ns/div`) verified clean turn-on/turn-off switching with inductive flyback clamped safely by the parallel diode and zero MCU brownouts.                                                                |
| **HRS-06** | **Haptic Vibration Motor MOSFET Driver:** The low-side N-channel MOSFET circuit (`PB0` gate) shall cleanly actuate the coin vibration motor upon tail touch events without introducing supply noise onto the `ADC0` capacitive sense line.                                         | **Confirmed.** Oscilloscope capture of the haptic MOSFET driver (`validation/hrs06_haptic_nmos.png`, `1.28 V/div`, `100 ns/div`) confirmed clean switching (`ΔY = -4.61 V`) and reliable tactile vibration feedback during Mode 1 tail touches.                                                                                        |

 HRS-02
 ![HRS-02](ir1.jpeg)
 ![HRS-02](ir2.jpeg)
 ![HRS-02](ir3.jpeg)
 ![HRS-02](ir4.jpeg)

 HRS-05
 ![HRS-05](5.jpeg)

 HRS-06
 ![HRS-06](6.jpeg)

 SRS-07
 ![SRS-07](RasPi_dryrun1.png)

 
### 4. Conclusion

Building the **Pikachu Battlebot** demonstrated how embedded engineering shifts when moving from isolated bench modules to a fully integrated, multi-actuator system. Early in development, testing individual peripherals—such as capacitive touch sensing, proximity detection, and `16 kHz` PCM audio—was straightforward. The core challenge emerged during system integration, where hardware timers, pin assignments, inductive power spikes, and mixed '12V'/`5V`/`3.3V` logic levels had to coexist reliably inside a compact 3D-printed chassis.

Several design decisions worked especially well. Implementing a bare-metal **Capacitive Voltage Divider (CVD)** on `ADC0` with internal `PE2` (`ADC6`) pre-charging eliminated an external touch IC while keeping `PC4`/`PC5` completely safe for `3.3V` Raspberry Pi I2C communication. Likewise, structuring `pikachu_main.c` around non-blocking `1 ms` state machines—complete with `80 ms` active motor short-braking, soft-start PWM slewing, and a `300 ms` I2C watchdog—prevented current shoot-through and runaway motor behavior. We are most proud of uniting three distinct operating modes (interactive audio/LED/solenoid reactions, 4-sensor autonomous IR room navigation, and offloaded OpenCV face following) into a single cohesive robot controlled by one debounced mode switch.

We encountered several unanticipated obstacles that required engineering pivots:

* **Pin & Timer Contention:** Merging our early prototype modules created pin collisions on `PC0`, `PD3`, `PD4`, and `PD5`, as well as a voltage conflict between CVD pre-charging on `PC5` and `3.3V` Pi `SCL`. Remapping the back IR sensor to `PD0`, moving audio PWM to `Timer4` (`OC4A` / `PD1`), and moving CVD reference charging to `PE2` resolved all conflicts cleanly.
* **Component & Protocol Pivots:** Delivery delays on analog IR sensors led us to prototype with an `HC-SR04` ultrasonic sensor before standardizing on 4 digital LM393 IR sensors for fast multi-directional obstacle detection. We also consolidated Raspberry Pi communication onto I2C (`0x12`), enabling the Pi  (`face_follow_i2c.py`) to poll the ATmega's active mode byte and keep the camera in low-power sleep (`~0%` CPU) until Mode 3 is selected.
* **Inductive Load Sequencing:** To prevent high-current solenoid pulses from browning out the `5V` rail while audio played, we sequenced Mode 1 so the `100 ms` punch fires immediately *after* the PCM audio clip finishes.

If we were to build a second revision, we would design a custom PCB with dedicated ground planes and keyed JST connectors to replace jumper-wire harnesses, freeing up internal volume and improving mechanical serviceability. Next steps for the project include re-integrating the ESP32 Feather wireless bridge for smartphone remote control and upgrading the Raspberry Pi vision pipeline from Haar cascades to a quantized neural network (such as MobileNet-SSD) for robust multi-angle person tracking.

## References

1. Microchip Technology Inc., *ATmega328PB Automotive / Industrial 8-bit AVR Microcontroller Datasheet* (TWI0, Timer/Counter0–4, ADC, and CLKPR register specifications).
2. Microchip Technology Inc., *Application Note AN1298: Capacitive Touch Using Only an ADC ("CVD")*.
3. Toshiba Electronic Devices & Storage Corporation, *TB6612FNG Dual DC Motor Driver IC Datasheet*.
4. Diodes Incorporated, *PAM8302A 2.5W Filterless Class-D Mono Audio Amplifier Datasheet*.
5. OpenCV Team, *Cascade Classifier (`haarcascade_frontalface_default.xml`) & Picamera2 Documentation*, Raspberry Pi Ltd.
6. University of Pennsylvania ESE 5190 Teaching Team, *ESE 5190 Smart Devices Final Project Manual (Fall 2026)* and *Bare-Metal AVR Resources Repository* (`https://github.com/upenn-embedded/bare-metal-resources`)[cite: 2, 6, 26, 27, 30, 31, 32, 33, 34, 35, 36].
