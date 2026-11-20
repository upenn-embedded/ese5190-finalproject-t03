# Final Project

**Team Number:*3***

**Team Name: Power Rangers**

| Team Member Name | Email Address       |
|------------------|---------------------|
| Charu Shah         |    charu26@engineering.upenn.edu        |
| Prabhmeet Singh Chilana        |   prabhm@engineering.upenn.edu         |
| Sujal Makwana         |    sujalm@engineering.upenn.edu        |

**GitHub Repository URL:https://github.com/upenn-embedded/power_rangers.git**

**GitHub Pages Website URL:** [for final submission]*

## Final Project Proposal
# Project Proposal

## 1. Abstract

The Pikachu Battlebot is an interactive, multi-modal autonomous rover designed as an advanced smart toy. Powered by an ATmega328PB microcontroller running bare-metal C, the robot features five analog IR sensors for proximity and obstacle detection, touch-reactive tail haptics, animated eye and cheek LEDs, I2C digital audio playback, and a single-shot punching solenoid. The device operates across three distinct modes: an interactive excitation mode, an autonomous wall and line-following navigation mode, and an advanced computer vision tracking mode offloaded to a Raspberry Pi.

## 2. Motivation

**Problem:** Standard toy robotics often lack real-time reactivity, multi-modal sensor fusion, and seamless transitions between interactive play state machines and autonomous navigation algorithms.

**Why Interesting:** Integrating real-time motor control, analog signal processing, external interrupts, I2C digital-to-analog conversion, and offloaded high-level computer vision creates a complete embedded systems design challenge.

**Intended Purpose:** To develop an engaging, physical robotic toy platform that demonstrates clean bare-metal firmware design, noise-isolated power regulation, and multi-subsystem hardware integration.

## 3. System Block Diagram & Power Architecture
<img width="1242" height="1122" alt="block" src="block.jpeg" />

**Power Strategy:** A standard USB Power Bank delivers a main 5V supply that powers the ATmega328PB MCU, analog sensors, and low-power digital logic. High-current switching paths for the DC motors and punch solenoid are isolated by MOSFET on a separate 5V rail to prevent voltage dips and ground bounce on the analog sensing lines.

**Microcontroller:** ATmega328PB running bare-metal register-level C.

**Communication Protocols:**

**ADC:** 5x Sharp Analog IR sensors.

**PWM:** H-Bridge motor speed control, LED pulse modulation, and haptic motor drive.

**I2C:** MCP4725 DAC for streaming 8-bit PCM sound samples to the audio amplifier.

**External Interrupts / PCINT:** Low-latency triggers for the capacitive tail touch sensor and mode selection switch.

**UART:** Dual USART channels for receiving wireless commands from the ESP32 and vision vectors from the Raspberry Pi.

## 4. Design Sketches & Form Factor
<img width="1191" height="896" alt="sketch" src="sketch.jpeg" />
<img src="Pikachu Block Diagram.jpg" />

**Form Factor:** Compact 2-wheel differential drive rover with front and rear omnidirectional caster wheels, styled after Pikachu.

**Key Features:** Animated glowing red cheek LEDs, illuminated eye sockets, a front-mounted hinged punch arm mechanism, and a flexible touch-sensitive tail.

**Manufacturing & Fabrication:** Laser-cut acrylic base plates for structural rigidity, 3D-printed outer chassis housing and head components fabricated in the RPL/Tangen Hall facilities, and standard hand tools for mechanical assembly.

## 5. Software Requirements Specification (SRS)

| Requirement ID | Description | Validation Method |
|---|---|---|
| SRS-01 | The MCU shall sequentially sample all 5 analog IR sensors using ADC interrupts. | Measured via logic analyzer toggling a debug GPIO pin inside the ADC interrupt service routine. |
| SRS-02 | Upon detecting an obstacle within 15 cm in Default Mode, the MCU state machine shall simultaneously trigger jitter motion, LED pulsing, PCM sound output, and solenoid punching. | Measured using an oscilloscope capturing the IR sensor analog voltage drop against the motor/solenoid enable GPIO signals. |
| SRS-03 | Upon receiving an active-high signal on the tail touch interrupt pin, the MCU shall drive the haptic motor PWM output. | Timed via logic analyzer capture on the haptic driver control line. |
| SRS-04 | In Mode 2, when front IR readings indicate an obstacle closer than 10 cm, the navigation algorithm shall command a turn routine (stopping one wheel and driving the other) until the path clears. | Verified by observing motor driver PWM logic signals on an oscilloscope while placing barriers in front of the IR sensors. |
| SRS-05 | The audio subsystem shall stream 8-bit PCM audio buffer data over I2C to the external DAC during trigger events. | Verified by decoding I2C clock frequency and frame timing on a logic analyzer. |
| SRS-06 | The MCU shall parse incoming 8-byte UART telemetry packet frames from the Raspberry Pi or ESP32. | Measured via oscilloscope benchmarking GPIO high duration during UART packet decoding. |

## 6. Hardware Requirements Specification (HRS)

| Requirement ID | Description | Validation Method |
|---|---|---|
| HRS-01 | The 3.3V LDO regulator shall output 3.3V ± 0.1V under maximum logic/sensor load, maintaining peak-to-peak voltage ripple below 50 mV. | Measured using an oscilloscope set to AC coupling directly across the 3.3V decoupling capacitors. |
| HRS-02 | The analog IR distance sensors shall generate valid output voltages corresponding to obstacle distances from 5 cm to 30 cm. | Tested using a multimeter/oscilloscope to plot sensor analog output voltage against measured physical distance. |
| HRS-03 | The TB6612FNG motor driver shall supply at least 800 mA continuous current per channel at 5V without entering thermal shutdown. | Validated using an inline current meter while stalling the motors at full duty cycle for 30 seconds. |
| HRS-04 | The speaker amplification circuit shall produce clear audio playback. | Measured using a decibel meter positioned 30 cm away from the speaker during "Pika Pika" sound triggers. |
| HRS-05 | The solenoid MOSFET driver circuit shall safely pulse a 5V actuation surge current up to 1.5 A for 150 ms without thermal damage. | Verified by probing MOSFET drain voltage and current sense resistor with an oscilloscope. |
| HRS-06 | The capacitive tail touch sensor circuit shall transition to a logic high level (> 0.7 × VCC) within 100 ms of physical contact. | Verified using an oscilloscope probe on the capacitive sensor output signal during human touch. |



## 7. Bill of Materials (BOM)

The master component inventory is maintained on the course BOM sheet: [ESE 5190 Final Project BOM Google Sheet](https://docs.google.com/spreadsheets/d/1uE4_A4uOGikAzvlBDqJPYYxwfv06tDjYKbSEDIgm-YI/edit?usp=sharing)

| Component                                   | Category     | Description / Model                               | Interface          | Est. Cost              |
| :------------------------------------------ | :----------- | :------------------------------------------------ | :----------------- | :--------------------- |
| **ATmega328PB**                       | MCU          | Main Microcontroller Board                        | Register-level C   | Provided / $\$5.00$  |
| **USB Power Bank**                    | Power        | $5\text{ V}$ Output Power Bank                  | USB Power Rail     | Provided / $\$15.00$ |
| **AP2112K-3.3 LDO**                   | Power        | $3.3\text{ V}$ Voltage Regulator                | Power Regulation   | $\$1.50$             |
| **TB6612FNG**                         | Motor Driver | Dual H-Bridge Driver Module                       | PWM / GPIO         | $\$5.00$             |
| **N20 Gear Motors ($\times 2$)**    | Actuators    | $6\text{ V}$ $200\text{ RPM}$ Micro DC Motors | Motor Outputs      | $\$8.00$             |
| **Sharp GP2Y0A21YK0F ($\times 5$)** | Sensors      | Analog IR Distance Sensors                        | ADC Channels       | $\$25.00$            |
| **TTP223 Module**                     | Sensor       | Capacitive Touch Sensor                           | External Interrupt | $\$1.50$             |
| **Coin Vibration Motor**              | Actuator     | $3\text{ V}$ Haptic Motor                       | MOSFET / GPIO      | $\$2.00$             |
| **5V Push-Pull Solenoid**             | Actuator     | $5\text{ V}$ Solenoid for punching arm          | MOSFET / GPIO      | $\$6.00$             |
| **DFPlayer Mini**                     | Audio        | Audio breakout board                              | UART               | $\$1.50$             |
| **8-ohm 1W Speaker**                  | Audio        | Mini Enclosed Speaker                             | Amp Output         | $\$3.00$             |
| **Raspberry Pi + Camera**             | Offloader    | Pi Zero/3B + Camera Module                        | UART (USART1)      | Provided               |
| **ESP32 Feather**                     | Wireless     | Wi-Fi/BT Module (Pass-through bridge)             | UART (USART0)      | Provided / $\$8.00$  |
| **PAM8302 Audio**                     | Audio        | I2C based Audio module                            | I2C                | $\$4.00$             |

## 8. Final Demo Goals

**Setup:** Tabletop enclosure setup in Detkin Lab during demo day.

**Demonstration Execution:**

**Default Mode:** Show 5-side proximity detection triggering simultaneous jittering movements, eye/cheek LED animation, PCM "Pika Pika" sound playback over I2C, and single solenoid punch actuation. Demonstrate touching the tail to trigger haptic vibration.

**Mode 2:** Toggle the physical switch to enter line and wall-following mode. Demonstrate autonomous obstacle avoidance and dynamic turning routines driven by the analog IR sensors.

**Mode 3 / Advanced:** Demonstrate face tracking via the Raspberry Pi camera module, streaming navigation vectors over UART to drive toward the user and trigger Default Mode reactions upon reaching close range.

**Constraints:** Requires a flat surface with elevated borders, stable ambient lighting for camera face detection, and battery charge management across the 60-minute evaluation period.

## 9. Sprint Planning & Work Distribution

### Team Work Distribution

We will do all the work together during lab hours and on Wednesdays after class. Charu will be the designated software manager, Prabhmeet will be the integration manager and Sujal will be the hardware manager. The details of these roles will be mentioned in our Sprints.

### Milestone Schedule

**Sprint 1 (Nov 13):** Power regulation verified on bench; bare-metal motor PWM and ADC IR reading operational; basic I2C audio streaming verified on DAC test board.

**Sprint 2 (Nov 20):** Chassis assembly completed; Default Mode parallel state machine integrated with touch interrupt and solenoid drivers; Mode 2 turning logic validated.

**MVP Demo (Nov 20):** Fully assembled rover capable of autonomous motion, obstacle avoidance via IR feedback, touch response, and audio/visual output.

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
<img src="stl.jpeg" />
<img src="stl-new.jpeg" />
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

Observations & Debugging Notes: During initial bring-up, the speaker produced no sound even though the LED blinked for the full response window. Toggling the external 5V line on VIN produced a speaker pop, confirming the amplifier and speaker were functional and isolating the issue to the MCU-to-amp signal path.  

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

## MVP Demo

## Final Report

Don't forget to make the GitHub pages public website!
If you’ve never made a GitHub pages website before, you can follow this webpage (though, substitute your final project repository for the GitHub username one in the quickstart guide):  [https://docs.github.com/en/pages/quickstart](https://docs.github.com/en/pages/quickstart)

### 1. Video

### 2. Images

### 3. Results

#### 3.1 Software Requirements Specification (SRS) Results

| ID     | Description                                                                                               | Validation Outcome                                                                          |
| ------ | --------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| SRS-01 | The IMU 3-axis acceleration will be measured with 16-bit depth every 100 milliseconds +/-10 milliseconds. | Confirmed, logged output from the MCU is saved to "validation" folder in GitHub repository. |

#### 3.2 Hardware Requirements Specification (HRS) Results

| ID     | Description                                                                                                                        | Validation Outcome                                                                                                      |
| ------ | ---------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| HRS-01 | A distance sensor shall be used for obstacle detection. The sensor shall detect obstacles at a maximum distance of at least 10 cm. | Confirmed, sensed obstacles up to 15cm. Video in "validation" folder, shows tape measure and logged output to terminal. |
|        |                                                                                                                                    |                                                                                                                         |

### 4. Conclusion


## References

