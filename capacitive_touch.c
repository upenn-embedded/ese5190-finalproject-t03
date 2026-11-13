#define F_CPU 16000000UL
#include <avr/io.h>
#include <util/delay.h>

#define VIBRATION_MOTOR     PB1    
#define LED_PIN        PB5    

// We chose the threshhold based on the length and thickness of the wire.
#define TOUCH_THRESHOLD 15

uint16_t read_touch_cvd(void) {
    DDRC |= (1 << PC0);          // Set PC0 as output
    PORTC &= ~(1 << PC0);        // Drive to GND
    _delay_us(10);

    DDRC |= (1 << PC5);
    PORTC |= (1 << PC5);
    ADMUX = (1 << REFS0) | 5;    // AVCC ref, select ADC5
    _delay_us(10);

    DDRC &= ~(1 << PC0);         // Set PC0 to input
    PORTC &= ~(1 << PC0);        // Here we made it floating to capture data

    ADMUX = (1 << REFS0) | 0;

    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC));

    return ADC; 
}

uint16_t read_touch_filtered(void) {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 16; i++) {
        sum += read_touch_cvd();
    }
    return (uint16_t)(sum >> 4); // We took average of 16 samples
}

int main(void) {
    DDRB |= (1 << VIBRATION_MOTOR) | (1 << LED_PIN);
    PORTB &= ~((1 << VIBRATION_MOTOR) | (1 << LED_PIN));

    DIDR0 |= (1 << ADC0D);

    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

    _delay_ms(200); 
    uint16_t baseline = read_touch_filtered();

    while (1) {
        uint16_t current = read_touch_filtered();

        if (baseline > current && (baseline - current) > TOUCH_THRESHOLD) {
            PORTB |= (1 << VIBRATION_MOTOR) | (1 << LED_PIN);
        } else {
            PORTB &= ~((1 << VIBRATION_MOTOR) | (1 << LED_PIN));
            
            if (current > baseline) baseline++;
            else if (current < baseline) baseline--;
        }

        _delay_ms(10);
    }
}
