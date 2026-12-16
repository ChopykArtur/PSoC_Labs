# Laboratory Work #2

**Ministry of Education and Science of Ukraine**\
**Uzhhorod National University**\
Faculty of Engineering and Technology, Department of Computer Systems and Networks

**Report** on laboratory work #2, course "System-on-Chip Programming"\
Student: **Artur Chopyk**, 4th year, specialty 123 "Computer Engineering"\
Uzhhorod – 2026

📄 **Full report (PDF, Ukrainian):** [Lab2_Report_Chopyk.pdf](Lab2_Report_Chopyk.pdf)

---

## Topic
Asynchronous serial communication over UART: SCB UART configuration, sending and receiving frames, checking the exchange and analysing signals with Saleae Logic.

## Goal
Learn the principles of asynchronous serial UART communication and SCB configuration in PSoC Creator; learn to send and receive frames, check their integrity and study signal timing with the Saleae Logic analyzer.

## Variant
**9** – baud rate **38400 bit/s**, frame format **8N1**, add the command `max <a> <b> <c>` that prints the largest of three numbers (e.g. `max 4 9 2` → `9`).

## How to run
1. Open `Lab_2.cydsn/Lab_2.cyprj` in PSoC Creator 4.4, **Build**, then **Debug → Program**.
2. Open a serial terminal on the KitProg COM port: **38400, 8 data bits, no parity, 1 stop bit, no flow control**, Enter = CR, local echo off.
3. Reset the board – the terminal shows `=== Lab_2 UART console ===`. Type `help`.

---

## 1. Project and clocks

Project `Lab_2` is in the same workspace `Labs_Var9` as Lab_1, with an empty schematic. MCU: CY8C4245AXI-483. In `Lab_2.cydwr` → Clocks: IMO = 24 MHz, HFCLK = SYSCLK = 24 MHz (SysClk divider = 1).

## 2. UART_1 component and LEDs

**Table 1 – UART_1 settings (SCB mode)**

| Parameter | Main part | Variant 9 |
|-----------|-----------|-----------|
| Mode / Direction | Standard / TX + RX | Standard / TX + RX |
| Baud rate | 115200 | 38400 |
| Data bits / Parity / Stop bits | 8 / None / 1 | 8 / None / 1 |
| Oversampling factor | 12 | 12 |
| Interrupt | Internal | Internal |
| RX / TX buffer size | 64 / 64 | 64 / 64 |
| Flow control | off | off |

Three Digital Output Pins were added – Pin_LED_R, Pin_LED_G, Pin_LED_B: Strong drive, Initial drive state = High, HW connection off (board LEDs are active low).
Pins: UART_1:rx – P4_0, UART_1:tx – P4_1, Pin_LED_R – P0_2, Pin_LED_G – P0_3, Pin_LED_B – P1_6.

![Schematic](images/schematic.jpg)
*Figure 1 – Project schematic (TopDesign.cysch)*

![Pins](images/pins.jpg)
*Figure 2 – Pin assignment in Lab_2.cydwr*

## 3. UART clock calculation

Formulas: `f_SCB = baud × OVS`; `divider = round(IMO / f_SCB)`; `baud_actual = IMO / (divider × OVS)`; `δ = (baud_actual − baud) / baud × 100 %`.

**Main part (115200, OVS = 12):** f_SCB = 1 382 400 Hz; 24 000 000 / 1 382 400 = 17.36 → divider 17; baud_actual = 117 647 bit/s, error **+2.12 %** – close to the limit (≈ 2–3 %). With OVS = 8 (divider 26) or OVS = 16 (divider 13) baud_actual = 115 385 bit/s, error only +0.16 %.

**Variant 9 (38400, OVS = 12):** f_SCB = 460 800 Hz; 24 000 000 / 460 800 = 52.08 → divider 52; baud_actual = 38 461.5 bit/s, error **+0.16 %**.

**Table 2 – 38400 bit/s error for different OVS (IMO = 24 MHz)**

| OVS | f_SCB desired, Hz | IMO / f_SCB | Divider | baud_actual, bit/s | Error |
|-----|-------------------|-------------|---------|--------------------|-------|
| 8 | 307 200 | 78.13 | 78 | 38 461.5 | +0.16 % |
| 12 | 460 800 | 52.08 | 52 | 38 461.5 | +0.16 % |
| 16 | 614 400 | 39.06 | 39 | 38 461.5 | +0.16 % |

For 38400 bit/s `IMO / baud = 625`. For all three OVS the closest `divider × OVS` product is 624, so the error is the same (+0.16 %). The Customizer shows Actual baud rate 38 462 bit/s (Fig. 4) and 117 647 bit/s for 115200 (Fig. 3), which matches the calculation. OVS = 12 (default) was kept, although OVS = 16 would be better with the same error: more samples per bit make the receiver more robust to noise and edge shifts.

![UART 115200](images/uart_115200.jpg)
*Figure 3 – UART_1 Customizer, main part: 115200 bit/s, OVS 12 → Actual 117 647 bit/s*

![UART 38400](images/uart_38400.jpg)
*Figure 4 – UART_1 Customizer, variant 9: 38400 bit/s, 8N1, OVS 12 → Actual 38 462 bit/s*

Bits on the line in 8N1: 1 start + 8 data + 0 parity + 1 stop = **10 bits**. One bit `T_bit = 1 / 38400 = 26.04 µs` (26.00 µs at the actual rate), one byte = **260.4 µs**. For comparison, at 115200: 8.68 µs per bit, 86.8 µs per byte.

## 4. First run and console

First a simple echo program checked the chain PC → KitProg → PSoC → PC. Then the console skeleton with the `commandTable` was extended with the commands `echo`, `led`, `stats`, `blink` and the variant command `max`.

Basic commands (step 6.2):
```
> help
  help - list commands
  ping - reply pong
  info - clock and build info
  uptime - time since reset, ms
  reboot - software reset
  echo - echo <text...>
  led - led <r|g|b|all> <on|off|toggle>
  stats - rx/cmd/overflow counters
  blink - blink <r|g|b> <10..60000|off>
  max - max <a> <b> <c> - largest of 3
> ping
pong
> info
Lab_2 UART console
SYSCLK: 24 MHz
SysTick: 1 ms
> uptime
<time since reset> ms
> foo
ERR unknown command, type help
```
`foo` is not in the command table: the search loop in `ExecuteLine()` finds no match, `found` stays 0, so `ERR unknown command` is printed and `cmdErrCount` is incremented.

New commands (step 6.3):
```
> echo hello world
hello world
> led r on
OK
> led all off
OK
> led x on
ERR usage: led <r|g|b|all> <on|off|toggle>
> led r
ERR usage: led <r|g|b|all> <on|off|toggle>
> blink g 500
OK
> blink g off
OK
> blink g 5
ERR usage: blink <r|g|b> <10..60000 ms|off>
> stats
rx bytes: 119
cmd ok: 9
cmd err: 4
line overflow: 0
```
Errors: `led x on` – no such channel (only r, g, b, all); `led r` – 2 tokens instead of 3; `blink g 5` – half-period 5 ms is outside 10…60000 ms. `led` also cancels blinking. `stats` counts all received bytes (including CR) and successful/failed commands.

**Where interrupts are used.** (1) The built-in UART_1 ISR (Interrupt = Internal) moves received bytes from the hardware FIFO to the software RX buffer and bytes from the TX buffer to the transmitter FIFO. (2) The SysTick interrupt calls `SysTickTick()` every millisecond and increments `uptimeMs`; `BlinkService()` is based on this counter.

**If `BlinkService()` were replaced with `CyDelay(500)`**, the main loop would hang for 500 ms: the console would answer with up to half a second delay, echo would come in bursts, and fast typing could overflow the 64-byte RX buffer and lose bytes. Also blinking would have one fixed period instead of the one given in the command.

## 5. Saleae Logic: decoding and measurements

Connection: GND – board ground, D4 – P4_1 (PSoC TX), D5 – P4_0 (PSoC RX), D6 – P0_2 (red LED), D7 – P0_3 (green LED). Sample rate ≥ 10 MS/s, trigger on the falling edge of D5. Two Async Serial analyzers: 115200, 8 bits, 1 stop bit, no parity, LSB first, non-inverted, ASCII + HEX. Typing `ping` gives `70 69 6E 67 0D` on RX, and on TX – echo of each character, then `0D 0A`, `pong`, `0D 0A` and `> `.

**Table 3 – Main part (115200 bit/s), calculated values**

| Parameter | Calculated |
|-----------|------------|
| T_bit, µs | 8.68 (8.50 at 117 647) |
| Baud, bit/s | 115200 (IDE: 117 647) |
| `pong\r\n` duration, µs | 6 · 86.8 = 520.8 |
| Blink period (`blink g 500`), ms | 1000 |

The `ping` reply comes later than the echo: echo is sent immediately in `ProcessChar()`, while the reply is prepared only after Enter – the line is tokenised, the command is found in the table with `strcmp()` and its handler is called. Blinking is driven by SysTick, clocked from SYSCLK (IMO 24 MHz), so its accuracy depends on IMO (±2 %) and on how often the main loop calls `BlinkService()`.

## 6. Failure experiments

**Wrong baud rate.** Board at 115200, terminal at 57600: the board sees each terminal bit as two, wrong bytes are decoded, garbage appears and commands are not recognised. With Saleae at 115200 the board TX decodes correctly and RX shows framing errors; at 57600 – the opposite. Saleae allows checking which side is correct by measuring T_bit.

**Wrong parity.** With Even parity the terminal adds an 11th bit the board does not expect. It falls into the stop bit position; if it is 0 the board sees a framing error, and the terminal rejects the board's characters as parity errors. The analyzer in 8N1 shows the board signal is correct.

**Fast stream.** Pasting 10 `ping` lines at once sends bytes without pauses. The ISR quickly moves the 8-byte hardware FIFO into the 64-byte software buffer, so short packets are processed without loss. A problem may appear when replies are longer than the input and the TX buffer fills up: `UartPutString()` waits for free space while the RX buffer fills and may overflow with large amounts of data.

## 7. Individual task (variant 9)

UART_1, terminal and Async Serial analyzer are set to **38400 bit/s, 8N1**. The `max` command is implemented in `CmdMax()`: it checks `argc = 4`, parses every argument with `ParseI32()` as a signed int32 (not a number or outside −2 147 483 648…2 147 483 647 → error), finds the maximum and prints it in decimal. The command is registered in `commandTable`, so it appears in `help`.

```
> max 4 9 2
9
> max 7 7 7
7
> max -5 -2 -9
-2
> max 1 2
ERR usage: max <a> <b> <c>
> max 1 2 x
ERR usage: max <a> <b> <c>
> max 2147483648 1 2
ERR usage: max <a> <b> <c>
> max 1 2 3 4
ERR usage: max <a> <b> <c>
```
Errors: `max 1 2` – missing argument; `max 1 2 x` – not a number; `max 2147483648 1 2` – does not fit int32, `ParseI32` returns 0; `max 1 2 3 4` – 4 arguments instead of 3 (argc = 5). Negative numbers are supported: `max -5 -2 -9` returns `-2`.

**Console improvements.** `MAX_TOKENS = LINE_MAX_LEN / 2 = 24` – the maximum number of words that fit in a 47-character line, so `echo` prints the whole text, not only the first three words. If the line is longer than 47 characters the extra characters are not accepted, and after Enter the board answers `ERR line too long` and does not execute the truncated command (error counter is incremented).

**Table 4 – Calculated values for 38400 bit/s, 8N1**

| Parameter | Calculated |
|-----------|------------|
| T_bit, µs | 26.04 (26.00 at 38 462) |
| Baud, bit/s | 38400 (IDE: 38 462) |
| Byte duration (10 bits), µs | 260.4 |
| `pong\r\n` (6 bytes), µs | 6 · 260.4 = 1562.5 |
| Reply `9\r\n` to `max 4 9 2` (3 bytes), µs | 3 · 260.4 = 781.3 |

Compared with 115200, bits and bytes are 115200 / 38400 = 3 times longer (e.g. `pong\r\n` takes 1562.5 µs instead of 520.8 µs), but the baud error for 38400 (+0.16 %) is much smaller than for 115200 with OVS 12 (+2.12 %).

## 8. Program (main.c)

The project builds without errors. Flash: 6088 of 32768 bytes (18.6 %), SRAM: 1824 of 4096 bytes (44.5 %). The full listing is in the [Appendix](#appendix-source-code-mainc).

## Conclusions

A hardware UART based on SCB was configured and a console with a command table was implemented. With IMO 24 MHz and OVS 12 the 115200 baud rate has +2.12 % error, while 38400 bit/s (variant 9) has only +0.16 % for OVS 8, 12 and 16. In 8N1 one byte is 10 bits, i.e. 260.4 µs at 38400. The commands `echo`, `led`, `stats`, non-blocking `blink` and the variant command `max` were added, with all input errors handled. Thanks to UART and SysTick interrupts the console does not freeze, and Saleae Logic allows checking the baud rate and frame shape on the line independently.

---

## Appendix. Source code (main.c)

Only the code written by the student is listed. Auto-generated code (`Generated_Source/`) is not included.

```c
/* ============================================================================
 * Laboratory work #2. UART (SCB): console with a command table
 * Variant 9: Baud = 38400, frame format 8N1, new command  max <a> <b> <c>
 *
 * UART_1 (SCB mode): Standard, TX+RX, 38400, 8 data, None parity, 1 stop,
 *   OVS = 12, Interrupt = Internal, RX/TX buffer = 64, flow control off
 *   UART_1:rx -> P4_0, UART_1:tx -> P4_1
 * Pin_LED_R -> P0_2, Pin_LED_G -> P0_3, Pin_LED_B -> P1_6
 *   (Digital Output, Strong, Initial drive state = High, HW connection off)
 * ========================================================================== */
#include "project.h"
#include <string.h>

#define LINE_MAX_LEN      (48u)
#define MAX_TOKENS        (LINE_MAX_LEN / 2u)   /* max number of words that fit in a line */
#define LED_COUNT         (3u)
#define LED_ON_LEVEL      (0u)      /* board LEDs are active low */
#define LED_ALL           (3u)
#define LED_INVALID       (0xFFu)
#define BLINK_MIN_MS      (10u)
#define BLINK_MAX_MS      (60000u)

typedef uint8 (*CommandHandler)(uint8 argc, char *argv[]);

typedef struct
{
    const char     *name;
    const char     *help;
    CommandHandler  handler;
} Command;

static volatile uint32 uptimeMs = 0u;

static char  lineBuf[LINE_MAX_LEN];
static uint8 lineLen = 0u;
static uint8 lastWasCr = 0u;
static uint8 lineOverflowed = 0u;            /* 1 - line was truncated, do not execute */
static uint8 ledOn[LED_COUNT];

static uint32 blinkIntervalMs[LED_COUNT];   /* 0 = blinking disabled */
static uint32 blinkNextMs[LED_COUNT];

static uint32 rxByteCount = 0u;
static uint32 cmdOkCount = 0u;
static uint32 cmdErrCount = 0u;
static uint32 lineOverflowCount = 0u;

static void SysTickTick(void)
{
    uptimeMs++;
}

static void Print(const char *text)
{
    UART_1_UartPutString(text);
}

static void PrintU32(uint32 value)
{
    char  digits[11];
    uint8 pos = (uint8)sizeof(digits);

    digits[--pos] = '\0';
    do
    {
        digits[--pos] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);

    Print(&digits[pos]);
}

/* Parse a decimal number: 1 - success, 0 - error (not a digit or overflow). */
static uint8 ParseU32(const char *text, uint32 *result)
{
    uint32 value = 0u;
    uint32 digit;

    if (*text == '\0')
    {
        return 0u;
    }
    while (*text != '\0')
    {
        if ((*text < '0') || (*text > '9'))
        {
            return 0u;
        }
        digit = (uint32)(*text - '0');
        if (value > ((0xFFFFFFFFu - digit) / 10u))
        {
            return 0u;
        }
        value = (value * 10u) + digit;
        text++;
    }
    *result = value;
    return 1u;
}

static void PrintI32(int32 value)
{
    if (value < 0)
    {
        Print("-");
        PrintU32((uint32)0u - (uint32)value);   /* correct for -2147483648 as well */
    }
    else
    {
        PrintU32((uint32)value);
    }
}

/* Signed int32 number with optional '-': 1 - success, 0 - error. */
static uint8 ParseI32(const char *text, int32 *result)
{
    uint32 magnitude;
    uint8  negative = (uint8)(*text == '-');

    if (!ParseU32(negative ? (text + 1) : text, &magnitude))
    {
        return 0u;
    }
    if (magnitude > (negative ? 0x80000000u : 0x7FFFFFFFu))
    {
        return 0u;                              /* out of int32 range */
    }
    *result = negative ? (int32)((uint32)0u - magnitude) : (int32)magnitude;
    return 1u;
}

/* Prints an error message and returns 0 ("command failed"). */
static uint8 ErrorUsage(const char *usage)
{
    Print("ERR usage: ");
    Print(usage);
    Print("\r\n");
    return 0u;
}

/* LED pin control: index 0 = R, 1 = G, 2 = B. */
static void LedWriteHw(uint8 index, uint8 on)
{
    uint8 level = on ? LED_ON_LEVEL : (uint8)(1u - LED_ON_LEVEL);

    switch (index)
    {
        case 0u:  Pin_LED_R_Write(level); break;
        case 1u:  Pin_LED_G_Write(level); break;
        default:  Pin_LED_B_Write(level); break;
    }
}

/* "r" -> 0, "g" -> 1, "b" -> 2, "all" -> LED_ALL (if allowAll), otherwise LED_INVALID */
static uint8 LedIndex(const char *name, uint8 allowAll)
{
    if (strcmp(name, "r") == 0) { return 0u; }
    if (strcmp(name, "g") == 0) { return 1u; }
    if (strcmp(name, "b") == 0) { return 2u; }
    if (allowAll && (strcmp(name, "all") == 0)) { return LED_ALL; }
    return LED_INVALID;
}

static void LedSet(uint8 index, uint8 on)
{
    ledOn[index] = on;
    LedWriteHw(index, on);
}

/* ---------- Built-in commands ---------- */
static uint8 CmdHelp(uint8 argc, char *argv[]);

static uint8 CmdPing(uint8 argc, char *argv[])
{
    (void)argc; (void)argv;
    Print("pong\r\n");
    return 1u;
}

static uint8 CmdInfo(uint8 argc, char *argv[])
{
    (void)argc; (void)argv;
    Print("Lab_2 UART console\r\nSYSCLK: ");
    PrintU32((uint32)CYDEV_BCLK__SYSCLK__MHZ);
    Print(" MHz\r\nSysTick: 1 ms\r\n");
    return 1u;
}

static uint8 CmdUptime(uint8 argc, char *argv[])
{
    (void)argc; (void)argv;
    PrintU32(uptimeMs);
    Print(" ms\r\n");
    return 1u;
}

static uint8 CmdReboot(uint8 argc, char *argv[])
{
    (void)argc; (void)argv;
    Print("rebooting...\r\n");
    CyDelay(20u);           /* give the text time to be sent before reset */
    CySoftwareReset();
    return 1u;
}

/* ===== Added commands (step 6.3) ===== */

/* echo <text...> - returns the received text (tokens separated by one space) */
static uint8 CmdEcho(uint8 argc, char *argv[])
{
    uint8 i;

    for (i = 1u; i < argc; i++)
    {
        if (i > 1u)
        {
            Print(" ");
        }
        Print(argv[i]);
    }
    Print("\r\n");
    return 1u;
}

/* led <r|g|b|all> <on|off|toggle> */
static uint8 CmdLed(uint8 argc, char *argv[])
{
    static const char usage[] = "led <r|g|b|all> <on|off|toggle>";
    uint8 idx;
    uint8 first;
    uint8 last;
    uint8 action;           /* 0 = off, 1 = on, 2 = toggle */
    uint8 i;

    if (argc != 3u)
    {
        return ErrorUsage(usage);
    }
    idx = LedIndex(argv[1], 1u);
    if (idx == LED_INVALID)
    {
        return ErrorUsage(usage);
    }
    if (strcmp(argv[2], "on") == 0)          { action = 1u; }
    else if (strcmp(argv[2], "off") == 0)    { action = 0u; }
    else if (strcmp(argv[2], "toggle") == 0) { action = 2u; }
    else
    {
        return ErrorUsage(usage);
    }

    first = (idx == LED_ALL) ? 0u : idx;
    last  = (idx == LED_ALL) ? (uint8)(LED_COUNT - 1u) : idx;
    for (i = first; i <= last; i++)
    {
        blinkIntervalMs[i] = 0u;            /* led cancels blinking */
        LedSet(i, (action == 2u) ? (uint8)(!ledOn[i]) : action);
    }
    Print("OK\r\n");
    return 1u;
}

/* stats - counter values */
static uint8 CmdStats(uint8 argc, char *argv[])
{
    (void)argc; (void)argv;
    Print("rx bytes: ");       PrintU32(rxByteCount);       Print("\r\n");
    Print("cmd ok: ");         PrintU32(cmdOkCount);        Print("\r\n");
    Print("cmd err: ");        PrintU32(cmdErrCount);       Print("\r\n");
    Print("line overflow: ");  PrintU32(lineOverflowCount); Print("\r\n");
    return 1u;
}

/* blink <r|g|b> <ms|off> - non-blocking blinking, half-period 10..60000 ms */
static uint8 CmdBlink(uint8 argc, char *argv[])
{
    static const char usage[] = "blink <r|g|b> <10..60000 ms|off>";
    uint8  idx;
    uint32 ms;

    if (argc != 3u)
    {
        return ErrorUsage(usage);
    }
    idx = LedIndex(argv[1], 0u);
    if (idx == LED_INVALID)
    {
        return ErrorUsage(usage);
    }
    if (strcmp(argv[2], "off") == 0)
    {
        blinkIntervalMs[idx] = 0u;
        LedSet(idx, 0u);
        Print("OK\r\n");
        return 1u;
    }
    if ((!ParseU32(argv[2], &ms)) || (ms < BLINK_MIN_MS) || (ms > BLINK_MAX_MS))
    {
        return ErrorUsage(usage);
    }
    blinkIntervalMs[idx] = ms;
    blinkNextMs[idx] = uptimeMs + ms;
    LedSet(idx, 1u);
    Print("OK\r\n");
    return 1u;
}

/* Variant 9: max <a> <b> <c> - the largest of three signed int32 numbers */
static uint8 CmdMax(uint8 argc, char *argv[])
{
    static const char usage[] = "max <a> <b> <c>";
    int32 v[3];
    int32 result;
    uint8 i;

    if (argc != 4u)
    {
        return ErrorUsage(usage);
    }
    for (i = 0u; i < 3u; i++)
    {
        if (!ParseI32(argv[1u + i], &v[i]))
        {
            return ErrorUsage(usage);   /* not a number or outside -2147483648..2147483647 */
        }
    }
    result = v[0];
    if (v[1] > result) { result = v[1]; }
    if (v[2] > result) { result = v[2]; }

    PrintI32(result);
    Print("\r\n");
    return 1u;
}

/* Non-blocking blink service - called from the main loop */
static void BlinkService(void)
{
    uint8 i;

    for (i = 0u; i < LED_COUNT; i++)
    {
        if ((blinkIntervalMs[i] != 0u) && ((int32)(uptimeMs - blinkNextMs[i]) >= 0))
        {
            LedSet(i, (uint8)(!ledOn[i]));
            blinkNextMs[i] += blinkIntervalMs[i];
        }
    }
}

static const Command commandTable[] =
{
    { "help",   "list commands",                  CmdHelp   },
    { "ping",   "reply pong",                     CmdPing   },
    { "info",   "clock and build info",           CmdInfo   },
    { "uptime", "time since reset, ms",           CmdUptime },
    { "reboot", "software reset",                 CmdReboot },
    { "echo",   "echo <text...>",                 CmdEcho   },
    { "led",    "led <r|g|b|all> <on|off|toggle>", CmdLed   },
    { "stats",  "rx/cmd/overflow counters",       CmdStats  },
    { "blink",  "blink <r|g|b> <10..60000|off>",  CmdBlink  },
    { "max",    "max <a> <b> <c> - largest of 3", CmdMax    },
};

#define COMMAND_COUNT (sizeof(commandTable) / sizeof(commandTable[0]))

static uint8 CmdHelp(uint8 argc, char *argv[])
{
    uint8 i;

    (void)argc; (void)argv;
    for (i = 0u; i < COMMAND_COUNT; i++)
    {
        Print("  ");
        Print(commandTable[i].name);
        Print(" - ");
        Print(commandTable[i].help);
        Print("\r\n");
    }
    return 1u;
}

/* ---------- Command line ---------- */

/* Splits lineBuf into tokens (replaces spaces with '\0') and calls the handler. */
static void ExecuteLine(void)
{
    char  *argv[MAX_TOKENS];
    uint8  argc = 0u;
    uint8  inToken = 0u;
    uint8  i;
    uint8  ok = 0u;
    uint8  found = 0u;
    char  *p = lineBuf;

    for (; *p != '\0'; p++)
    {
        if (*p == ' ')
        {
            *p = '\0';
            inToken = 0u;
        }
        else if (!inToken)
        {
            if (argc == MAX_TOKENS)
            {
                Print("ERR too many arguments\r\n");
                cmdErrCount++;
                return;
            }
            argv[argc++] = p;
            inToken = 1u;
        }
    }

    if (argc == 0u)
    {
        return;
    }

    for (i = 0u; i < COMMAND_COUNT; i++)
    {
        if (strcmp(argv[0], commandTable[i].name) == 0)
        {
            found = 1u;
            ok = commandTable[i].handler(argc, argv);
            break;
        }
    }

    if (!found)
    {
        Print("ERR unknown command, type help\r\n");
    }

    if (found && ok)
    {
        cmdOkCount++;
    }
    else
    {
        cmdErrCount++;
    }
}

/* Process one received byte: echo, Backspace, Enter, line overflow. */
static void ProcessChar(uint8 c)
{
    rxByteCount++;

    if ((c == '\n') && lastWasCr)
    {
        lastWasCr = 0u;                 /* second half of CR+LF */
        return;
    }

    if ((c == '\r') || (c == '\n'))
    {
        lastWasCr = (uint8)(c == '\r');
        Print("\r\n");
        lineBuf[lineLen] = '\0';
        if (lineOverflowed)
        {
            Print("ERR line too long\r\n");     /* truncated command is not executed */
            cmdErrCount++;
        }
        else
        {
            ExecuteLine();
        }
        lineLen = 0u;
        lineOverflowed = 0u;
        Print("> ");
        return;
    }

    lastWasCr = 0u;

    if ((c == 0x08u) || (c == 0x7Fu))
    {
        if (lineLen > 0u)
        {
            lineLen--;
            Print("\b \b");
        }
    }
    else if ((c >= 0x20u) && (c < 0x7Fu))
    {
        if (lineLen < (LINE_MAX_LEN - 1u))
        {
            lineBuf[lineLen++] = (char)c;
            UART_1_UartPutChar(c);      /* echo the character from the board side */
        }
        else
        {
            lineOverflowCount++;
            lineOverflowed = 1u;
        }
    }
}

int main(void)
{
    uint8 i;

    CyGlobalIntEnable;

    CySysTickStart();
    (void)CySysTickSetCallback(0u, SysTickTick);

    for (i = 0u; i < LED_COUNT; i++)
    {
        ledOn[i] = 0u;
        blinkIntervalMs[i] = 0u;
        LedWriteHw(i, 0u);
    }

    UART_1_Start();
    Print("\r\n=== Lab_2 UART console ===\r\nType help\r\n> ");

    for (;;)
    {
        while (UART_1_SpiUartGetRxBufferSize() > 0u)
        {
            ProcessChar((uint8)UART_1_SpiUartReadRxData());
        }
        BlinkService();
    }
}

/* [] END OF FILE */

```
