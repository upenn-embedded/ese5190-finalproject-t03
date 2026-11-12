/*
 * partb2.c  -  RMS, Blocking (non-preemptible) implementation
 *
 * Task set (CPU time ms, period ms):
 *   Task A = (150,  750)  -> PB0, highest priority (shortest period)
 *   Task B = (300, 1200)  -> PB3
 *   Task C = (1400, 1500) -> PB2, lowest priority  (set C_CPU_MS to 450 for the baseline set)
 *
 * Each task blocks the CPU for its whole CPU time:
 *   vTaskSuspendAll() -> pin HIGH -> busy-wait -> pin LOW -> xTaskResumeAll()
 * so only one LED is ever on at a time.
 *
 * Target: ATmega (e.g. Arduino Uno / Mega) @ 16 MHz, FreeRTOS using the WDT as tick.
 * Only main.c-style changes: this file is self-contained (own tiny UART driver).
 */

#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

/* ---------------- Task parameters (ms) ---------------- */
#define A_CPU_MS      150
#define A_PERIOD_MS   750
#define B_CPU_MS      300
#define B_PERIOD_MS   1200
#define C_CPU_MS      1400      /* use 450 for the original (schedulable) set */
#define C_PERIOD_MS   1500

/* Convert ms to scheduler ticks (tick length comes from FreeRTOSBoardDefs.h / WDT config) */
#define MS_TO_TICKS(ms)   ((TickType_t)((ms) / portTICK_PERIOD_MS))

/* RM priorities: shorter period = higher priority */
#define PRIO_A   (tskIDLE_PRIORITY + 3)
#define PRIO_B   (tskIDLE_PRIORITY + 2)
#define PRIO_C   (tskIDLE_PRIORITY + 1)

#define STACK_DEPTH  256

/* LEine PRIO_B   (tskIDLE_PRIORITY + 2)
#define PRIO_C   (tskIDLE_PRIORITY + 1)

#define STACK_DEPTH  256
D pins */
#define LED_A  PB0
#define LED_B  PB3
#define LED_C  PB2

/* ---------------- Minimal UART (57600 baud, U2X) ---------------- */
static void uart_init(void)
{
    UCSR0A = (1 << U2X0);
    UBRR0  = (F_CPU / 8UL / 57600UL) - 1;       /* = 34 */
    UCSR0B = (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);     /* 8N1 */
}

static void uart_putc(char c)
{
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = c;
}

static void uart_puts(const char *s)
{
    while (*s) uart_putc(*s++);
}

static void uart_putu(uint32_t v)
{
    char buf[11];
    uint8_t i = 0;
    if (v == 0) { uart_putc('0'); return; }
    while (v) { buf[i++] = '0' + (v % 10); v /= 10; }
    while (i) uart_putc(buf[--i]);
}

/* ---------------- Busy-wait (no _delay_ms) ----------------
 * sbiw (2 cycles) + brne taken (2 cycles) = 4 cycles per iteration.
 * 1 ms @ 16 MHz = 16000 cycles = 4000 iterations.
 * Verify on a scope / logic analyzer and tweak BUSY_ITERS_PER_MS if needed.
 */
#define BUSY_ITERS_PER_MS  (F_CPU / 1000UL / 4UL)   /* 4000 */

static void busy_wait_ms(uint16_t ms)
{
    while (ms--) {
        uint16_t n = (uint16_t)BUSY_ITERS_PER_MS;
        __asm__ volatile (
            "1: sbiw %0, 1  \n\t"
            "   brne 1b     \n\t"
            : "+w" (n)
        );
    }
}

/* ---------------- Generic blocking task ---------------- */
typedef struct {
    const char *name;
    uint8_t     pin;
    uint16_t    cpu_ms;
    uint16_t    period_ms;
} TaskParams_t;

static const TaskParams_t paramsA = { "A", LED_A, A_CPU_MS, A_PERIOD_MS };
static const TaskParams_t paramsB = { "B", LED_B, B_CPU_MS, B_PERIOD_MS };
static const TaskParams_t paramsC = { "C", LED_C, C_CPU_MS, C_PERIOD_MS };

static void vBlockingTask(void *pvParameters)
{
    const TaskParams_t *p = (const TaskParams_t *)pvParameters;
    const TickType_t period = MS_TO_TICKS(p->period_ms);
    TickType_t xLastWakeTime = xTaskGetTickCount();   /* release time of current job */

    for (;;) {
        TickType_t release = xLastWakeTime;

        /* ---- Critical "CPU time": nothing else may run ---- */
        vTaskSuspendAll();
        PORTB |= (1 << p->pin);
        busy_wait_ms(p->cpu_ms);
        PORTB &= ~(1 << p->pin);
        xTaskResumeAll();
        /* --------------------------------------------------- */

        /* Check deadline (deadline = next release = release + period) */
        TickType_t now = xTaskGetTickCount();
        uint32_t response = (uint32_t)(TickType_t)(now - release);

        uart_puts("Task "); uart_puts(p->name);
        uart_puts(" done: rel="); uart_putu(release);
        uart_puts(" fin=");       uart_putu(now);
        uart_puts(" resp=");      uart_putu(response * portTICK_PERIOD_MS);
        uart_puts("ms ");
        uart_puts(response > period ? "DEADLINE MISSED\r\n" : "OK\r\n");

        /* If the deadline was already missed, vTaskDelayUntil returns immediately. */
        vTaskDelayUntil(&xLastWakeTime, period);
    }
}

/* ---------------- main ---------------- */
int main(void)
{
    /* LED outputs, initially low */
    DDRB  |= (1 << LED_A) | (1 << LED_B) | (1 << LED_C);
    PORTB &= ~((1 << LED_A) | (1 << LED_B) | (1 << LED_C));

    uart_init();
    uart_puts("\r\nPart B2: RMS blocking (tick = ");
    uart_putu(portTICK_PERIOD_MS);
    uart_puts(" ms)\r\n");

    xTaskCreate(vBlockingTask, "A", STACK_DEPTH, (void *)&paramsA, PRIO_A, NULL);
    xTaskCreate(vBlockingTask, "B", STACK_DEPTH, (void *)&paramsB, PRIO_B, NULL);
    xTaskCreate(vBlockingTask, "C", STACK_DEPTH, (void *)&paramsC, PRIO_C, NULL);

    vTaskStartScheduler();

    for (;;) { }
    return 0;
}

/* Hooks the AVR FreeRTOS port may require */
void vApplicationIdleHook(void) { }

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask; (void)pcTaskName;
    PORTB |= (1 << LED_A) | (1 << LED_B) | (1 << LED_C);   /* all LEDs on = overflow */
    for (;;) { }
}