/*
 * pikachu_main.c
 * Unified 3-Mode Bare-Metal AVR C Firmware for ATmega328PB Xplained Mini (16 MHz)
 *
 * Modes (cycled via Push-Button on D12 or onboard SW0):
 *   - Mode 1 (Stationary Interactive):
 *       * Tail capacitive touch (A0) -> Vibration motor (D8)
 *       * Front IR (A2) -> Blinks 2x LEDs at 50% duty cycle for 5s (D6, D11),
 *         plays Pikachu audio TWICE with a 1s gap (D1), then fires Solenoid punch (D7)
 *       * Raspberry Pi sleeps (camera OFF)
 *   - Mode 2 (2-Motor Roomba Obstacle Avoidance):
 *       * 4x IR sensors (Front=A2, Left=A3, Right=A1, Back=D0) drive TB6612FNG
 *       * Touch, Vibration, Solenoid, LEDs & Audio all locked OFF; Raspberry Pi sleeps
 *   - Mode 3 (Raspberry Pi I2C Face Following ONLY):
 *       * ATmega wakes Raspberry Pi over I2C status byte (0x03) [and optional PE0 low]
 *       * Raspberry Pi streams [0x01, L_lo, L_hi, R_lo, R_hi] to I2C slave 0x12
 *       * Soft-start motor ramping + 300 ms I2C watchdog safety stop
 *       * Nothing else operates (Touch, Vibration, Solenoid, Audio, LEDs, IRs all OFF)
 *
 * Complete Pinout (ATmega328PB Xplained Mini):
 *   - D0  (PD0)         : Back IR Sensor OUT (moved from A4 to free I2C SDA!)
 *   - D1  (PD1 / OC4A)  : PAM8302 Audio PWM Out (via RC filter to A+; A- to GND)
 *   - D2  (PD2)         : TB6612 AIN1 (Left Motor Dir 1)
 *   - D3  (PD3)         : TB6612 AIN2 (Left Motor Dir 2)
 *   - D4  (PD4)         : TB6612 BIN1 (Right Motor Dir 1)
 *   - D5  (PD5)         : TB6612 BIN2 (Right Motor Dir 2)
 *   - D6  (PD6)         : LED 1
 *   - D7  (PD7)         : Solenoid NMOS Gate
 *   - D8  (PB0)         : Vibration Motor NMOS Gate
 *   - D9  (PB1 / OC1A)  : TB6612 PWMA (Left Motor PWM)
 *   - D10 (PB2 / OC1B)  : TB6612 PWMB (Right Motor PWM)
 *   - D11 (PB3)         : LED 2
 *   - D12 (PB4) + PB7   : Mode Toggle Push-Button (to GND; internal pull-up)
 *   - D13 (PB5 / LED0)  : Onboard Status LED
 *   - A0  (PC0 / ADC0)  : Capacitive Touch Tail Wire (CVD pre-charges internal PE2/ADC6)
 *   - A1  (PC1)         : Right IR Sensor OUT
 *   - A2  (PC2)         : Front IR Sensor OUT
 *   - A3  (PC3)         : Left IR Sensor OUT
 *   - A4  (PC4 / SDA0)  : I2C SDA -> Raspberry Pi GPIO2 (Pin 3) [5V pull-up OFF!]
 *   - A5  (PC5 / SCL0)  : I2C SCL -> Raspberry Pi GPIO3 (Pin 5) [5V pull-up OFF!]
 *   - PE0 (optional)    : Open-drain active-LOW Mode 3 Wakeup pin (3.3V Pi safe)
 */

#define F_CPU 16000000UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>
#include "pikahappy.h"

/* Compatibility macros across XC8 / avr-libc TWI0 naming */
#ifndef TWCR0
#define TWCR0 TWCR
#define TWSR0 TWSR
#define TWDR0 TWDR
#define TWAR0 TWAR
#endif
#ifndef TWI0_vect
#define TWI0_vect TWI_vect
#endif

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

// LM393 IR Sensor Digital OUT pins (Front/Left/Right on Port C, Back on Port D0)
#define IR_FRONT_PIN        PC2     // Arduino A2 (Front IR)
#define IR_LEFT_PIN         PC3     // Arduino A3 (Left IR)
#define IR_RIGHT_PIN        PC1     // Arduino A1 (Right IR)
#define IR_BACK_PIN         PD0     // Arduino D0  (Frees A4/PC4 for I2C SDA!)

// Standard LM393 IR modules pull OUT LOW (0) when an obstacle is detected.
#define IR_ACTIVE_LOW       1

// Capacitive Touch CVD pins:
// Uses internal PE2 (ADC6) instead of PC5 (A5) for S&H pre-charge so A5 (SCL)
// NEVER gets driven to 5V while connected to the 3.3V Raspberry Pi!
#define TOUCH_SENSE_PIN     PC0     // Arduino A0 (Tail wire)
#define TOUCH_REF_PE_PIN    PE2     // Internal ADC6 pre-charge pin (no wire needed)
#define TOUCH_REF_ADC_CH    6

// I2C Slave pins (TWI0 on Port C) + Optional Open-Drain Hardware Wakeup on PE0
#define I2C_SDA_PIN         PC4     // Arduino A4 -> RPi GPIO2 (Pin 3)
#define I2C_SCL_PIN         PC5     // Arduino A5 -> RPi GPIO3 (Pin 5)
#define RPI_WAKE_PE_PIN     PE0     // Optional open-drain wakeup (LOW in Mode 3, Hi-Z otherwise)

// NMOS Gate pins & LEDs
#define SOLENOID_PIN        PD7     // Arduino D7  (Solenoid NMOS Gate)
#define VIBRATION_PIN       PB0     // Arduino D8  (Vibration Motor NMOS Gate)
#define LED1_PIN            PD6     // Arduino D6  (LED 1)
#define LED2_PIN            PB3     // Arduino D11 (LED 2)
#define MODE_LED_PIN        PB5     // Arduino D13 (Xplained Mini LED0)

// Mode Push-Button pins (active-LOW with internal pull-up)
#define MODE_BTN_EXT_PIN    PB4     // Arduino D12 (External button to GND)
#define MODE_BTN_SW0_PIN    PB7     // Xplained Mini onboard SW0 button

/* ===================== TUNABLE PARAMETERS ===================== */

// Mode 2 Motor PWM duty limits (0..255). With VM = 12V and 6V motors, keep moderate.
#define DRIVE_SPEED          110    // Mode 2 forward cruise PWM
#define BACKUP_SPEED         100    // Mode 2 reverse PWM
#define TURN_SPEED           110    // Mode 2 differential pivot PWM

// Mode 3 I2C Face-Following parameters (matches face_follow_i2c.py & main_i2c.c)
#define I2C_SLAVE_ADDR       0x12
#define CMD_MOTORS           0x01
#define I2C_PKT_LEN          5
#define I2C_PWM_LIMIT        150    // Max PWM magnitude allowed in Mode 3
#define I2C_TIMEOUT_MS       300UL  // Stop motors if Pi stops sending for >300 ms
#define RAMP_INTERVAL_MS     10     // Soft-start step interval (ms)
#define RAMP_UP_STEP         3      // PWM increase per 10 ms step
#define RAMP_DOWN_STEP       12     // PWM decrease per 10 ms step

// Capacitive touch sensitivity (ADC counts below baseline)
#define TOUCH_THRESHOLD      15

// Mode 1 Audio (2x with 1s gap) + 5s 50% Duty LED Blink + Solenoid parameters
#define AUDIO_END_PAD_MS     10UL   // Short tail padding at end of single PCM clip
#define SILENCE_SAMPLES      ((uint16_t)((PIKACHU_HAPPY_SAMPLE_RATE / 1000UL) * AUDIO_END_PAD_MS))
#define AUDIO_GAP_MS         1000UL // 1-second gap between the 2 Pikachu sounds

#define LED_BLINK_TOTAL_MS   5000UL // Blink LEDs for 5 seconds total in Mode 1
#define LED_BLINK_HALF_MS    250UL  // 250 ms ON / 250 ms OFF = 50% duty cycle (2 Hz)

#define SOLENOID_PULSE_MS    100UL  // Crisp punch duration right after 2nd sound (ms)
#define SOLENOID_COOLDOWN_MS 1000UL // Minimum rest time after punch (ms)

// Mode 2 Roomba Obstacle Avoidance timings (ms)
#define BRAKE_PAUSE_MS       80
#define BACKUP_TIME_MS       300
#define PIVOT_90_MS          380
#define PIVOT_180_MS         680
#define SIDE_AVOID_MS        220

// Button debounce time (ms)
#define DEBOUNCE_MS          40

/* ===================== STATE DEFINITIONS ===================== */

typedef enum {
    MODE_1_STATIONARY  = 0,         // Reports status byte 0x01 over I2C (Pi sleeps)
    MODE_2_AVOIDANCE   = 1,         // Reports status byte 0x02 over I2C (Pi sleeps)
    MODE_3_FACE_FOLLOW = 2          // Reports status byte 0x03 over I2C (Pi WAKES UP!)
} robot_mode_t;

typedef enum {
    M1_IDLE = 0,
    M1_PLAY_AUDIO_1,
    M1_AUDIO_GAP,
    M1_PLAY_AUDIO_2,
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

// Shared with TWI0 ISR so Raspberry Pi can read active mode at any time
static volatile uint8_t g_active_mode_byte = 0x01; // 0x01=Mode1, 0x02=Mode2, 0x03=Mode3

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
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = 249; // 16 MHz / 64 / 250 = 1.000 kHz
    TIMSK0 = (1 << OCIE0A);
}

/* ===================== 16 kHz PCM AUDIO ENGINE (Timer3 + Timer4) ===================== */

static volatile uint16_t g_audio_sample_idx = 0;
static volatile uint8_t  g_audio_loops_left = 0;
static volatile bool     g_audio_playing    = false;

ISR(TIMER3_COMPA_vect) {
    uint16_t idx = g_audio_sample_idx;
    uint8_t pwm  = 128;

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
            TIMSK3 &= ~(1 << OCIE3A);
        }
    }
    g_audio_sample_idx = idx;
}

static void audio_init(void) {
    PRR1 &= ~((1 << PRTIM3) | (1 << PRTIM4));
    DDRD |= (1 << AUDIO_PWM_PIN);

    // Timer4: 8-bit Fast PWM on PD1 (OC4A), prescaler = 1 (62.5 kHz carrier)
    TCCR4A = (1 << COM4A1) | (1 << WGM40);
    TCCR4B = (1 << WGM42)  | (1 << CS40);
    OCR4A  = 128;

    // Timer3: CTC mode at 16,000 Hz sample rate
    TCCR3A = 0;
    TCCR3B = (1 << WGM32) | (1 << CS30);
    OCR3A  = (F_CPU / PIKACHU_HAPPY_SAMPLE_RATE) - 1;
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
    OCR4A = 128;
}

/* ===================== I2C SLAVE + RPI WAKEUP (TWI0) ===================== */

#define TWI_ACK  ((1 << TWEN) | (1 << TWIE) | (1 << TWINT) | (1 << TWEA))
#define TWI_NACK ((1 << TWEN) | (1 << TWIE) | (1 << TWINT))

static volatile uint8_t twi_buf[I2C_PKT_LEN];
static volatile uint8_t twi_idx = 0;
static volatile int16_t i2c_pkt_l = 0;
static volatile int16_t i2c_pkt_r = 0;
static volatile bool    i2c_pkt_new = false;

// Optional open-drain wakeup pin on PE0 (3.3V Pi safe: NEVER drives 5V!)
// Mode 3 -> pulls PE0 LOW (0V); Mode 1 & 2 -> floats High-Z (Pi pulls to 3.3V)
static inline void rpi_wake_pin_set(bool wake_active) {
    PORTE &= ~(1 << RPI_WAKE_PE_PIN); // Keep output latch strictly 0 (never 5V!)
    if (wake_active) {
        DDRE |=  (1 << RPI_WAKE_PE_PIN); // Pull LOW to 0V = WAKE
    } else {
        DDRE &= ~(1 << RPI_WAKE_PE_PIN); // High-Z float = SLEEP
    }
}

static void twi0_slave_init(void) {
#ifdef PRTWI0
    PRR0 &= ~(1 << PRTWI0);
#elif defined(PRTWI)
    PRR0 &= ~(1 << PRTWI);
#endif
    // Keep internal 5V pull-ups strictly OFF on PC4 (SDA) & PC5 (SCL)!
    // Raspberry Pi supplies 3.3V I2C pull-ups on GPIO2 / GPIO3.
    DDRC  &= ~((1 << I2C_SDA_PIN) | (1 << I2C_SCL_PIN));
    PORTC &= ~((1 << I2C_SDA_PIN) | (1 << I2C_SCL_PIN));

    rpi_wake_pin_set(false);

    TWAR0 = (I2C_SLAVE_ADDR << 1);
    TWCR0 = TWI_ACK;
}

ISR(TWI0_vect) {
    switch (TWSR0 & 0xF8) {
        /* Slave Receiver: Raspberry Pi writes [0x01, L_lo, L_hi, R_lo, R_hi] */
        case 0x60: // SLA+W received, ACK returned
        case 0x68:
            twi_idx = 0;
            TWCR0 = TWI_ACK;
            break;

        case 0x80: // Data byte received, ACK returned
        case 0x90:
            if (twi_idx < I2C_PKT_LEN) {
                twi_buf[twi_idx++] = TWDR0;
            } else {
                (void)TWDR0;
                twi_idx = I2C_PKT_LEN + 1;
            }
            TWCR0 = TWI_ACK;
            break;

        case 0x88:
        case 0x98:
            TWCR0 = TWI_ACK;
            break;

        case 0xA0: // STOP or repeated START
            if (twi_idx == I2C_PKT_LEN && twi_buf[0] == CMD_MOTORS &&
                g_active_mode_byte == 0x03) {
                i2c_pkt_l = (int16_t)((uint16_t)twi_buf[1] | ((uint16_t)twi_buf[2] << 8));
                i2c_pkt_r = (int16_t)((uint16_t)twi_buf[3] | ((uint16_t)twi_buf[4] << 8));
                i2c_pkt_new = true;
            }
            twi_idx = 0;
            TWCR0 = TWI_ACK;
            break;

        /* Slave Transmitter: Raspberry Pi polls 1 byte to check active mode!
         * Replies 0x01 (Mode 1), 0x02 (Mode 2), or 0x03 (Mode 3 -> WAKE UP!) */
        case 0xA8: // SLA+R received, ACK returned
        case 0xB0:
        case 0xB8:
            TWDR0 = g_active_mode_byte;
            TWCR0 = TWI_NACK; // Single-byte response
            break;

        case 0xC0:
        case 0xC8:
            TWCR0 = TWI_ACK;
            break;

        default:
            TWCR0 = TWI_ACK | (1 << TWSTO);
            break;
    }
}

/* ===================== TB6612FNG MOTOR DRIVER ===================== */

static void motors_init(void) {
    DDRB |= (1 << PWMA_PIN) | (1 << PWMB_PIN);
    DDRD |= (1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN);

    PORTD &= ~((1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN));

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
    PORTD |= (1 << AIN1_PIN) | (1 << AIN2_PIN) | (1 << BIN1_PIN) | (1 << BIN2_PIN);
}

static void motors_forward(uint8_t left_pwm, uint8_t right_pwm) {
    PORTD = (PORTD & ~((1 << AIN2_PIN) | (1 << BIN2_PIN)))
          | (1 << AIN1_PIN) | (1 << BIN1_PIN);
    OCR1A = left_pwm;
    OCR1B = right_pwm;
}

static void motors_reverse(uint8_t left_pwm, uint8_t right_pwm) {
    PORTD = (PORTD & ~((1 << AIN1_PIN) | (1 << BIN1_PIN)))
          | (1 << AIN2_PIN) | (1 << BIN2_PIN);
    OCR1A = left_pwm;
    OCR1B = right_pwm;
}

static void motors_pivot_left(uint8_t speed) {
    PORTD = (PORTD & ~((1 << AIN1_PIN) | (1 << BIN2_PIN)))
          | (1 << AIN2_PIN) | (1 << BIN1_PIN);
    OCR1A = speed;
    OCR1B = speed;
}

static void motors_pivot_right(uint8_t speed) {
    PORTD = (PORTD & ~((1 << AIN2_PIN) | (1 << BIN1_PIN)))
          | (1 << AIN1_PIN) | (1 << BIN2_PIN);
    OCR1A = speed;
    OCR1B = speed;
}

/* Signed motor helpers + soft-start slew for Mode 3 (from main_i2c.c) */
static int16_t limit_i2c_pwm(int16_t v) {
    if (v >  I2C_PWM_LIMIT) return  I2C_PWM_LIMIT;
    if (v < -I2C_PWM_LIMIT) return -I2C_PWM_LIMIT;
    return v;
}

static void motor_set_left_signed(int16_t v) {
    if (v > 0) {
        PORTD |=  (1 << AIN1_PIN);
        PORTD &= ~(1 << AIN2_PIN);
        OCR1A = (uint8_t)v;
    } else if (v < 0) {
        PORTD &= ~(1 << AIN1_PIN);
        PORTD |=  (1 << AIN2_PIN);
        OCR1A = (uint8_t)(-v);
    } else {
        PORTD &= ~((1 << AIN1_PIN) | (1 << AIN2_PIN));
        OCR1A = 0;
    }
}

static void motor_set_right_signed(int16_t v) {
    if (v > 0) {
        PORTD |=  (1 << BIN1_PIN);
        PORTD &= ~(1 << BIN2_PIN);
        OCR1B = (uint8_t)v;
    } else if (v < 0) {
        PORTD &= ~(1 << BIN1_PIN);
        PORTD |=  (1 << BIN2_PIN);
        OCR1B = (uint8_t)(-v);
    } else {
        PORTD &= ~((1 << BIN1_PIN) | (1 << BIN2_PIN));
        OCR1B = 0;
    }
}

static int16_t slew_step(int16_t cur, int16_t target) {
    if (target == cur) return cur;
    int16_t delta, step;
    if (target > cur) {
        delta = target - cur;
        step  = (cur >= 0) ? RAMP_UP_STEP : RAMP_DOWN_STEP;
        return cur + ((delta < step) ? delta : step);
    } else {
        delta = cur - target;
        step  = (cur <= 0) ? RAMP_UP_STEP : RAMP_DOWN_STEP;
        return cur - ((delta < step) ? delta : step);
    }
}

/* ===================== IR SENSORS & GPIO ===================== */

static void io_peripherals_init(void) {
    // Outputs: Solenoid (PD7), LED1 (PD6), Vibration (PB0), LED2 (PB3), Mode LED (PB5)
    DDRD |= (1 << SOLENOID_PIN) | (1 << LED1_PIN);
    DDRB |= (1 << VIBRATION_PIN) | (1 << LED2_PIN) | (1 << MODE_LED_PIN);

    PORTD &= ~((1 << SOLENOID_PIN) | (1 << LED1_PIN));
    PORTB &= ~((1 << VIBRATION_PIN) | (1 << LED2_PIN) | (1 << MODE_LED_PIN));

    // Front, Left, Right IR sensors on PC1..PC3 with weak pull-ups
    // (PC4 & PC5 are left untouched here for 3.3V I2C!)
    DDRC  &= ~((1 << IR_FRONT_PIN) | (1 << IR_LEFT_PIN) | (1 << IR_RIGHT_PIN));
    PORTC |=  ((1 << IR_FRONT_PIN) | (1 << IR_LEFT_PIN) | (1 << IR_RIGHT_PIN));

    // Back IR sensor on PD0 (D0) as input (no extra pull-up needed; Xplained Mini + LM393 pull up)
    DDRD  &= ~(1 << IR_BACK_PIN);
    PORTD &= ~(1 << IR_BACK_PIN);

    // External mode button (PB4 / D12) and onboard SW0 (PB7) with internal pull-ups
    DDRB  &= ~((1 << MODE_BTN_EXT_PIN) | (1 << MODE_BTN_SW0_PIN));
    PORTB |=  ((1 << MODE_BTN_EXT_PIN) | (1 << MODE_BTN_SW0_PIN));
}

static inline bool ir_front_detected(void) {
#if IR_ACTIVE_LOW
    return (PINC & (1 << IR_FRONT_PIN)) == 0;
#else
    return (PINC & (1 << IR_FRONT_PIN)) != 0;
#endif
}

static inline bool ir_left_detected(void) {
#if IR_ACTIVE_LOW
    return (PINC & (1 << IR_LEFT_PIN)) == 0;
#else
    return (PINC & (1 << IR_LEFT_PIN)) != 0;
#endif
}

static inline bool ir_right_detected(void) {
#if IR_ACTIVE_LOW
    return (PINC & (1 << IR_RIGHT_PIN)) == 0;
#else
    return (PINC & (1 << IR_RIGHT_PIN)) != 0;
#endif
}

static inline bool ir_back_detected(void) {
#if IR_ACTIVE_LOW
    return (PIND & (1 << IR_BACK_PIN)) == 0;
#else
    return (PIND & (1 << IR_BACK_PIN)) != 0;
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
    if (on) PORTD |=  (1 << SOLENOID_PIN);
    else    PORTD &= ~(1 << SOLENOID_PIN);
}

static inline void vibration_set(bool on) {
    if (on) PORTB |=  (1 << VIBRATION_PIN);
    else    PORTB &= ~(1 << VIBRATION_PIN);
}

static inline bool mode_button_raw_pressed(void) {
    return ((PINB & (1 << MODE_BTN_EXT_PIN)) == 0) ||
           ((PINB & (1 << MODE_BTN_SW0_PIN)) == 0);
}

/* ===================== CAPACITIVE TOUCH (CVD ON ADC0) ===================== */

static void touch_adc_init(void) {
    PRR0  &= ~(1 << PRADC);
    DIDR0 |= (1 << ADC0D);
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
}

static uint16_t read_touch_cvd(void) {
    // 1. Discharge external touch wire on PC0 (A0) to GND
    DDRC  |=  (1 << TOUCH_SENSE_PIN);
    PORTC &= ~(1 << TOUCH_SENSE_PIN);
    _delay_us(10);

    // 2. Pre-charge internal ADC S&H capacitor via internal PE2 (ADC6)
    //    (Keeps PC5/A5 completely free and 3.3V-safe for Raspberry Pi I2C SCL!)
    DDRE  |= (1 << TOUCH_REF_PE_PIN);
    PORTE |= (1 << TOUCH_REF_PE_PIN);
    ADMUX  = (1 << REFS0) | TOUCH_REF_ADC_CH;
    _delay_us(10);

    // 3. Float PC0 and switch MUX to ADC0 inside brief critical section
    uint8_t sreg = SREG;
    cli();
    DDRC  &= ~(1 << TOUCH_SENSE_PIN);
    PORTC &= ~(1 << TOUCH_SENSE_PIN);
    ADMUX  = (1 << REFS0) | 0;
    ADCSRA |= (1 << ADSC);
    SREG = sreg;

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
    CLKPR = (1 << CLKPCE);
    CLKPR = 0;

    io_peripherals_init();
    motors_init();
    audio_init();
    touch_adc_init();
    twi0_slave_init();
    timer0_millis_init();
    sei();

    _delay_ms(200);
    uint16_t touch_baseline = read_touch_filtered();

    // Mode & button debounce state
    robot_mode_t mode = MODE_1_STATIONARY;
    g_active_mode_byte = 0x01;
    bool btn_stable = false;
    bool btn_last_raw = false;
    uint32_t btn_debounce_ts = 0;

    // Touch polling & drift timers (used in Mode 1 & Mode 2 only)
    uint32_t last_touch_ms = 0;
    uint32_t last_drift_ms = 0;

    // Mode 1 state variables
    mode1_state_t m1_state = M1_IDLE;
    uint32_t m1_timer_ms = 0;
    bool     led_blink_active = false;
    uint32_t led_blink_start_ms = 0;

    // Mode 2 Roomba navigation state variables
    nav_state_t nav_state = NAV_STARTUP_WAIT;
    uint32_t nav_timer_ms = 0;
    uint16_t planned_turn_ms = PIVOT_90_MS;
    bool next_turn_left = false;

    // Mode 3 Raspberry Pi I2C Face-Following state variables
    int16_t  m3_cur_l = 0, m3_cur_r = 0;
    int16_t  m3_tgt_l = 0, m3_tgt_r = 0;
    uint32_t m3_last_cmd_ms  = 0;
    uint32_t m3_last_ramp_ms = 0;
    uint32_t m3_led_blink_ms = 0;
    bool     m3_stopped      = true;

    while (1) {
        uint32_t now = millis_now();

        /* -----------------------------------------------------------
         * 1. Debounced Push-Button Mode Cycle: Mode 1 -> Mode 2 -> Mode 3 -> Mode 1
         * ----------------------------------------------------------- */
        bool raw_pressed = mode_button_raw_pressed();
        if (raw_pressed != btn_last_raw) {
            btn_last_raw = raw_pressed;
            btn_debounce_ts = now;
        }
        if ((now - btn_debounce_ts) >= DEBOUNCE_MS && raw_pressed != btn_stable) {
            btn_stable = raw_pressed;
            if (btn_stable) { // Button pressed
                // Cleanly reset all outputs on every mode transition
                audio_stop();
                motors_coast_stop();
                solenoid_set(false);
                vibration_set(false);
                leds_set(false);
                led_blink_active = false;
                m1_state = M1_IDLE;

                if (mode == MODE_1_STATIONARY) {
                    mode = MODE_2_AVOIDANCE;
                    g_active_mode_byte = 0x02;      // Keep RPi asleep
                    rpi_wake_pin_set(false);
                    PORTB |= (1 << MODE_LED_PIN);   // LED0 ON in Mode 2
                    nav_state = NAV_STARTUP_WAIT;
                    nav_timer_ms = now;

                } else if (mode == MODE_2_AVOIDANCE) {
                    mode = MODE_3_FACE_FOLLOW;
                    // Clear stale I2C packets & wake Raspberry Pi!
                    uint8_t sreg = SREG;
                    cli();
                    i2c_pkt_new = false;
                    i2c_pkt_l = 0;
                    i2c_pkt_r = 0;
                    g_active_mode_byte = 0x03;      // RPi wakes on next I2C poll!
                    SREG = sreg;
                    rpi_wake_pin_set(true);         // Also pull optional PE0 LOW

                    m3_cur_l = m3_cur_r = 0;
                    m3_tgt_l = m3_tgt_r = 0;
                    m3_last_cmd_ms  = now;
                    m3_last_ramp_ms = now;
                    m3_led_blink_ms = now;
                    m3_stopped      = true;

                } else {
                    mode = MODE_1_STATIONARY;
                    g_active_mode_byte = 0x01;      // Put RPi back to sleep!
                    rpi_wake_pin_set(false);
                    PORTB &= ~(1 << MODE_LED_PIN);  // LED0 OFF in Mode 1
                    touch_baseline = read_touch_filtered(); // Fresh baseline for Mode 1
                }
            }
        }

        /* -----------------------------------------------------------
         * 2. Tail Capacitive Touch -> Vibration Motor (Mode 1 ONLY)
         * ----------------------------------------------------------- */
        if (mode == MODE_1_STATIONARY) {
            if ((now - last_touch_ms) >= 10) {
                last_touch_ms = now;
                uint16_t current = read_touch_filtered();
                bool touched = (touch_baseline > current) &&
                               ((touch_baseline - current) > TOUCH_THRESHOLD);

                if (touched) {
                    vibration_set(true);
                    PORTB |= (1 << MODE_LED_PIN);
                } else {
                    vibration_set(false);
                    PORTB &= ~(1 << MODE_LED_PIN);
                    if (m1_state != M1_PUNCHING && (now - last_drift_ms) >= 150) {
                        last_drift_ms = now;
                        if (current > touch_baseline) touch_baseline++;
                        else if (current < touch_baseline) touch_baseline--;
                    }
                }
            }
        }

        /* -----------------------------------------------------------
         * 3. Active Mode Execution
         * ----------------------------------------------------------- */
        if (mode == MODE_1_STATIONARY) {
            /* == MODE 1: 5s 50% LED BLINK + 2x AUDIO (1s GAP) -> SOLENOID PUNCH == */
            motors_coast_stop();

            bool front_near = ir_front_detected();

            switch (m1_state) {
                case M1_IDLE:
                    solenoid_set(false);
                    if (front_near) {
                        // Start 5-second 50% duty-cycle LED blink + 1st Pikachu sound
                        led_blink_active   = true;
                        led_blink_start_ms = now;
                        audio_start(1);
                        m1_state = M1_PLAY_AUDIO_1;
                    }
                    break;

                case M1_PLAY_AUDIO_1:
                    solenoid_set(false);
                    if (!g_audio_playing) {
                        // 1st sound finished -> start 1-second silence gap
                        m1_timer_ms = now;
                        m1_state    = M1_AUDIO_GAP;
                    }
                    break;

                case M1_AUDIO_GAP:
                    solenoid_set(false);
                    if ((now - m1_timer_ms) >= AUDIO_GAP_MS) {
                        // 1-second gap elapsed -> play 2nd Pikachu sound
                        audio_start(1);
                        m1_state = M1_PLAY_AUDIO_2;
                    }
                    break;

                case M1_PLAY_AUDIO_2:
                    solenoid_set(false);
                    if (!g_audio_playing) {
                        // 2nd sound finished -> fire solenoid punch!
                        solenoid_set(true);
                        m1_timer_ms = now;
                        m1_state    = M1_PUNCHING;
                    }
                    break;

                case M1_PUNCHING:
                    if ((now - m1_timer_ms) >= SOLENOID_PULSE_MS) {
                        solenoid_set(false);
                        m1_timer_ms = now;
                        m1_state    = M1_COOLDOWN;
                    }
                    break;

                case M1_COOLDOWN:
                    solenoid_set(false);
                    // Wait until full 5s LED blink AND post-punch cooldown both finish
                    if (!led_blink_active && (now - m1_timer_ms) >= SOLENOID_COOLDOWN_MS) {
                        m1_state = M1_IDLE;
                    }
                    break;

                default:
                    audio_stop();
                    solenoid_set(false);
                    led_blink_active = false;
                    m1_state = M1_IDLE;
                    break;
            }

            // Non-blocking 50% duty-cycle LED blinker (250 ms ON / 250 ms OFF for 5.0 s)
            if (led_blink_active) {
                uint32_t elapsed_blink = now - led_blink_start_ms;
                if (elapsed_blink < LED_BLINK_TOTAL_MS) {
                    bool blink_on = ((elapsed_blink / LED_BLINK_HALF_MS) & 1UL) == 0;
                    leds_set(blink_on);
                } else {
                    led_blink_active = false;
                    leds_set(false);
                }
            } else {
                leds_set(false);
            }

        } else if (mode == MODE_2_AVOIDANCE) {
            /* ================= MODE 2: 2-MOTOR ROOMBA AVOIDANCE ================= */
            solenoid_set(false);
            vibration_set(false);
            leds_set(false);

            bool front_hit = ir_front_detected();
            bool left_hit  = ir_left_detected();
            bool right_hit = ir_right_detected();
            bool back_hit  = ir_back_detected();

            switch (nav_state) {
                case NAV_STARTUP_WAIT:
                    motors_coast_stop();
                    if ((now - nav_timer_ms) >= 300) {
                        nav_state = NAV_FORWARD;
                    }
                    break;

                case NAV_FORWARD:
                    if (front_hit) {
                        motors_short_brake();
                        nav_state = NAV_BRAKE_BEFORE_BACK;
                        nav_timer_ms = now;
                    } else if (left_hit && !right_hit) {
                        motors_pivot_right(TURN_SPEED);
                        planned_turn_ms = SIDE_AVOID_MS;
                        nav_state = NAV_PIVOT_RIGHT;
                        nav_timer_ms = now;
                    } else if (right_hit && !left_hit) {
                        motors_pivot_left(TURN_SPEED);
                        planned_turn_ms = SIDE_AVOID_MS;
                        nav_state = NAV_PIVOT_LEFT;
                        nav_timer_ms = now;
                    } else {
                        motors_forward(DRIVE_SPEED, DRIVE_SPEED);
                    }
                    break;

                case NAV_BRAKE_BEFORE_BACK:
                    if ((now - nav_timer_ms) >= BRAKE_PAUSE_MS) {
                        if (back_hit) {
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
                    if (back_hit || (now - nav_timer_ms) >= BACKUP_TIME_MS) {
                        motors_short_brake();
                        nav_state = NAV_BRAKE_BEFORE_TURN;
                        nav_timer_ms = now;
                    }
                    break;

                case NAV_BRAKE_BEFORE_TURN:
                    if ((now - nav_timer_ms) >= BRAKE_PAUSE_MS) {
                        if (left_hit && right_hit) {
                            planned_turn_ms = PIVOT_180_MS;
                            motors_pivot_right(TURN_SPEED);
                            nav_state = NAV_PIVOT_RIGHT;
                        } else if (left_hit) {
                            planned_turn_ms = PIVOT_90_MS;
                            motors_pivot_right(TURN_SPEED);
                            nav_state = NAV_PIVOT_RIGHT;
                        } else if (right_hit) {
                            planned_turn_ms = PIVOT_90_MS;
                            motors_pivot_left(TURN_SPEED);
                            nav_state = NAV_PIVOT_LEFT;
                        } else {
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

        } else {
            /* =========== MODE 3: RASPBERRY PI I2C FACE FOLLOWING ONLY =========== */
            // Strictly keep all non-motor peripherals OFF in Mode 3
            solenoid_set(false);
            vibration_set(false);
            leds_set(false);

            // 1. Check for new motor packet from Raspberry Pi over I2C
            if (i2c_pkt_new) {
                int16_t l, r;
                uint8_t sreg = SREG;
                cli();
                l = i2c_pkt_l;
                r = i2c_pkt_r;
                i2c_pkt_new = false;
                SREG = sreg;

                m3_tgt_l = limit_i2c_pwm(l);
                m3_tgt_r = limit_i2c_pwm(r);
                m3_last_cmd_ms = now;
                m3_stopped = false;
                PINB = (1 << MODE_LED_PIN); // Toggle LED0 on incoming packets
            }

            // 2. Soft-start slew ramping every 10 ms (lowers motor inrush on boost rail)
            if ((now - m3_last_ramp_ms) >= RAMP_INTERVAL_MS) {
                m3_last_ramp_ms = now;
                m3_cur_l = slew_step(m3_cur_l, m3_tgt_l);
                m3_cur_r = slew_step(m3_cur_r, m3_tgt_r);
                motor_set_left_signed(m3_cur_l);
                motor_set_right_signed(m3_cur_r);
            }

            // 3. Safety watchdog: stop motors if Pi hasn't woken up yet or stops sending
            if (!m3_stopped && (now - m3_last_cmd_ms) > I2C_TIMEOUT_MS) {
                motors_coast_stop();
                m3_tgt_l = m3_tgt_r = 0;
                m3_cur_l = m3_cur_r = 0;
                m3_stopped = true;
            }

            // Slow 400 ms blink on LED0 while waiting for Pi wakeup/stream
            if (m3_stopped && (now - m3_led_blink_ms) >= 400) {
                m3_led_blink_ms = now;
                PINB = (1 << MODE_LED_PIN);
            }
        }
    }
}
