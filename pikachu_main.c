/*
 * pikachu_main.c
 * Bare-Metal AVR C Firmware for ATmega328PB Xplained Mini (16 MHz)
 *
 * Peripherals (All previous GPIO assignments preserved + Audio added on D1):
 *   - PAM8302 Audio Amplifier (via RC filter: 10k series to A+, 2.2k & 10nF to GND)
 *       Audio PWM Out -> PD1 (D1  / OC4A - Timer4 8-bit Fast PWM @ 62.5 kHz)
 *   - TB6612FNG Dual Motor Driver (STBY tied to 5V VCC, VM = 12V)
 *       PWMA -> PB1 (D9  / OC1A)
 *       PWMB -> PB2 (D10 / OC1B)
 *       AIN1 -> PD2 (D2),  AIN2 -> PD3 (D3)   [Left Motor]
 *       BIN1 -> PD4 (D4),  BIN2 -> PD5 (D5)   [Right Motor]
 *   - 4x LM393 IR Obstacle Sensors (Digital OUT, active-LOW by default)
 *       Front IR -> PC1 (A1)
 *       Left IR  -> PC2 (A2)
 *       Right IR -> PC3 (A3)
 *       Back IR  -> PC4 (A4)
 *   - Capacitive Touch Tail Wire (CVD using internal ADC)
 *       Sense Wire -> PC0 (A0)
 *       CVD Charge -> PC5 (A5)  [Leave A5 unconnected externally!]
 *   - Actuators (Low-side NMOS drivers)
 *       Solenoid Gate        -> PD7 (D7)  [Mode 1 ONLY: plays audio FIRST, then punches]
 *       Vibration Motor Gate -> PB0 (D8)  [Active on tail touch in Mode 1 & Mode 2]
 *   - 2x Cheek/Eye LEDs
 *       LED 1 -> PD6 (D6)
 *       LED 2 -> PB3 (D11)
 *   - Mode Toggle Push-Button (Mode 1 Stationary <-> Mode 2 Roomba Avoidance)
 *       External Button -> PB4 (D12) to GND (internal pull-up enabled)
 *       Onboard SW0     -> PB7       to GND (internal pull-up enabled)
 *       Onboard LED0    -> PB5 (D13)        (Mode / Touch diagnostic LED)
 */

#define F_CPU 16000000UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>
#include "pikahappy.h"

/* ===================== PIN DEFINITIONS ===================== */

// PAM8302 Audio PWM output pin (Port D - Timer4 OC4A)
#define AUDIO_PWM_PIN       PD1     // Arduino D1  (OC4A - 8-bit PCM Audio Out)

// TB6612FNG PWM pins (Port B - Timer1)
#define PWMA_PIN            PB1     // Arduino D9  (OC1A - Left Motor Speed)
#define PWMB_PIN            PB2     // Arduino D10 (OC1B - Right Motor Speed)

// TB6612FNG Direction pins (Port D)
#define AIN1_PIN            PD2     // Arduino D2  (Left Motor Dir 1)
#define AIN2_PIN            PD3     // Arduino D3  (Left Motor Dir 2)
#define BIN1_PIN            PD4     // Arduino D4  (Right Motor Dir 1)
#define BIN2_PIN            PD5     // Arduino D5  (Right Motor Dir 2)

// LM393 IR Sensor Digital OUT pins (Port C)
#define IR_FRONT_PIN        PC1     // Arduino A1
#define IR_LEFT_PIN         PC2     // Arduino A2
#define IR_RIGHT_PIN        PC3     // Arduino A3
#define IR_BACK_PIN         PC4     // Arduino A4

// Standard LM393 IR modules pull OUT LOW (0) when an obstacle is detected.
// Set to 0 if your modules output HIGH when an obstacle is detected.
#define IR_ACTIVE_LOW       1

// Capacitive Touch CVD pins (Port C)
#define TOUCH_SENSE_PIN     PC0     // Arduino A0 (Tail wire)
#define TOUCH_REF_PIN       PC5     // Arduino A5 (Leave unconnected externally)

// NMOS Gate pins & LEDs
#define SOLENOID_PIN        PD7     // Arduino D7  (Solenoid NMOS Gate)
#define VIBRATION_PIN       PB0     // Arduino D8  (Vibration Motor NMOS Gate)
#define LED1_PIN            PD6     // Arduino D6  (LED 1)
#define LED2_PIN            PB3     // Arduino D11 (LED 2)
#define MODE_LED_PIN        PB5     // Arduino D13 (Xplained Mini LED0: Mode Indicator)

// Mode Push-Button pins (active-LOW with internal pull-up)
#define MODE_BTN_EXT_PIN    PB4     // Arduino D12 (External button to GND)
#define MODE_BTN_SW0_PIN    PB7     // Xplained Mini onboard SW0 button

/* ===================== TUNABLE PARAMETERS ===================== */

// Motor PWM duty limits (0..255).
// With VM = 12V and 6V motors, keep <= 120 (~5.6V effective max) to protect windings.
#define DRIVE_SPEED         110     // Forward cruise PWM (~5.2V effective)
#define BACKUP_SPEED        100     // Reverse PWM (~4.7V effective)
#define TURN_SPEED          110     // Differential pivot PWM (~5.2V effective)

// Capacitive touch sensitivity (ADC counts below baseline)
#define TOUCH_THRESHOLD     15

// Mode 1 Audio -> Solenoid sequence parameters
// pikahappy.h is 14,400 samples @ 16 kHz = 900 ms per loop.
// Increase AUDIO_PLAY_LOOPS to 2 or 3 if you want multiple "Pika" repeats before punching.
#define AUDIO_PLAY_LOOPS     1      // Number of times to play clip before punching
#define AUDIO_PAUSE_MS       20     // Silence gap at end of clip (ms)
#define SILENCE_SAMPLES      ((PIKACHU_HAPPY_SAMPLE_RATE / 1000) * AUDIO_PAUSE_MS)

#define SOLENOID_PULSE_MS    100    // Crisp punch duration right after audio finishes (ms)
#define SOLENOID_COOLDOWN_MS 1000   // Minimum rest time after punch before re-triggering (ms)
#define LED_HOLD_MS          300    // Keep LEDs lit briefly after punch completes (ms)

// Mode 2 Roomba Obstacle Avoidance timings (ms)
#define BRAKE_PAUSE_MS       80     // Short pause before reversing motor polarity
#define BACKUP_TIME_MS       300    // Reverse duration when front is blocked
#define PIVOT_90_MS          380    // Standard pivot duration (~100-120 deg bounce)
#define PIVOT_180_MS         680    // Corner / dead-end U-turn pivot duration
#define SIDE_AVOID_MS        220    // Quick steer-away duration for side IR grazing

// Button debounce time (ms)
#define DEBOUNCE_MS          40

/* ===================== STATE DEFINITIONS ===================== */

typedef enum {
    MODE_1_STATIONARY = 0,
    MODE_2_AVOIDANCE  = 1
} robot_mode_t;

typedef enum {
    M1_IDLE = 0,
    M1_PLAYING_AUDIO,
    M1_PUNCHING,
    M1_COOLDOWN
} mode1_state_t;

typedef enum {
    NAV_STARTUP_WAIT = 0,
    NAV_FORWARD,
    NAV_BRAKE_BEFORE_BACK,
    NAV_BACK_UP,
    NAV_BRAKE_BEFORE_TURN,
    NAV_PIVOT_LEFT,
    NAV_PIVOT_RIGHT,
    NAV_BRAKE_AFTER_TURN
} nav_state_t;

/* ===================== 1 kHz SYSTEM TICK (Timer0) ===================== */

static volatile uint32_t g_millis = 0;

ISR(TIMER0_COMPA_vect) {
    g_millis++;
}

static uint32_t millis_now(void) {
    uint32_t m;
    uint8_t sreg = SREG;
    cli();
    m = g_millis;
    SREG = sreg;
    return m;
}

static void timer0_millis_init(void) {
    PRR0 &= ~(1 << PRTIM0);
    // CTC mode (WGM01 = 1), Prescaler = 64 -> 16 MHz / 64 = 250 kHz
    // OCR0A = 249 -> 250 ticks = 1.000 ms (1 kHz)
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = 249;
    TIMSK0 = (1 << OCIE0A);
}

/* ===================== 16 kHz PCM AUDIO ENGINE (Timer3 + Timer4) ===================== */

static volatile uint16_t g_audio_sample_idx = 0;
static volatile uint8_t  g_audio_loops_left = 0;
static volatile bool     g_audio_playing    = false;

// Fires at 16,000 Hz during Mode 1 audio playback
ISR(TIMER3_COMPA_vect) {
    uint16_t idx = g_audio_sample_idx;
    uint8_t pwm  = 128; // Neutral mid-rail silence (0x80)

    if (idx < PIKACHU_HAPPY_NUM_SAMPLES) {
        pwm = pgm_read_byte(&PIKACHU_HAPPY_DATA[idx]);
    }

    OCR4A = pwm; // Output 8-bit PCM sample on PD1 (D1 / OC4A)

    idx++;
    if (idx >= (PIKACHU_HAPPY_NUM_SAMPLES + SILENCE_SAMPLES)) {
        idx = 0;
        if (g_audio_loops_left > 1) {
            g_audio_loops_left--;
        } else {
            g_audio_loops_left = 0;
            g_audio_playing    = false;
            OCR4A              = 128;
            TIMSK3 &= ~(1 << OCIE3A); // Stop audio ISR when finished
        }
    }
    g_audio_sample_idx = idx;
}

static void audio_init(void) {
    // Power on Timer3 (sample rate ISR) and Timer4 (PWM carrier on PD1 / OC4A)
    PRR1 &= ~((1 << PRTIM3) | (1 << PRTIM4));

    // Set PD1 (D1 / OC4A) as output
    DDRD |= (1 << AUDIO_PWM_PIN);

    // Timer4: 8-bit Fast PWM (WGM43:0 = 0b0101), non-inverting OC4A, prescaler = 1 (62.5 kHz)
    TCCR4A = (1 << COM4A1) | (1 << WGM40);
    TCCR4B = (1 << WGM42)  | (1 << CS40);
    OCR4A  = 128; // Idle mid-rail silence (0x80)

    // Timer3: CTC mode (WGM32 = 1), prescaler = 1 -> 16,000 Hz sample rate
    TCCR3A = 0;
    TCCR3B = (1 << WGM32) | (1 << CS30);
    OCR3A  = (F_CPU / PIKACHU_HAPPY_SAMPLE_RATE) - 1; // 999 @ 16 MHz
    TIMSK3 &= ~(1 << OCIE3A);
}

static void audio_start(uint8_t loops) {
    if (loops == 0) loops = 1;
    TIMSK3 &= ~(1 << OCIE3A);
    g_audio_sample_idx = 0;
    g_audio_loops_left = loops;
    g_audio_playing    = true;
    TCNT3  = 0;
    TIMSK3 |= (1 << OCIE3A);
}

static void audio_stop(void) {
    TIMSK3 &= ~(1 << OCIE3A);
    g_audio_playing    = false;
    g_audio_loops_left = 0;
    g_audio_sample_idx = 0;
    OCR4A = 128; // Return to silent mid-rail
}

/* ===================== TB6612FNG MOTOR DRIVER ===================== */

static void motors_init(void) {
    DDRB |= (1 << PWMA_PIN) | (1 << PWMB_PIN);
    DDRD |= (1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN);

    // Hold IN1=0, IN2=0 (Coast/High-Z) since STBY is tied to VCC
    PORTD &= ~((1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN));

    // Timer1: 8-bit Fast PWM (WGM13:0 = 0b0101), non-inverting OC1A & OC1B
    // Prescaler = 8 -> 16 MHz / (8 * 256) = ~7.81 kHz PWM
    PRR0 &= ~(1 << PRTIM1);
    TCCR1A = (1 << COM1A1) | (1 << COM1B1) | (1 << WGM10);
    TCCR1B = (1 << WGM12)  | (1 << CS11);
    OCR1A  = 0;
    OCR1B  = 0;
}

static void motors_coast_stop(void) {
    OCR1A = 0;
    OCR1B = 0;
    PORTD &= ~((1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN));
}

static void motors_short_brake(void) {
    OCR1A = 0;
    OCR1B = 0;
    // AIN1=1, AIN2=1, BIN1=1, BIN2=1 engages TB6612FNG low-side short brake
    PORTD |= (1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN);
}

static void motors_forward(uint8_t left_pwm, uint8_t right_pwm) {
    // Left FWD (AIN1=1, AIN2=0), Right FWD (BIN1=1, BIN2=0)
    PORTD = (PORTD & ~((1 << AIN2_PIN) | (1 << BIN2_PIN)))
          | (1 << AIN1_PIN) | (1 << BIN1_PIN);
    OCR1A = left_pwm;
    OCR1B = right_pwm;
}

static void motors_reverse(uint8_t left_pwm, uint8_t right_pwm) {
    // Left REV (AIN1=0, AIN2=1), Right REV (BIN1=0, BIN2=1)
    PORTD = (PORTD & ~((1 << AIN1_PIN) | (1 << BIN1_PIN)))
          | (1 << AIN2_PIN) | (1 << BIN2_PIN);
    OCR1A = left_pwm;
    OCR1B = right_pwm;
}

static void motors_pivot_left(uint8_t speed) {
    // Differential zero-radius turn left: Left REV, Right FWD
    PORTD = (PORTD & ~((1 << AIN1_PIN) | (1 << BIN2_PIN)))
          | (1 << AIN2_PIN) | (1 << BIN1_PIN);
    OCR1A = speed;
    OCR1B = speed;
}

static void motors_pivot_right(uint8_t speed) {
    // Differential zero-radius turn right: Left FWD, Right REV
    PORTD = (PORTD & ~((1 << AIN2_PIN) | (1 << BIN1_PIN)))
          | (1 << AIN1_PIN) | (1 << BIN2_PIN);
    OCR1A = speed;
    OCR1B = speed;
}

/* ===================== IR SENSORS & GPIO ===================== */

static void io_peripherals_init(void) {
    // Outputs: Solenoid (PD7), LED1 (PD6), Vibration (PB0), LED2 (PB3), Mode LED (PB5)
    DDRD |= (1 << SOLENOID_PIN) | (1 << LED1_PIN);
    DDRB |= (1 << VIBRATION_PIN) | (1 << LED2_PIN) | (1 << MODE_LED_PIN);

    // Ensure all actuators and LEDs start OFF immediately
    PORTD &= ~((1 << SOLENOID_PIN) | (1 << LED1_PIN));
    PORTB &= ~((1 << VIBRATION_PIN) | (1 << LED2_PIN) | (1 << MODE_LED_PIN));

    // Inputs: 4x LM393 IR sensors on PC1..PC4 with weak pull-ups enabled
    DDRC  &= ~((1 << IR_FRONT_PIN) | (1 << IR_LEFT_PIN) | (1 << IR_RIGHT_PIN) | (1 << IR_BACK_PIN));
    PORTC |=  ((1 << IR_FRONT_PIN) | (1 << IR_LEFT_PIN) | (1 << IR_RIGHT_PIN) | (1 << IR_BACK_PIN));

    // Inputs: External mode button (PB4) and onboard Xplained Mini SW0 (PB7) with internal pull-ups
    DDRB  &= ~((1 << MODE_BTN_EXT_PIN) | (1 << MODE_BTN_SW0_PIN));
    PORTB |=  ((1 << MODE_BTN_EXT_PIN) | (1 << MODE_BTN_SW0_PIN));
}

static inline bool ir_detected(uint8_t pc_pin) {
#if IR_ACTIVE_LOW
    return (PINC & (1 << pc_pin)) == 0;
#else
    return (PINC & (1 << pc_pin)) != 0;
#endif
}

static inline void leds_set(bool on) {
    if (on) {
        PORTD |= (1 << LED1_PIN);
        PORTB |= (1 << LED2_PIN);
    } else {
        PORTD &= ~(1 << LED1_PIN);
        PORTB &= ~(1 << LED2_PIN);
    }
}

static inline void solenoid_set(bool on) {
    if (on) {
        PORTD |= (1 << SOLENOID_PIN);
    } else {
        PORTD &= ~(1 << SOLENOID_PIN);
    }
}

static inline void vibration_set(bool on) {
    if (on) {
        PORTB |= (1 << VIBRATION_PIN);
    } else {
        PORTB &= ~(1 << VIBRATION_PIN);
    }
}

static inline bool mode_button_raw_pressed(void) {
    // Active-LOW on either external button (PB4 / D12) or onboard SW0 (PB7)
    return ((PINB & (1 << MODE_BTN_EXT_PIN)) == 0) ||
           ((PINB & (1 << MODE_BTN_SW0_PIN)) == 0);
}

/* ===================== CAPACITIVE TOUCH (CVD ON ADC0) ===================== */

static void touch_adc_init(void) {
    PRR0  &= ~(1 << PRADC);
    DIDR0 |= (1 << ADC0D);
    // Enable ADC, prescaler = 128 -> 16 MHz / 128 = 125 kHz ADC clock
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
}

static uint16_t read_touch_cvd(void) {
    // 1. Discharge external touch wire on PC0 to GND
    DDRC  |=  (1 << TOUCH_SENSE_PIN);
    PORTC &= ~(1 << TOUCH_SENSE_PIN);
    _delay_us(10);

    // 2. Pre-charge internal ADC S&H capacitor to VCC via PC5 (ADC5)
    DDRC  |= (1 << TOUCH_REF_PIN);
    PORTC |= (1 << TOUCH_REF_PIN);
    ADMUX  = (1 << REFS0) | 5;
    _delay_us(10);

    // 3. Critical <1 us charge-share window (protect from ISRs without delaying 16 kHz audio)
    uint8_t sreg = SREG;
    cli();
    DDRC  &= ~(1 << TOUCH_SENSE_PIN);
    PORTC &= ~(1 << TOUCH_SENSE_PIN);
    ADMUX  = (1 << REFS0) | 0;
    ADCSRA |= (1 << ADSC);
    SREG = sreg;

    // 4. Wait for 10-bit conversion
    while (ADCSRA & (1 << ADSC));
    return ADC;
}

static uint16_t read_touch_filtered(void) {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 16; i++) {
        sum += read_touch_cvd();
    }
    return (uint16_t)(sum >> 4);
}

/* ===================== MAIN APPLICATION ===================== */

int main(void) {
    // Guarantee full 16 MHz operation even if CKDIV8 fuse is programmed
    CLKPR = (1 << CLKPCE);
    CLKPR = 0;

    io_peripherals_init();
    motors_init();
    audio_init();
    touch_adc_init();
    timer0_millis_init();
    sei();

    // Let power rails settle before calibrating capacitive touch baseline
    _delay_ms(200);
    uint16_t touch_baseline = read_touch_filtered();

    // Mode & button debounce state
    robot_mode_t mode = MODE_1_STATIONARY;
    bool btn_stable = false;
    bool btn_last_raw = false;
    uint32_t btn_debounce_ts = 0;

    // Touch polling & slow baseline drift timers
    uint32_t last_touch_ms = 0;
    uint32_t last_drift_ms = 0;

    // Mode 1 state machine (Audio FIRST -> Solenoid PUNCH -> Cooldown)
    mode1_state_t m1_state = M1_IDLE;
    uint32_t m1_timer_ms = 0;
    uint32_t led_off_deadline_ms = 0;

    // Mode 2 Roomba navigation state variables
    nav_state_t nav_state = NAV_STARTUP_WAIT;
    uint32_t nav_timer_ms = 0;
    uint16_t planned_turn_ms = PIVOT_90_MS;
    bool next_turn_left = false;    // Alternates bounce direction when flat wall is ahead

    while (1) {
        uint32_t now = millis_now();

        /* -----------------------------------------------------------
         * 1. Debounced Push-Button Mode Toggle (Mode 1 <-> Mode 2)
         * ----------------------------------------------------------- */
        bool raw_pressed = mode_button_raw_pressed();
        if (raw_pressed != btn_last_raw) {
            btn_last_raw = raw_pressed;
            btn_debounce_ts = now;
        }
        if ((now - btn_debounce_ts) >= DEBOUNCE_MS && raw_pressed != btn_stable) {
            btn_stable = raw_pressed;
            if (btn_stable) { // Falling edge (button pressed)
                if (mode == MODE_1_STATIONARY) {
                    mode = MODE_2_AVOIDANCE;
                    // Abort any active Mode 1 audio/punch before moving
                    audio_stop();
                    m1_state = M1_IDLE;
                    solenoid_set(false);
                    leds_set(false);
                    PORTB |= (1 << MODE_LED_PIN);
                    motors_coast_stop();
                    nav_state = NAV_STARTUP_WAIT;
                    nav_timer_ms = now;
                } else {
                    mode = MODE_1_STATIONARY;
                    motors_coast_stop();
                    audio_stop();
                    m1_state = M1_IDLE;
                    solenoid_set(false);
                    leds_set(false);
                    PORTB &= ~(1 << MODE_LED_PIN);
                }
            }
        }

        /* -----------------------------------------------------------
         * 2. Tail Capacitive Touch -> Vibration Motor (Active in BOTH modes)
         * ----------------------------------------------------------- */
        if ((now - last_touch_ms) >= 10) {
            last_touch_ms = now;
            uint16_t current = read_touch_filtered();
            bool touched = (touch_baseline > current) &&
                           ((touch_baseline - current) > TOUCH_THRESHOLD);

            if (touched) {
                vibration_set(true);
            } else {
                vibration_set(false);
                // Track slow ambient capacitance drift every 150 ms when solenoid isn't firing
                if (m1_state != M1_PUNCHING && (now - last_drift_ms) >= 150) {
                    last_drift_ms = now;
                    if (current > touch_baseline) touch_baseline++;
                    else if (current < touch_baseline) touch_baseline--;
                }
            }

            // Diagnostic visual feedback on onboard LED0 (PB5 / D13)
            bool led0_on = (mode == MODE_2_AVOIDANCE) ? !touched : touched;
            if (led0_on) PORTB |=  (1 << MODE_LED_PIN);
            else         PORTB &= ~(1 << MODE_LED_PIN);
        }

        /* -----------------------------------------------------------
         * 3. Mode-Specific Logic
         * ----------------------------------------------------------- */
        if (mode == MODE_1_STATIONARY) {
            /* ======== MODE 1: STATIONARY (AUDIO FIRST -> THEN PUNCH) ======== */
            motors_coast_stop();

            bool front_near = ir_detected(IR_FRONT_PIN);
            if (front_near) {
                leds_set(true);
                led_off_deadline_ms = now + LED_HOLD_MS;
            }

            switch (m1_state) {
                case M1_IDLE:
                    solenoid_set(false);
                    if (front_near) {
                        // Step 1: Turn ON the 2 LEDs and play Pikachu audio FIRST
                        leds_set(true);
                        audio_start(AUDIO_PLAY_LOOPS);
                        m1_state = M1_PLAYING_AUDIO;
                    } else if ((int32_t)(now - led_off_deadline_ms) >= 0) {
                        leds_set(false);
                    }
                    break;

                case M1_PLAYING_AUDIO:
                    // Keep LEDs ON and solenoid OFF while saying "Pika-Pika!"
                    leds_set(true);
                    solenoid_set(false);
                    if (!g_audio_playing) {
                        // Step 2: Audio finished -> immediately fire solenoid punch!
                        solenoid_set(true);
                        m1_timer_ms = now;
                        m1_state = M1_PUNCHING;
                    }
                    break;

                case M1_PUNCHING:
                    leds_set(true);
                    if ((now - m1_timer_ms) >= SOLENOID_PULSE_MS) {
                        // Step 3: End solenoid pulse and enter cooldown
                        solenoid_set(false);
                        led_off_deadline_ms = now + LED_HOLD_MS;
                        m1_timer_ms = now;
                        m1_state = M1_COOLDOWN;
                    }
                    break;

                case M1_COOLDOWN:
                    solenoid_set(false);
                    if (!front_near && (int32_t)(now - led_off_deadline_ms) >= 0) {
                        leds_set(false);
                    }
                    if ((now - m1_timer_ms) >= SOLENOID_COOLDOWN_MS) {
                        m1_state = M1_IDLE;
                    }
                    break;

                default:
                    audio_stop();
                    solenoid_set(false);
                    m1_state = M1_IDLE;
                    break;
            }

        } else {
            /* ================= MODE 2: 2-MOTOR ROOMBA AVOIDANCE ================= */
            // Hard safety lockout: NEVER play Mode 1 audio or fire solenoid in Mode 2
            solenoid_set(false);
            leds_set(false);

            bool front_hit = ir_detected(IR_FRONT_PIN);
            bool left_hit  = ir_detected(IR_LEFT_PIN);
            bool right_hit = ir_detected(IR_RIGHT_PIN);
            bool back_hit  = ir_detected(IR_BACK_PIN);

            switch (nav_state) {
                case NAV_STARTUP_WAIT:
                    // Short 300 ms delay after pressing mode button so hand clears robot
                    motors_coast_stop();
                    if ((now - nav_timer_ms) >= 300) {
                        nav_state = NAV_FORWARD;
                    }
                    break;

                case NAV_FORWARD:
                    if (front_hit) {
                        // Obstacle ahead: brake briefly before backing up
                        motors_short_brake();
                        nav_state = NAV_BRAKE_BEFORE_BACK;
                        nav_timer_ms = now;
                    } else if (left_hit && !right_hit) {
                        // Grazing left wall: quick differential pivot right away from wall
                        motors_pivot_right(TURN_SPEED);
                        planned_turn_ms = SIDE_AVOID_MS;
                        nav_state = NAV_PIVOT_RIGHT;
                        nav_timer_ms = now;
                    } else if (right_hit && !left_hit) {
                        // Grazing right wall: quick differential pivot left away from wall
                        motors_pivot_left(TURN_SPEED);
                        planned_turn_ms = SIDE_AVOID_MS;
                        nav_state = NAV_PIVOT_LEFT;
                        nav_timer_ms = now;
                    } else {
                        // Path ahead is clear: cruise straight forward
                        motors_forward(DRIVE_SPEED, DRIVE_SPEED);
                    }
                    break;

                case NAV_BRAKE_BEFORE_BACK:
                    if ((now - nav_timer_ms) >= BRAKE_PAUSE_MS) {
                        if (back_hit) {
                            // Rear obstacle already close: skip reverse and pivot immediately
                            nav_state = NAV_BRAKE_BEFORE_TURN;
                            nav_timer_ms = now;
                        } else {
                            motors_reverse(BACKUP_SPEED, BACKUP_SPEED);
                            nav_state = NAV_BACK_UP;
                            nav_timer_ms = now;
                        }
                    }
                    break;

                case NAV_BACK_UP:
                    // Stop backing up immediately if Back IR detects a rear wall/obstacle
                    if (back_hit || (now - nav_timer_ms) >= BACKUP_TIME_MS) {
                        motors_short_brake();
                        nav_state = NAV_BRAKE_BEFORE_TURN;
                        nav_timer_ms = now;
                    }
                    break;

                case NAV_BRAKE_BEFORE_TURN:
                    if ((now - nav_timer_ms) >= BRAKE_PAUSE_MS) {
                        // Re-sample side IRs after backing up to pick smartest turn direction
                        if (left_hit && right_hit) {
                            // Corner / dead-end: spin ~180 degrees to escape
                            planned_turn_ms = PIVOT_180_MS;
                            motors_pivot_right(TURN_SPEED);
                            nav_state = NAV_PIVOT_RIGHT;
                        } else if (left_hit) {
                            // Wall on left: pivot right into open space
                            planned_turn_ms = PIVOT_90_MS;
                            motors_pivot_right(TURN_SPEED);
                            nav_state = NAV_PIVOT_RIGHT;
                        } else if (right_hit) {
                            // Wall on right: pivot left into open space
                            planned_turn_ms = PIVOT_90_MS;
                            motors_pivot_left(TURN_SPEED);
                            nav_state = NAV_PIVOT_LEFT;
                        } else {
                            // Flat wall straight ahead: alternate left/right Roomba bounce
                            planned_turn_ms = PIVOT_90_MS;
                            if (next_turn_left) {
                                motors_pivot_left(TURN_SPEED);
                                nav_state = NAV_PIVOT_LEFT;
                            } else {
                                motors_pivot_right(TURN_SPEED);
                                nav_state = NAV_PIVOT_RIGHT;
                            }
                            next_turn_left = !next_turn_left;
                        }
                        nav_timer_ms = now;
                    }
                    break;

                case NAV_PIVOT_LEFT:
                case NAV_PIVOT_RIGHT:
                    // Spin until planned turn time finishes AND front is clear (capped at 1200 ms max)
                    if (((now - nav_timer_ms) >= planned_turn_ms && !front_hit) ||
                        ((now - nav_timer_ms) >= 1200)) {
                        motors_short_brake();
                        nav_state = NAV_BRAKE_AFTER_TURN;
                        nav_timer_ms = now;
                    }
                    break;

                case NAV_BRAKE_AFTER_TURN:
                    if ((now - nav_timer_ms) >= BRAKE_PAUSE_MS) {
                        nav_state = NAV_FORWARD;
                    }
                    break;

                default:
                    motors_coast_stop();
                    nav_state = NAV_FORWARD;
                    break;
            }
        }
    }
}
