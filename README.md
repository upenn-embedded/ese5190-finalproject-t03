# Final Project

**Team Number:*3*

**Team Name: Power Rangers**

| Team Member Name | Email Address       |
|------------------|---------------------|
| Charu Shah         |    charu26@engineering.upenn.edu        |
| Prabhmeet Singh Chilana        |   prabhm@engineering.upenn.edu         |
| Sujal Makwana         |    sujalm@engineering.upenn.edu        |

**GitHub Repository URL:https://github.com/upenn-embedded/power_rangers.git**

**GitHub Pages Website URL:** [for final submission]*

## Final Project Proposal

# ⚡ Pikachu Battlebot

An interactive, multi-modal autonomous rover built around the **ATmega328PB** using **bare-metal C**.

The Pikachu Battlebot combines autonomous navigation, obstacle detection, touch interaction, animated LEDs, sound effects, haptic feedback, a punching mechanism, wireless control, and optional Raspberry Pi–based computer vision in a Pikachu-inspired robotic platform.

---

## 📌 Project Overview

Standard robotic toys often have limited real-time interaction and autonomy. The Pikachu Battlebot is designed to demonstrate how multiple embedded systems concepts can be integrated into one engaging physical platform.

The project combines:

- Bare-metal ATmega328PB firmware
- Analog sensing
- Interrupt-driven control
- PWM motor and actuator control
- Autonomous navigation
- Audio playback
- Touch interaction
- UART communication
- Wireless mode selection
- Raspberry Pi computer-vision offloading
- Multi-modal reactions using movement, light, sound, haptics, and physical actuation

The result is a smart toy that can **sense, move, react, navigate, and interact with its environment**.

---

## 🎮 Operating Modes

The Battlebot supports three main operating modes.

### Mode 1 — Interactive / Excitation Mode

This is Pikachu's primary reactive mode.

Five IR sensors monitor the surrounding environment. When an object approaches within approximately **15 cm**, Pikachu reacts through multiple outputs:

- Jittering movement
- Pulsing eye and cheek LEDs
- "Pika Pika" audio
- Single-shot punch actuation

The tail provides an additional physical interaction. Touching the capacitive tail sensor triggers the haptic vibration motor.

### Mode 2 — Autonomous Navigation

In autonomous mode, Pikachu uses its IR sensors for wall following and obstacle avoidance.

When the front sensors detect an obstacle within approximately **10 cm**, the robot executes a turning routine by independently controlling its two drive motors until the path becomes clear.

The objective is to demonstrate closed-loop navigation using analog environmental feedback.

### Mode 3 — Vision-Based Face Tracking

The advanced mode adds a **Raspberry Pi + camera** for computer vision.

OpenCV performs face detection on the Raspberry Pi and generates navigation information describing the detected face's position.

The Raspberry Pi sends command packets to the ATmega328PB over UART.

The ATmega328PB remains responsible for:

- Motor control
- Navigation decisions
- State-machine execution
- Actuator control
- Interactive reactions

Once Pikachu approaches the user, it transitions into its interactive reaction behavior.

---

## 🧠 System Architecture

```text
                         +----------------------+
                         |    USB Power Bank    |
                         |        5 V           |
                         +----------+-----------+
                                    |
                +-------------------+-------------------+
                |                                       |
                v                                       v
        +---------------+                       +---------------+
        | Logic / Sensor|                       | High-Current  |
        | Power Rail    |                       | Power Rail    |
        +-------+-------+                       +-------+-------+
                |                                       |
                v                                       |
        +---------------+                               |
        | ATmega328PB   |<------------------------------+
        | Main MCU      |
        +-------+-------+
                |
      +---------+----------+----------+----------+
      |                    |          |          |
      v                    v          v          v
  IR Sensors          Motor Driver   LEDs     Actuators
    x5                 TB6612FNG              + Haptics
      |                    |
      |                    v
     ADC              N20 Motors x2

        +--------------------------------------+
        |              Communication           |
        +--------------------------------------+
             |              |             |
             v              v             v
          Audio         Raspberry Pi     ESP32
          Module        + Camera         Feather
             |              |             |
           UART           UART          UART
```

---

## 🔋 Power Architecture

The system is powered using a standard **5 V USB power bank**.

The power architecture separates sensitive logic and sensing circuitry from high-current switching loads.

### Logic and Sensor Power

The regulated supply powers:

- ATmega328PB
- IR sensors
- Capacitive touch sensor
- Low-power digital circuitry

A **3.3 V AP2112K LDO** is included where 3.3 V regulation is required.

### High-Current Loads

Separate switching paths are used for:

- DC drive motors
- Punching solenoid
- Haptic motor

MOSFET-based switching and appropriate decoupling help prevent motor and solenoid transients from disturbing analog sensor measurements or MCU operation.

---

## 🔌 Interfaces

| Interface | Purpose |
|---|---|
| **ADC** | Five Sharp analog IR proximity sensors |
| **PWM** | Motor speed, LED animation, and haptic motor control |
| **External Interrupt / PCINT** | Tail touch sensor and mode selection |
| **UART** | Raspberry Pi and ESP32 communication |
| **GPIO** | Solenoid, LEDs, motor direction, and control signals |

---

## 🛠 Hardware

### Main Controller

**ATmega328PB**

The ATmega328PB serves as the central controller and runs register-level bare-metal C firmware.

### Sensors

**5 × Sharp GP2Y0A21YK0F IR Sensors**

Used for:

- Proximity detection
- Obstacle detection
- Wall following
- Autonomous navigation

**TTP223 Capacitive Touch Sensor**

Integrated into Pikachu's tail to provide touch interaction.

### Motion

**2 × N20 6 V 200 RPM Gear Motors**

Configured as a two-wheel differential-drive system.

**TB6612FNG Dual H-Bridge**

Controls motor:

- Direction
- Speed
- Turning
- Jitter animations

### Interaction

**Coin Vibration Motor**

Provides haptic feedback when Pikachu's tail is touched.

**5 V Push-Pull Solenoid**

Drives the front-mounted punching mechanism.

**Eye and Cheek LEDs**

Provide animated visual feedback during interactions.

### Audio

A small speaker and audio playback subsystem provide Pikachu sound effects, including the primary **"Pika Pika"** reaction.

### Advanced Hardware

**Raspberry Pi + Camera**

Performs OpenCV-based face detection and sends navigation information to the MCU.

**ESP32 Feather**

Acts only as a wireless communication bridge and does not execute the primary robot application logic.

---

## 💻 Firmware Architecture

The ATmega328PB firmware is implemented in **bare-metal C** using direct register-level peripheral configuration.

The firmware integrates:

```text
Initialization
     |
     v
+-------------------+
| Peripheral Setup  |
+-------------------+
     |
     +---- ADC
     +---- PWM
     +---- UART
     +---- GPIO
     +---- Interrupts
     |
     v
+-------------------+
| Main State Machine|
+-------------------+
     |
     +---- Mode 1: Interactive
     |
     +---- Mode 2: Navigation
     |
     +---- Mode 3: Vision Tracking
```

Time-critical sensing and communication operations are handled using interrupts, while higher-level robot behavior is coordinated through state machines.

---

# 📋 Software Requirements Specification

| ID | Requirement | Validation |
|---|---|---|
| **SRS-01** | MCU sequentially samples all five analog IR sensors using ADC interrupts. | Toggle debug GPIO inside ADC ISR and measure using logic analyzer. |
| **SRS-02** | Obstacle detection within 15 cm in Default Mode triggers movement, LEDs, audio, and punching. | Compare IR voltage and actuator GPIO signals using oscilloscope. |
| **SRS-03** | Tail touch signal triggers haptic motor PWM. | Capture haptic control line using logic analyzer. |
| **SRS-04** | Front obstacle within 10 cm in Mode 2 triggers turning until path clears. | Observe motor PWM signals while introducing obstacles. |
| **SRS-05** | Audio subsystem plays stored audio during trigger events. | Capture and verify communication/control timing. |
| **SRS-06** | MCU parses incoming 8-byte telemetry/command packets from Raspberry Pi or ESP32. | Benchmark packet decoding using GPIO timing and oscilloscope. |

---

# ⚙️ Hardware Requirements Specification

| ID | Requirement | Validation |
|---|---|---|
| **HRS-01** | 3.3 V regulator outputs **3.3 V ± 0.1 V**, with ripple below **50 mV p-p**. | Oscilloscope measurement across decoupling capacitors. |
| **HRS-02** | IR sensors produce usable outputs for approximately **5–30 cm** obstacle distances. | Plot sensor voltage against physical distance. |
| **HRS-03** | TB6612FNG supplies required motor current without thermal shutdown. | Monitor motor current and driver temperature under controlled load testing. |
| **HRS-04** | Speaker subsystem produces clear audible playback. | Playback test with sound-level measurement at 30 cm. |
| **HRS-05** | Solenoid MOSFET driver safely handles approximately **1.5 A for a 150 ms pulse**. | Measure drain voltage and current-sense signal using oscilloscope. |
| **HRS-06** | Tail sensor reaches valid logic HIGH within **100 ms** of touch. | Measure sensor output using oscilloscope. |

---

# 🧾 Bill of Materials

| Component | Category | Description | Interface | Est. Cost |
|---|---|---|---|---:|
| ATmega328PB | MCU | Main microcontroller | Register-level C | Provided / $5 |
| USB Power Bank | Power | 5 V supply | USB | Provided / $15 |
| AP2112K-3.3 | Power | 3.3 V LDO | Power | $1.50 |
| TB6612FNG | Motor Driver | Dual H-Bridge | PWM/GPIO | $5 |
| N20 Motors ×2 | Actuator | 6 V, 200 RPM | Motor Driver | $8 |
| Sharp GP2Y0A21YK0F ×5 | Sensor | Analog IR distance | ADC | $25 |
| TTP223 | Sensor | Capacitive touch | Interrupt | $1.50 |
| Coin Vibration Motor | Actuator | Tail haptic feedback | MOSFET/PWM | $2 |
| 5 V Solenoid | Actuator | Punch mechanism | MOSFET/GPIO | $6 |
| DFPlayer Mini | Audio | Audio playback module | UART | $1.50 |
| 8 Ω 1 W Speaker | Audio | Mini speaker | Audio Output | $3 |
| Raspberry Pi + Camera | Offloader | Face tracking | UART | Provided |
| ESP32 Feather | Wireless | Wireless pass-through | UART | Provided / $8 |

The master component inventory is maintained in the course **ESE 5190 Final Project BOM Google Sheet**.

---

# 🤖 Mechanical Design

The robot uses a compact **two-wheel differential-drive rover** architecture styled after Pikachu.

### Chassis

- Laser-cut acrylic structural base plates
- 3D-printed Pikachu exterior
- 3D-printed head components
- Front and rear omnidirectional caster wheels
- Two independently driven N20 motors

### Interactive Elements

- Illuminated eyes
- Animated red cheek LEDs
- Flexible touch-sensitive tail
- Front-mounted hinged punching arm
- Internal vibration motor
- Speaker for Pikachu audio

Mechanical components will be fabricated using the **RPL/Tangen Hall facilities** and assembled using standard hand tools.

---

# 👁 Advanced Feature 1 — Vision-Based Face Tracking

The Raspberry Pi performs high-level image processing using an attached camera and lightweight OpenCV face detection.

```text
Camera
   |
   v
Raspberry Pi
   |
Face Detection
   |
Position / Navigation Vector
   |
   | UART
   v
ATmega328PB
   |
Motor Control
   |
   v
Pikachu follows user
```

The Pi sends **8-byte command packets** to the MCU.

The ATmega328PB parses these commands and independently controls the left and right motor speeds to center and approach the detected user.

The Raspberry Pi therefore acts as a computational offloader rather than replacing the MCU's embedded control logic.

---

# 📡 Advanced Feature 2 — Wireless Mode Selection

An **Adafruit ESP32 Feather** acts as a wireless pass-through bridge.

```text
Phone / Web Interface
        |
   Wi-Fi / Bluetooth
        |
        v
      ESP32
        |
       UART
        |
        v
   ATmega328PB
        |
        v
  State Machine
```

The ESP32 receives wireless commands and forwards raw mode-selection information to the ATmega328PB.

The ATmega328PB remains responsible for the robot's application logic and state-machine execution.

---

# 🧪 Final Demo

The final system will be demonstrated in a tabletop enclosure in **Detkin Lab**.

### Interactive Mode

The demonstration will show:

- Five-direction proximity sensing
- Jittering reaction
- Animated eyes and cheeks
- Pikachu audio
- Single punch actuation
- Tail-touch haptic feedback

### Autonomous Mode

The robot will:

- Navigate autonomously
- Detect nearby obstacles
- Execute turning routines
- Follow environmental boundaries using IR feedback

### Vision Mode

The Raspberry Pi camera will:

1. Detect the user's face.
2. Determine its position relative to the camera.
3. Send navigation commands to the ATmega328PB.
4. Allow the MCU to drive Pikachu toward the user.
5. Trigger interactive behavior at close range.

---

# 📅 Development Schedule

## Sprint 1 — November 13

Goals:

- Power regulation verified
- Bare-metal motor PWM operational
- ADC-based IR sensing operational
- Initial audio subsystem verified

## Sprint 2 — November 20

Goals:

- Chassis assembled
- Default Mode state machine integrated
- Tail-touch interrupt integrated
- Solenoid driver integrated
- Mode 2 navigation and turning validated

## MVP Demo — November 20

The minimum viable system should demonstrate:

- Autonomous movement
- IR-based obstacle detection
- Obstacle avoidance
- Touch interaction
- Audio output
- LED feedback
- Physical actuation

---

# 👥 Team Work Distribution

Development will be performed collaboratively during:

- Scheduled laboratory hours
- Wednesdays after class

Team members will work together across firmware, electronics, mechanical fabrication, integration, and testing.

---

# 🎯 Final Goal

The Pikachu Battlebot is intended to be more than a rover with a Pikachu shell. The goal is to create a robot that **feels responsive and alive**.

By combining sensing, motion, light, sound, touch, physical actuation, autonomous navigation, and computer vision, the project demonstrates how embedded hardware and firmware can transform a familiar character into an interactive robotic system.

**Gotta sense 'em all. ⚡**

**This is the end of the Project Proposal section. The remaining sections will be filled out based on the milestone schedule.**

## Sprint Review #1

### Last week's progress

### Current state of project

### Next week's plan

## Sprint Review #2

### Last week's progress

### Current state of project

### Next week's plan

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

