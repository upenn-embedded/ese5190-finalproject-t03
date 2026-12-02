/*
 * ATmega328PB Xplained Mini  ->  TB6612FNG dual brushed DC motor driver
 * I2C SLAVE version (Raspberry Pi is the master).
 *
 * I2C (TWI0):  SDA = PC4 (A4)   SCL = PC5 (A5)   slave address 0x12
 *   Keep the ATmega's internal pull-ups OFF; the Pi supplies 3.3 V pull-ups.
 *   Common GND with the Pi is required.
 *
 * Packet written by the Pi (5 bytes):
 *   [0x01, L_lo, L_hi, R_lo, R_hi]    L/R = signed 16-bit little-endian
 *                                     range -255..255 (limited by PWM_LIMIT)
 *
 * Motor driver pins:
 *   PWMA -> D9  -> PB1 (OC1A)   AIN1 -> D2 -> PD2   AIN2 -> D3 -> PD3
 *   PWMB -> D10 -> PB2 (OC1B)   BIN1 -> D4 -> PD4   BIN2 -> D5 -> PD5
 *   STBY must be tied HIGH (5 V). VM needs the motor supply. Common GND.
 *
 * Features
 *   - Soft start: speed is ramped toward the requested value (low inrush).
 *   - Safety: motors stop if no packet arrives within TIMEOUT_MS.
 *   - Debug text over USART0 (USB virtual COM port, TX only).
 *   - Onboard LED (PB5) toggles on every valid packet.
 *
 * Clock: 16 MHz (Xplained Mini default).
 */

#define F_CPU 16000000UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>

/* Some avr-libc versions only define the "0"-suffixed TWI0 names; others only
 * the classic names. Make both work. */
#ifndef TWCR0
#define TWCR0 TWCR
#define TWSR0 TWSR
#define TWDR0 TWDR
#define TWAR0 TWAR
#endif
#ifndef TWI0_vect
#define TWI0_vect TWI_vect
#endif

#define I2C_ADDR     0x12
#define CMD_MOTORS   0x01
#define PKT_LEN      5

#define DBG_BAUD     115200UL
#define UBRR_DBG     ((uint16_t)(F_CPU / (8UL * DBG_BAUD) - 1))   /* U2X mode */

#define TIMEOUT_MS   300UL
#define PRINT_EVERY  10      /* print every Nth valid packet */

/* Soft start / current limiting */
#define PWM_LIMIT        200   /* max duty 0..255 (lower = less current) */
#define RAMP_INTERVAL_MS 10    /* how often the speed is stepped */
#define RAMP_UP_STEP     2     /* duty added per step (~200/s) */
#define RAMP_DOWN_STEP   10    /* duty removed per step */

/* ------------------------------ Timekeeping ------------------------------ */
static volatile uint32_t ms_ticks = 0;

ISR(TIMER0_COMPA_vect)
{
    ms_ticks++;
}

static uint32_t millis(void)
{
    uint32_t t;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        t = ms_ticks;
    }
    return t;
}

static void timer0_init(void)
{
    /* CTC, prescaler 64 -> 1 kHz tick */
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A  = (uint8_t)(F_CPU / 64UL / 1000UL - 1);
    TIMSK0 = (1 << OCIE0A);
}

/* --------------------------------- PWM ----------------------------------- */
static void pwm_init(void)
{
    DDRB |= (1 << PB1) | (1 << PB2);
    /* Timer1: 8-bit fast PWM, non-inverting, prescaler 8 -> ~7.8 kHz */
    TCCR1A = (1 << COM1A1) | (1 << COM1B1) | (1 << WGM10);
    TCCR1B = (1 << WGM12)  | (1 << CS11);
    OCR1A = 0;
    OCR1B = 0;
}

static void gpio_init(void)
{
    DDRD |= (1 << PD2) | (1 << PD3) | (1 << PD4) | (1 << PD5);
    PORTD &= ~((1 << PD2) | (1 << PD3) | (1 << PD4) | (1 << PD5));

    DDRB |= (1 << PB5);                           /* onboard LED */
    PORTB &= ~(1 << PB5);
}

/* ------------------------------- Motor drive ------------------------------ */
static int16_t limit_pwm(int16_t v)
{
    if (v > PWM_LIMIT)  return PWM_LIMIT;
    if (v < -PWM_LIMIT) return -PWM_LIMIT;
    return v;
}

static void set_left(int16_t v)
{
    if (v > 0) {
        PORTD |=  (1 << PD2);
        PORTD &= ~(1 << PD3);
        OCR1A = (uint8_t)v;
    } else if (v < 0) {
        PORTD &= ~(1 << PD2);
        PORTD |=  (1 << PD3);
        OCR1A = (uint8_t)(-v);
    } else {                                      /* coast */
        PORTD &= ~((1 << PD2) | (1 << PD3));
        OCR1A = 0;
    }
}

static void set_right(int16_t v)
{
    if (v > 0) {
        PORTD |=  (1 << PD4);
        PORTD &= ~(1 << PD5);
        OCR1B = (uint8_t)v;
    } else if (v < 0) {
        PORTD &= ~(1 << PD4);
        PORTD |=  (1 << PD5);
        OCR1B = (uint8_t)(-v);
    } else {                                      /* coast */
        PORTD &= ~((1 << PD4) | (1 << PD5));
        OCR1B = 0;
    }
}

static void motors_stop(void)
{
    set_left(0);
    set_right(0);
}

/* Move 'cur' toward 'target' by at most one ramp step.
 * Growing magnitude is slow, shrinking is faster; reversing passes through 0. */
static int16_t slew(int16_t cur, int16_t target)
{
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

/* --------------------- USART0: debug output to the PC --------------------- */
static void dbg_init(void)
{
    UCSR0A = (1 << U2X0);
    UBRR0  = UBRR_DBG;
    UCSR0B = (1 << TXEN0);                        /* TX only */
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

static void dbg_putc(char c)
{
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = c;
}

static void dbg_puts(const char *s)
{
    while (*s) dbg_putc(*s++);
}

static void dbg_printf(const char *fmt, ...)
{
    char buf[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    dbg_puts(buf);
}

/* ----------------------------- I2C slave (TWI0) --------------------------- */
#define TWI_ACK ((1 << TWEN) | (1 << TWIE) | (1 << TWINT) | (1 << TWEA))
#define TWI_NACK ((1 << TWEN) | (1 << TWIE) | (1 << TWINT))

static volatile uint8_t  twi_buf[PKT_LEN];
static volatile uint8_t  twi_idx = 0;

static volatile int16_t  pkt_l = 0, pkt_r = 0;    /* last valid command */
static volatile uint8_t  pkt_new = 0;             /* set by ISR, cleared by main */
static volatile uint16_t pkt_count = 0;           /* valid packets */
static volatile uint16_t pkt_bad = 0;             /* wrong length / command */

static void twi_init(void)
{
    DDRC  &= ~((1 << PC4) | (1 << PC5));
    PORTC &= ~((1 << PC4) | (1 << PC5));          /* internal pull-ups off */
    TWAR0 = (I2C_ADDR << 1);                      /* no general call */
    TWCR0 = TWI_ACK;
}

ISR(TWI0_vect)
{
    switch (TWSR0 & 0xF8) {

    /* ---- Slave receiver: Pi writes to us ---- */
    case 0x60:                                    /* SLA+W received, ACK sent */
    case 0x68:                                    /* arbitration lost, SLA+W */
        twi_idx = 0;
        TWCR0 = TWI_ACK;
        break;

    case 0x80:                                    /* data received, ACK sent */
    case 0x90:
        if (twi_idx < PKT_LEN) {
            twi_buf[twi_idx++] = TWDR0;
        } else {
            (void)TWDR0;                          /* too long: ignore extra */
            twi_idx = PKT_LEN + 1;                /* mark as invalid */
        }
        TWCR0 = TWI_ACK;
        break;

    case 0x88:                                    /* data received, NACK sent */
    case 0x98:
        TWCR0 = TWI_ACK;
        break;

    case 0xA0:                                    /* STOP / repeated START */
        if (twi_idx == PKT_LEN && twi_buf[0] == CMD_MOTORS) {
            pkt_l = (int16_t)((uint16_t)twi_buf[1] | ((uint16_t)twi_buf[2] << 8));
            pkt_r = (int16_t)((uint16_t)twi_buf[3] | ((uint16_t)twi_buf[4] << 8));
            pkt_new = 1;
            pkt_count++;
        } else if (twi_idx > 0) {
            pkt_bad++;
        }
        twi_idx = 0;
        TWCR0 = TWI_ACK;
        break;

    /* ---- Slave transmitter: Pi reads from us (not used, replies 0x00) ---- */
    case 0xA8:                                    /* SLA+R received, ACK sent */
    case 0xB0:
    case 0xB8:                                    /* data sent, ACK received */
        TWDR0 = 0x00;
        TWCR0 = TWI_NACK;                         /* send as last byte */
        break;

    case 0xC0:                                    /* data sent, NACK received */
    case 0xC8:                                    /* last data sent */
        TWCR0 = TWI_ACK;
        break;

    /* ---- Bus error / anything else: release the bus ---- */
    default:
        TWCR0 = TWI_ACK | (1 << TWSTO);
        break;
    }
}

/* ---------------------------------- Main --------------------------------- */
int main(void)
{
    gpio_init();
    pwm_init();
    timer0_init();
    dbg_init();
    twi_init();
    sei();

    dbg_printf("\r\nATmega I2C slave ready, address 0x%02X (SDA=PC4, SCL=PC5)\r\n",
               I2C_ADDR);

    int16_t  cur_l = 0, cur_r = 0;                /* speed actually applied */
    int16_t  tgt_l = 0, tgt_r = 0;                /* speed requested by the Pi */
    uint32_t last_cmd_ms  = millis();
    uint32_t last_ramp_ms = millis();
    uint32_t last_hb_ms   = millis();
    uint8_t  stopped = 1;
    uint16_t shown = 0;

    for (;;) {
        /* New command from the Pi */
        if (pkt_new) {
            int16_t l, r;
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
                l = pkt_l;
                r = pkt_r;
                pkt_new = 0;
            }
            tgt_l = limit_pwm(l);
            tgt_r = limit_pwm(r);
            last_cmd_ms = millis();
            stopped = 0;
            PINB = (1 << PB5);                    /* toggle LED */

            if ((shown++ % PRINT_EVERY) == 0) {
                dbg_printf("CMD: L=%d R=%d\r\n", tgt_l, tgt_r);
            }
        }

        /* Soft start: step the applied speed toward the requested speed */
        if ((millis() - last_ramp_ms) >= RAMP_INTERVAL_MS) {
            last_ramp_ms += RAMP_INTERVAL_MS;
            cur_l = slew(cur_l, tgt_l);
            cur_r = slew(cur_r, tgt_r);
            set_left(cur_l);
            set_right(cur_r);
        }

        /* Safety: stop immediately if the Pi goes quiet */
        if (!stopped && (millis() - last_cmd_ms) > TIMEOUT_MS) {
            motors_stop();
            tgt_l = tgt_r = cur_l = cur_r = 0;
            stopped = 1;
            dbg_puts("TIMEOUT: no command, motors stopped\r\n");
        }

        /* Heartbeat once per second */
        if ((millis() - last_hb_ms) >= 1000UL) {
            last_hb_ms += 1000UL;
            uint16_t ok, bad;
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
                ok  = pkt_count;
                bad = pkt_bad;
            }
            dbg_printf("[hb] i2c packets ok=%u bad=%u\r\n", ok, bad);
        }
    }
}
