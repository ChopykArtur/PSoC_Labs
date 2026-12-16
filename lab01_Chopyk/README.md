# Laboratory Work #1

**Ministry of Education and Science of Ukraine**\
**Uzhhorod National University**\
Faculty of Engineering and Technology, Department of Computer Systems and Networks

**Report** on laboratory work #1, course "System-on-Chip Programming"\
Student: **Artur Chopyk**, 4th year, specialty 123 "Computer Engineering"\
Uzhhorod – 2026

📄 **Full report (PDF, Ukrainian):** [Lab1_Report_Chopyk.pdf](Lab1_Report_Chopyk.pdf)

---

## Topic
Clock system configuration (Clocks) and interrupt service routines (ISR) in PSoC 4.

## Goal
Learn how to configure clocks and handle interrupts (ISR) on PSoC 4 microcontrollers using PSoC® Creator™, and use the Saleae Logic analyzer for hardware verification of the project.

## Variant
**9** (the lab table has 6 variants: (9 − 1) mod 6 + 1 = **3**)

| Parameter | Value |
|-----------|-------|
| IMO | 24 MHz |
| BUS CLK (SysClk) | 6 MHz |
| Clock_1 | 500 kHz (tick = 2 µs) |
| Timer_1 interrupt period | 500 µs |
| `CyDelay()` in `main()` | 2 ms |
| Task 2 | Button interrupt on P0_7 toggles an LED |

## How to run
1. Open `Lab_1.cydsn/Lab_1.cyprj` in PSoC Creator 4.4.
2. **Build → Build Lab_1**, then **Debug → Program**.
3. Connect Saleae Logic: D0 – P0_2 (Pin_ISR), D1 – P0_3 (Pin_Main), GND – board ground, sample rate ≥ 10 MS/s.
4. Press the button on P0_7 – the blue RGB LED (P1_6) toggles.

---

## 1. Clock configuration

Project `Lab_1` was created in PSoC Creator 4.4 (Empty schematic, CY8C4245AXI-483). In `Lab_1.cydwr` → **Clocks** → **Edit Clock…** the IMO was set to 24 MHz. In PSoC 4 the BUS CLK is SysClk, derived from HFCLK by a divider (1, 2, 4, 8…). Divider 4 gives 6 MHz. Peripheral dividers (including Clock_1) are clocked from HFCLK = 24 MHz.

- bus divider: `round(24 / 6) = 4` → BUS CLK = 24 / 4 = **6.000 MHz** (0 % error);
- Clock_1 divider from HFCLK: `round(24 000 000 / 500 000) = 48` → **500.000 kHz** (0 % error), one tick `t = 1 / 500 kHz = 2 µs`.

All dividers are integers, so *Desired* and *Nominal* values are equal. The 0 % error is a calculated value: the real frequency depends on IMO accuracy (±2 % for PSoC 4200, see the *Accuracy* field in Fig. 1).

**Table 1 – Clock signals: calculated and IDE values**

| Signal | Desired | Divider | Calculated actual | Actual (IDE) | Error |
|--------|---------|---------|-------------------|--------------|-------|
| IMO | 24 MHz | – | 24.000 MHz | 24 MHz | 0 % |
| BUS CLK (SysClk) | 6 MHz | 4 | 6.000 MHz | 6 MHz | 0 % |
| Clock_1 | 500 kHz | 48 (from HFCLK) | 500.000 kHz | 500 kHz | 0 % |

![Configure System Clocks](images/clocks_config.jpg)
*Figure 1 – Configure System Clocks: IMO 24 MHz, HFClk 24 MHz, SysClk (BUS CLK) = 24 / 4 = 6 MHz*

![Clocks tab](images/clocks_tab.jpg)
*Figure 2 – Clocks tab in Lab_1.cydwr: SysClk 6 MHz (divider 4), Clock_1 500 kHz (divider 48 from HFClk)*

## 2. Timer_1 period calculation

TCPWM in Timer/Counter mode counts from 0 to `Period` inclusive, so one Terminal Count period is `Period + 1` ticks.
`N = T_ISR / t = 500 µs / 2 µs = 250` ticks → **Period = N − 1 = 249** (fits the 16-bit counter). With `Period = 250` the period would be 251 · 2 µs = 502 µs (+0.4 % error).

Interrupt frequency `f_ISR = 1 / 500 µs = 2 kHz`. Pin_ISR is set to 1 at the start of the handler and to 0 at the end, so on Saleae the distance between rising edges is the interrupt period and the pulse width is the ISR execution time.

## 3. Schematic and pin assignment

**Table 2 – Schematic components**

| Component | Name | Settings |
|-----------|------|----------|
| Clock | Clock_1 | Source HFCLK, 500 kHz |
| TCPWM | Timer_1 | Timer/Counter, clock = Clock_1, Period = 249, Interrupt on Terminal Count |
| Interrupt | isr_Timer | Input from Timer_1 interrupt output |
| Digital Output Pin | Pin_ISR | P0_2, Strong Drive, HW connection off |
| Digital Output Pin | Pin_Main | P0_3, Strong Drive, HW connection off |
| Digital Input Pin | Pin_Button | P0_7, Resistive Pull Up, Interrupt = Falling edge |
| Interrupt | isr_Button | Input from Pin_Button irq output |
| Digital Output Pin | Pin_LED | P1_6 (blue RGB channel), Strong, initial state 1 |

![Schematic](images/schematic.jpg)
*Figure 3 – Project schematic (TopDesign.cysch)*

![Pins](images/pins.jpg)
*Figure 4 – Pin assignment in Lab_1.cydwr (Pins tab)*

## 4. Program (main.c)

The project builds without errors. Flash: 2528 of 32768 bytes (7.7 %), SRAM: 1552 of 4096 bytes (37.9 %).

The program starts Clock_1 and Timer_1, writes the period and the interrupt mode explicitly and registers the handlers. The main loop toggles Pin_Main with `CyDelay(2)` ms. The timer ISR runs an empty loop of `WORK_ITERATIONS = 50` iterations – an imitation of "useful work" whose duration is visible on Pin_ISR. The second interrupt (task 2) comes from the button on P0_7 and toggles Pin_LED.

The full listing is in the [Appendix](#appendix-source-code-mainc).

## 5. Measurements (Saleae Logic 2)

**Expected ISR duration.** The core runs at SysClk = 6 MHz (one cycle = 166.7 ns). On Cortex-M0 one iteration of a loop with a `volatile` variable takes ~9–10 cycles, so 50 iterations ≈ 450–500 cycles ≈ 75–83 µs. Adding ISR entry/exit (≈ 2 × 16 cycles) and the calls to `Pin_ISR_Write()` and `Timer_1_ClearInterrupt()`, the Pin_ISR pulse should be ≈ **85–100 µs**, i.e. ~17–20 % of the interrupt period.

**Main loop independence.** Pin_Main toggles independently of Pin_ISR: interrupts are inserted between its edges and do not break the main loop logic. But `CyDelay()` is a software delay that counts cycles, so time spent in the ISR is added to it. During 2 ms about 4 interrupts of ~0.09 ms occur, so the Pin_Main half-period is ≈ 2.3–2.4 ms instead of 2 ms (full period ≈ 4.7 ms instead of 4 ms).

**Table 3 – Calculated and IDE values**

| Parameter | Calculated | IDE actual |
|-----------|------------|------------|
| BUS CLK, MHz | 6.000 | 6 |
| Clock_1 (tick), kHz | 500.0 (2 µs) | 500 |
| Timer_1 Period, ticks | 249 (+1) | 249 |
| Interrupt period, µs | 500 | 500 (249 + 1 ticks) |
| Period jitter (max − min), µs | 0 | – |
| ISR duration (Pin_ISR high), µs | ≈ 85–100 | – |
| Pin_Main half-period, ms | 2.0 (≈ 2.35 with ISR) | – |

## 6. Task 2. Button interrupt on P0_7

The button is connected to Pin_Button (P0_7), configured as a digital input with a resistive pull-up. When pressed, the input is shorted to ground, so the interrupt fires on the **falling edge**. The pin's `irq` output is connected to `isr_Button`. `Button_ISR_Handler` toggles Pin_LED and then clears the port interrupt flag with `Pin_Button_ClearInterrupt()` – otherwise the handler would be called again and again.

A mechanical button bounces (several edges within 1–10 ms). A **software debounce** is implemented: a new press is accepted only if at least 100 timer interrupts (100 × 500 µs = 50 ms) have passed since the previous one. Time is counted by `isr_count`, incremented in the timer ISR.

So that the first press after start is not ignored, `last_press_tick` is initialised to `0 − DEBOUNCE_TICKS` (mod 2³²). Then `isr_count − last_press_tick` equals 100 immediately and the first press is accepted without waiting for 50 ms.

As a result, each button press turns the blue RGB LED on or off, while Pin_ISR and Pin_Main signals are generated as before.

## Conclusions

The PSoC 4 clock chain IMO 24 MHz → HFCLK 24 MHz → BUS CLK (SysClk) 6 MHz (divider 4) was configured. Clock_1 = 500 kHz was obtained by dividing HFCLK by 48. Both dividers are integers, so the calculated frequencies match the required ones exactly (the real deviation is defined by IMO accuracy, ±2 %). For a 500 µs interrupt period `Period = 249`, because TCPWM counts `Period + 1` ticks. The ISR does minimal work and clears the TC flag; the main loop runs independently, although `CyDelay()` delays are slightly extended by ISR execution time. Additionally, a button interrupt on P0_7 with software debounce that toggles an LED was implemented.

---

## Appendix. Source code (main.c)

Only the code written by the student is listed. Auto-generated code (`Generated_Source/`) is not included.

```c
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

```
