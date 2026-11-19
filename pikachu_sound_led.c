#define F_CPU 8000000UL   // Change to 16000000UL only if using an external 16 MHz crystal

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include "pikahappy.h"

#define PROXIMITY_CM    20  // Trigger distance in centimeters
#define PAUSE_MS        20  // Delay between each Pika sound in milliseconds
#define SILENCE_SAMPLES ((PIKACHU_HAPPY_SAMPLE_RATE / 1000) * PAUSE_MS) // 320 samples @ 16 kHz

volatile uint16_t sampleIndex = 0;

// Fires at 16,000 Hz to output 8-bit unsigned PCM audio + 20 ms gap between loops
ISR(TIMER3_COMPA_vect) {
    uint8_t pwm = 128; // Neutral mid-rail silence (0x80)

    if (sampleIndex < PIKACHU_HAPPY_NUM_SAMPLES) {
        pwm = pgm_read_byte(&PIKACHU_HAPPY_DATA[sampleIndex]);
    }

    OCR0A = pwm;  // Output on PD6 (Pin 10)
    OCR1A = pwm;  // Output on PB1 (Pin 13)

    sampleIndex++;
    if (sampleIndex >= (PIKACHU_HAPPY_NUM_SAMPLES + SILENCE_SAMPLES)) {
        sampleIndex = 0;
    }
}

int main(void) {
    // Override CKDIV8 fuse in software so internal RC runs at full 8 MHz
    CLKPR = _BV(CLKPCE);
    CLKPR = 0;

    // Ensure Timer0, Timer1, and Timer3 are powered on
    PRR0 &= ~(_BV(PRTIM0) | _BV(PRTIM1));
    PRR1 &= ~_BV(PRTIM3);

    // Configure outputs: PD2 (TRIG), PD4 (LED), PD6 (Audio), PB1 (Audio)
    DDRD |= _BV(PD2) | _BV(PD4) | _BV(PD6);
    DDRB |= _BV(PB1);
    DDRD &= ~_BV(PD3); // PD3 (ECHO) as input
    PORTD &= ~(_BV(PD2) | _BV(PD4));

    // Timer0: 8-bit Fast PWM on PD6 (OC0A / Pin 10)
    TCCR0A = _BV(COM0A1) | _BV(WGM01) | _BV(WGM00);
    TCCR0B = _BV(CS00);
    OCR0A = 128; // Idle mid-rail silence (0x80)

    // Timer1: 8-bit Fast PWM on PB1 (OC1A / Pin 13)
    TCCR1A = _BV(COM1A1) | _BV(WGM10);
    TCCR1B = _BV(WGM12) | _BV(CS10);
    OCR1A = 128; // Idle mid-rail silence (0x80)

    // Timer3: CTC mode at 16,000 Hz sample rate
    TCCR3A = 0;
    TCCR3B = _BV(WGM32) | _BV(CS30);
    OCR3A = (F_CPU / PIKACHU_HAPPY_SAMPLE_RATE) - 1;

    sei();

    while (1) {
        // 1. Send 10 us trigger pulse to HC-SR04
        PORTD &= ~_BV(PD2);
        _delay_us(2);
        PORTD |= _BV(PD2);
        _delay_us(10);
        PORTD &= ~_BV(PD2);

        // 2. Wait for ECHO (PD3) to go HIGH
        uint16_t timeout = 30000;
        while (!(PIND & _BV(PD3))) {
            if (--timeout == 0) break;
            _delay_us(1);
        }

        // 3. Measure ECHO pulse width
        uint16_t echo_ticks = 0;
        while (PIND & _BV(PD3)) {
            _delay_us(1);
            echo_ticks++;
            if (echo_ticks > 30000) break;
        }

        uint16_t distance_cm = echo_ticks / 29;

        // 4. When proximity is detected, play sound & blink LED for 3 seconds
        if (distance_cm > 0 && distance_cm <= PROXIMITY_CM) {
            sampleIndex = 0;
            TCNT3 = 0;
            TIMSK3 |= _BV(OCIE3A); // Start 16 kHz audio playback

            // Blink LED at 50% duty cycle (250 ms ON, 250 ms OFF) for 3 seconds
            for (uint16_t ms = 0; ms < 3000; ms++) {
                if (ms % 250 == 0) {
                    PORTD ^= _BV(PD4);
                }
                _delay_ms(1);
            }

            // Stop audio, return PWM to silent mid-rail, and turn LED off
            TIMSK3 &= ~_BV(OCIE3A);
            OCR0A = 128;
            OCR1A = 128;
            PORTD &= ~_BV(PD4);
        }

        _delay_ms(60);
    }
}
