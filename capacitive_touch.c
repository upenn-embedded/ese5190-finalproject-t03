#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>

#define MOSFET_PIN     PB1    // Connect MOSFET Gate here (Digital Pin 9)
#define LED_PIN        PB5    // Onboard yellow LED

// Adjust threshold based on wire length/thickness. 
// A longer wire has higher base capacitance, so you may need a lower threshold.
#define TOUCH_THRESHOLD 15

// Reads raw capacitance from the wire on PC0
uint16_t read_touch_cvd(void) {
    // 1. Discharge the touch wire (PC0) to GND
    DDRC |= (1 << PC0);          // Set PC0 as output
    PORTC &= ~(1 << PC0);        // Drive LOW
    _delay_us(10);

    // 2. Pre-charge the internal ADC Sample & Hold capacitor to 5V
    // We drive PC5 (ADC5) HIGH temporarily to provide a 5V source
    DDRC |= (1 << PC5);
    PORTC |= (1 << PC5);
    ADMUX = (1 << REFS0) | 5;    // AVCC ref, select ADC5
    _delay_us(10);

    // 3. Float the touch wire (PC0) so it can absorb charge
    DDRC &= ~(1 << PC0);         // Set PC0 back to input
    PORTC &= ~(1 << PC0);        // Ensure internal pull-up is OFF

    // 4. Switch ADC multiplexer to the wire on PC0 (ADC0)
    ADMUX = (1 << REFS0) | 0;

    // 5. Start ADC conversion and wait
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC));

    return ADC; 
}

uint16_t read_touch_filtered(void) {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 16; i++) {
        sum += read_touch_cvd();
    }
    return (uint16_t)(sum >> 4); // Average of 16 samples
}

int main(void) {
    // Configure MOSFET and LED as outputs
    DDRB |= (1 << MOSFET_PIN) | (1 << LED_PIN);
    PORTB &= ~((1 << MOSFET_PIN) | (1 << LED_PIN));

    // Disable digital input buffer on ADC0 (PC0) to reduce parasitic leakage
    DIDR0 |= (1 << ADC0D);

    // Enable ADC, prescaler = 128 (125kHz ADC clock)
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

    // Calibrate baseline
    _delay_ms(200); 
    uint16_t baseline = read_touch_filtered();

    while (1) {
        uint16_t current = read_touch_filtered();

        // Touching the wire adds capacitance, dropping the shared voltage
        if (baseline > current && (baseline - current) > TOUCH_THRESHOLD) {
            PORTB |= (1 << MOSFET_PIN) | (1 << LED_PIN);
        } else {
            PORTB &= ~((1 << MOSFET_PIN) | (1 << LED_PIN));
            
            // Auto-track environmental drift (humidity/temperature changes wire capacitance)
            if (current > baseline) baseline++;
            else if (current < baseline) baseline--;
        }

        _delay_ms(10);
    }
}
