/* ============================================================================
 * Laboratory work #1. Clocks and interrupt service routines (ISR)
 * Variant 9 (table has 6 variants: (9 - 1) mod 6 + 1 = 3)
 *   IMO = 24 MHz, BUS CLK = 6 MHz, Clock_1 = 500 kHz (tick 2 us),
 *   Timer_1 interrupt period = 500 us, CyDelay in main() = 2 ms
 *
 * Schematic (TopDesign.cysch):
 *   Clock_1   - 500 kHz, source HFCLK
 *   Timer_1   - TCPWM, Timer/Counter, clock = Clock_1, Period = 249, interrupt on TC
 *   isr_Timer - input from Timer_1 interrupt output
 *   Pin_ISR   - P0_2, Digital Output, Strong Drive (pulse while ISR runs)
 *   Pin_Main  - P0_3, Digital Output, Strong Drive
 *   Task 2:
 *   Pin_Button - P0_7, Digital Input, Resistive Pull Up, Interrupt = Falling edge
 *   isr_Button - input from Pin_Button irq output
 *   Pin_LED    - P1_6 (blue RGB channel), Digital Output, Strong, initial = 1
 * ========================================================================== */
#include "project.h"

#define TIMER_PERIOD_TICKS   (249u)  /* 2 us * (249 + 1) = 500 us              */
#define WORK_ITERATIONS      (50u)   /* "useful work" in the ISR for measuring */
#define MAIN_DELAY_MS        (2u)    /* CyDelay in main() per variant          */
#define DEBOUNCE_TICKS       (100u)  /* 100 * 500 us = 50 ms debounce          */

volatile uint32_t isr_count     = 0u;  /* timer interrupt counter            */
volatile uint32_t button_count  = 0u;  /* accepted button press counter      */
/* Initial value "-DEBOUNCE_TICKS": the difference isr_count - last_press_tick
 * is >= DEBOUNCE_TICKS right away, so the first press after start is not ignored */
static volatile uint32_t last_press_tick = (uint32_t)(0u - DEBOUNCE_TICKS);

/* Timer ISR: Pin_ISR = 1 for the whole ISR execution time,
 * so on Saleae the period = distance between edges, pulse width = ISR duration */
CY_ISR(Timer_ISR_Handler)
{
    volatile uint32_t i;

    Pin_ISR_Write(1u);

    for (i = 0u; i < WORK_ITERATIONS; i++)
    {
        /* imitation of minimal handler work */
    }
    isr_count++;

    Timer_1_ClearInterrupt(Timer_1_INTR_MASK_TC);   /* otherwise the ISR will not fire again */
    Pin_ISR_Write(0u);
}

/* Task 2: interrupt from button P0_7 (falling edge = press) */
CY_ISR(Button_ISR_Handler)
{
    /* software debounce: ignore edges closer than 50 ms to the previous one */
    if ((isr_count - last_press_tick) >= DEBOUNCE_TICKS)
    {
        last_press_tick = isr_count;
        Pin_LED_Write((uint8)(1u - Pin_LED_Read()));  /* toggle (LED is active low) */
        button_count++;
    }

    Pin_Button_ClearInterrupt();                     /* clear the port interrupt flag */
}

int main(void)
{
    CyGlobalIntEnable;

    Pin_ISR_Write(0u);
    Pin_LED_Write(1u);                               /* LED off */

    Clock_1_Start();
    Timer_1_Start();                                 /* TCPWM initialization */
    Timer_1_WritePeriod(TIMER_PERIOD_TICKS);         /* set the period explicitly */
    Timer_1_SetInterruptMode(Timer_1_INTR_MASK_TC);  /* interrupt on Terminal Count */

    isr_Timer_StartEx(Timer_ISR_Handler);            /* register handlers and NVIC */
    isr_Button_StartEx(Button_ISR_Handler);

    for (;;)
    {
        Pin_Main_Write(1u);
        CyDelay(MAIN_DELAY_MS);                      /* "slow" main loop */
        Pin_Main_Write(0u);
        CyDelay(MAIN_DELAY_MS);
    }
}

/* [] END OF FILE */
