# Laboratory Work #3

**Ministry of Education and Science of Ukraine**\
**Uzhhorod National University**\
Faculty of Engineering and Technology, Department of Computer Systems and Networks

**Report** on laboratory work #3, course "System-on-Chip Programming"\
Student: **Artur Chopyk**, 4th year, specialty 123 "Computer Engineering"\
Uzhhorod – 2026

📄 **Full report (PDF, Ukrainian):** [Lab3_Report_Chopyk.pdf](Lab3_Report_Chopyk.pdf)

---

## Topic
I2C serial interface: SCB configuration in I2C Master mode, bus scanning, reading and writing registers of digital sensors, analysing transactions with the Saleae Logic analyzer.

## Goal
Learn the principles of the I2C interface and the SCB module in I2C Master mode in PSoC® Creator™ 4.4; learn to scan the bus, read and write sensor registers, and decode transactions and measure their timing with Saleae Logic.

## Variant
**9** – compare the **low-power (LP)** and **ultra-high performance (UHP)** modes of the **LIS3MDL** magnetometer; I2C bus speed **100 kbit/s**.

## How to run
1. Open `Lab_3.cydsn/Lab_3.cyprj` in PSoC Creator 4.4, **Build**, then **Debug → Program**.
2. Connect a USB-UART adapter RX to **P2_7** (SW_Tx_UART) and open a terminal: **115200, 8N1**.
3. Reset the board – the terminal shows the bus scan, sensor IDs and readings, then the LP/UHP comparison is repeated every second.

---

## 1. Project and components

Project `Lab_3` is in the workspace `Labs_Var9`, empty schematic. MCU: CY8C4245AXI-483. Clocks: IMO = 24 MHz, HFCLK = SYSCLK = 24 MHz.

**Table 1 – Schematic components and pins**

| Component | Name | Settings | Pin |
|-----------|------|----------|-----|
| I2C (SCB mode) | I2C | Master, Data rate 100 kbit/s, internal clock, OVS – auto | scl – P4_0, sda – P4_1 |
| Software Transmit UART | SW_Tx_UART | 115200 bit/s, Pin static mode | tx – P2_7 |
| Digital Output Pin | Pin_Mark | Strong drive, initial state Low, no HW connection | P0_2 |

The Customizer shows Actual data rate = 100 kbit/s with oversampling 16 (Low = 8, High = 8), i.e. f_SCB = 24 MHz / 15 = 1.6 MHz – the rate is exact (Fig. 2). For comparison, at 400 kbit/s Creator gives only 375 kbit/s.

![Schematic](images/schematic.jpg)
*Figure 1 – Project schematic (TopDesign.cysch)*

![I2C configuration](images/i2c_config.jpg)
*Figure 2 – I2C Customizer: Master, 100 kbit/s, Actual data rate 100 kbit/s*

![Pins](images/pins.jpg)
*Figure 3 – Pin assignment in Lab_3.cydwr*

## 2. Bus scanner and IDs

The scanner probes addresses 0x08…0x77 with `I2cProbe()` (`S Addr+W P`) and prints the addresses that answered ACK. Then `ReadIds()` reads the WHO_AM_I/ID registers of three sensors using a repeated-START transaction. Expected terminal output (SW_Tx_UART, P2_7, 115200 8N1):
```
=== Lab_3 I2C ===
Scan 0x08..0x77
  0x1C LIS3MDL
  0x24 PCF8574 (LCD1602)
  0x6A LSM6DS3TR-C
  0x76 BMP280
Found: 4
LSM WHO_AM_I: 6A OK
LIS WHO_AM_I: 3D OK
BMP ID: 58 OK
```

Reading WHO_AM_I of LSM6DS3TR-C: `S 0x6A W ACK 0x0F ACK Sr 0x6A R ACK 0x6A NAK P`. First the register address (0x0F) is written, then a repeated START (the bus is not released) and one data byte is read. The master answers the last byte with **NAK** to tell the slave that reading is over and a STOP follows. With ACK the sensor would start sending the next register and could hold SDA during STOP.

With `USE_REPEATED_START = 0` there is a STOP and a new START instead of Sr – two separate transactions. Reading takes longer: bus-free time between STOP and START plus software overhead of the second `I2C_I2CMasterReadBuf()` call.

## 3. Sensor drivers

Functions `LsmInit/LsmPrint`, `LisInit/LisPrint` and `BmpInit/BmpPrint` were added. The BMP280 compensation formula was checked with T1 = 27504, T2 = 26435, T3 = −1000, adcT = 519888: result 2508, i.e. **25.08 °C**.

**Why the three temperatures differ.** Each sensor measures the temperature of its own die, not the air. The chips are in different places on the board and heat differently (own current, neighbouring parts). Also, LSM6DS3TR-C and LIS3MDL temperature sensors have a rough factory offset (the formula "25 °C + raw/k" is not individually calibrated), while BMP280 uses calibration coefficients dig_T1…dig_T3 and is the most accurate.

**Burst reads in the code:** `LsmPrint()` – 14 bytes from 0x20 (temperature, gyroscope, accelerometer); `LisPrint()` – 8 bytes from `0x28 | 0x80` (X, Y, Z, temperature); `BmpPrint()` – 6 bytes from 0xF7 (pressure and temperature); `BmpInit()` – 6 calibration bytes from 0x88. Variant 9 reads 6 bytes X, Y, Z from `0x28 | 0x80`.

## 4. Saleae Logic measurements

Connection: GND – ground, D4 – P4_0 (SCL), D5 – P4_1 (SDA), D6 – P0_2 (Pin_Mark). Sample rate ≥ 10 MS/s, I2C analyzer with 7-bit addresses. Calculations for f_SCL = 100 kHz (one SCL period = 10 µs):

- one address probe with NAK: 9 SCL clocks ≈ 90 µs (≈ 100 µs with START/STOP);
- full scan of 112 addresses: ≈ 112 × 100 µs ≈ 11.2 ms on the bus plus program time;
- WHO_AM_I read (4 bytes on the bus: addr+W, register, addr+R, data): (9 · 4 + 2) / 100 kHz ≈ 380 µs;
- LSM burst of 14 bytes (3 + 14 = 17 bytes): (9 · 17 + 2) / 100 kHz = 1550 µs;
- useful data share: burst – 14 / 17 = 82 %, WHO_AM_I – 1 / 4 = 25 %.

**Table 2 – Calculated values (100 kbit/s)**

| Parameter | Calculated |
|-----------|------------|
| SCL rate, kbit/s (IDE actual: 100) | 100 |
| Address probe with NAK, µs | ≈ 90 (+START/STOP) |
| Full scan 0x08…0x77, ms | ≈ 11.2 |
| WHO_AM_I read (4 bytes), µs | ≈ 380 |
| LSM burst 14 bytes, µs | 1550 |
| BMP280 measurement, ms | ≈ 6 |

The difference between the Pin_Mark pulse width and the bus transaction itself is software time: driver calls, status clearing, polling `I2C_I2CMasterStatus()` every `CyDelayUs(10)`. Burst reads are more efficient because the service bytes (addr+W, register address, addr+R) are sent once for the whole block and the register address auto-increments.

## 5. Experiments

**400 kbit/s (actually 375 kbit/s):** a 14-byte burst takes ≈ 155 / 375 kHz ≈ 413 µs, about 3.75× faster. The Pin_Mark pulse shrinks less than the bus time, because software delays stay the same.

**Wrong address 0x6B.** The program prints `LSM NACK`. Saleae shows START, address 0x6B W, NAK on the 9th clock and STOP – the error is visible after one address phase (≈ 100 µs on the bus).

**Write without a register (PCF8574, 0x24).** Writing 0x00 turns the LCD backlight off, 0x08 (bit 3) turns it on. The transaction is only `S, 0x24 W ACK, data ACK, P` – there is no register address because PCF8574 has no registers; the byte appears directly on its pins. In the program this is done by `PcfBacklightTest()`, called once after the sensor readings: it writes 0x00, waits 1 s, writes 0x08 and prints the result of each write (OK, NACK, BUS or TIMEOUT). Pin_Mark is high during each transaction, so it is convenient as a Saleae trigger.

**Repeated start.** With `USE_REPEATED_START = 1` a register read is one transaction with Sr; with 0 – two transactions with STOP/START between them, which takes longer (see section 2).

## 6. Individual task (variant 9): LIS3MDL modes

I2C speed: 100 kbit/s. The task is in `VariantTask()`, called in the `for (;;)` loop instead of `LsmPrint()`, `LisPrint()` and `BmpPrint()`. For each mode `LisModeTest()` writes CTRL_REG2 = 0x00 (±4 gauss), CTRL_REG3 = 0x00 (continuous mode), CTRL_REG1 and CTRL_REG4, waits for the mode to settle, discards the first sample and collects 32 samples. New data is read only when STATUS_REG (0x27) bit 3 ZYXDA = 1, using a 6-byte burst from `0x28 | 0x80`. For each axis min, max and sum (int32) are computed; the span in mG is `(max − min) · 1000 / 6842`.

**Table 3 – Mode settings (ODR 40 Hz)**

| Mode | CTRL_REG1 (0x20) | CTRL_REG4 (0x23) | Meaning |
|------|------------------|------------------|---------|
| low-power | 0x98 | 0x00 | TEMP_EN = 1, OM = 00 (LP), DO = 110 (40 Hz); OMZ = 00 |
| ultra-high performance | 0xF8 | 0x0C | TEMP_EN = 1, OM = 11 (UHP), DO = 110 (40 Hz); OMZ = 11 |

**Timing.** With ODR = 40 Hz a new sample appears every 25 ms, so 32 samples take ≈ 32 × 25 = **800 ms** in both modes – ODR is set by the DO bits and does not depend on OM. One status read takes ≈ 380 µs on the bus, a 6-byte burst – (9 · (3 + 6) + 2) / 100 kHz = 830 µs. With a 500 µs pause between polls the program makes about 25–30 status requests per new sample.

Program output format:
```
LP : span X=<..> Y=<..> Z=<..> mG, 32 samples in <..> ms  (mean X=<..> Y=<..> Z=<..> mG)
UHP: span X=<..> Y=<..> Z=<..> mG, 32 samples in <..> ms  (mean X=<..> Y=<..> Z=<..> mG)
```

**Variant conclusion.** According to the LIS3MDL datasheet, the ultra-high performance mode should have less noise: the sensor averages more internal measurements per output sample, so a smaller span on the axes is expected than in low-power mode. This is an expectation, not a measured result. The price is a several times higher supply current (per the datasheet), so LP mode is better for battery-powered devices where a few mG of noise is not critical. The acquisition time of 32 samples is the same in both modes (≈ 800 ms) because it depends only on ODR = 40 Hz.

## 7. Program (main.c)

The project builds without errors. Flash: 9736 of 32768 bytes (29.7 %), SRAM: 1656 of 4096 bytes (40.4 %).

**Error handling.** `LsmInit()` and `LisInit()` check the result of every register write (`WriteRegs()`): on failure the register address and reason (NACK, BUS, TIMEOUT) are printed and `lsmReady`/`lisReady` stays 0, so the sensor is not polled. `LisModeTest()` does not start measuring if the mode was not written. After a timeout `I2cRecover()` restarts the SCB (`I2C_Stop()`/`I2C_Start()`), which resets the I2C Master state machine and releases the lines; the number of recoveries is printed.

The full listing is in the [Appendix](#appendix-source-code-mainc).

## Conclusions

The SCB module was configured in I2C Master mode at 100 kbit/s. A bus scanner, ID reading and drivers for LSM6DS3TR-C, LIS3MDL and BMP280 were implemented, with output via a software UART. Transaction durations were calculated (WHO_AM_I ≈ 380 µs, 14-byte burst 1550 µs), showing that burst reads are more efficient (82 % useful data vs 25 %). In the individual task the LP and UHP modes of the LIS3MDL magnetometer at ODR 40 Hz were compared: per the datasheet UHP should give less noise at the cost of higher consumption, and the acquisition time of 32 samples (≈ 800 ms) depends only on the output data rate.

---

## Appendix. Source code (main.c)

Only the code written by the student is listed. Auto-generated code (`Generated_Source/`) is not included.

```c
/* ============================================================================
 * Laboratory work #3. I2C (SCB, Master): bus scanner, register read/write
 * Variant 9: LIS3MDL - low-power and ultra-high performance modes, I2C 100 kbps
 *
 * TopDesign components:
 *   I2C        - I2C (SCB mode), Master, Data rate = 100 kbps, internal clock
 *   SW_Tx_UART - Software Transmit UART, 115200, Pin static mode
 *   Pin_Mark   - Digital Output, Strong drive, initial = Low
 * Pins: I2C:scl -> P4_0, I2C:sda -> P4_1, SW_Tx_UART:tx -> P2_7, Pin_Mark -> P0_2
 * ========================================================================== */
#include "project.h"

#define I2C_TIMEOUT_MS       (5u)
#define I2C_WAIT_STEP_US     (10u)
#define I2C_WAIT_STEPS       (500u)   /* 500 * 10 us = 5 ms */
#define I2C_MAX_PAYLOAD      (16u)

#define USE_REPEATED_START   (1u)     /* 0 = separate transactions with STOP between register address write and read */

typedef enum
{
    I2C_RES_OK = 0,
    I2C_RES_NACK,
    I2C_RES_BUS,
    I2C_RES_TIMEOUT
} I2cResult;

static uint8 txBuf[I2C_MAX_PAYLOAD + 1u];
static volatile uint32 uptimeMs = 0u;          /* SysTick 1 ms - to print acquisition time */

static void SysTickTick(void)
{
    uptimeMs++;
}

static void Print(const char *text)
{
    SW_Tx_UART_PutString(text);
}

static void PrintHex8(uint8 value)
{
    static const char digits[] = "0123456789ABCDEF";

    SW_Tx_UART_PutChar((uint8)digits[value >> 4]);
    SW_Tx_UART_PutChar((uint8)digits[value & 0x0Fu]);
}

static void PrintI32(int32 value)
{
    char   buf[12];
    uint8  pos = (uint8)sizeof(buf);
    uint32 u;

    if (value < 0)
    {
        SW_Tx_UART_PutChar((uint8)'-');
        u = (uint32)(-(value + 1)) + 1u;
    }
    else
    {
        u = (uint32)value;
    }

    buf[--pos] = '\0';
    do
    {
        buf[--pos] = (char)('0' + (u % 10u));
        u /= 10u;
    } while (u != 0u);

    Print(&buf[pos]);
}

/* Value in hundredths: 2537 -> 25.37 */
static void PrintFixed2(int32 hundredths)
{
    int32 absValue = (hundredths < 0) ? -hundredths : hundredths;

    if (hundredths < 0)
    {
        SW_Tx_UART_PutChar((uint8)'-');
    }
    PrintI32(absValue / 100);
    SW_Tx_UART_PutChar((uint8)'.');
    SW_Tx_UART_PutChar((uint8)('0' + ((absValue / 10) % 10)));
    SW_Tx_UART_PutChar((uint8)('0' + (absValue % 10)));
}

static const char *ResultName(I2cResult result)
{
    switch (result)
    {
        case I2C_RES_OK:   return "OK";
        case I2C_RES_NACK: return "NACK";
        case I2C_RES_BUS:  return "BUS";
        default:           return "TIMEOUT";
    }
}

static uint32 i2cRecoverCount = 0u;              /* how many times the bus was recovered */

/* Recovery after timeout: disable SCB (resets the I2C master state machine and
 * releases SCL/SDA) and enable it again, the next transaction starts from scratch. */
static void I2cRecover(void)
{
    I2C_Stop();
    CyDelayUs(100u);
    I2C_Start();
    (void)I2C_I2CMasterClearStatus();
    i2cRecoverCount++;
}

/* Waits for the transaction to finish: success, error or timeout. */
static I2cResult I2cWaitDone(uint32 doneMask)
{
    uint32 steps = I2C_WAIT_STEPS;
    uint32 status;

    for (;;)
    {
        status = I2C_I2CMasterStatus();
        if (0u != (status & (doneMask | I2C_I2C_MSTAT_ERR_XFER)))
        {
            break;
        }
        if (steps == 0u)
        {
            I2cRecover();
            return I2C_RES_TIMEOUT;
        }
        steps--;
        CyDelayUs(I2C_WAIT_STEP_US);
    }

    if (0u != (status & I2C_I2C_MSTAT_ERR_ADDR_NAK))
    {
        return I2C_RES_NACK;
    }
    if (0u != (status & I2C_I2C_MSTAT_ERR_MASK))
    {
        return I2C_RES_BUS;
    }
    return I2C_RES_OK;
}

static I2cResult I2cWriteRaw(uint8 addr, uint8 *data, uint32 len, uint32 mode)
{
    (void)I2C_I2CMasterClearStatus();
    if (I2C_I2C_MSTR_NO_ERROR != I2C_I2CMasterWriteBuf(addr, data, len, mode))
    {
        return I2C_RES_BUS;
    }
    return I2cWaitDone(I2C_I2C_MSTAT_WR_CMPLT);
}

static I2cResult I2cReadRaw(uint8 addr, uint8 *data, uint32 len, uint32 mode)
{
    (void)I2C_I2CMasterClearStatus();
    if (I2C_I2C_MSTR_NO_ERROR != I2C_I2CMasterReadBuf(addr, data, len, mode))
    {
        return I2C_RES_BUS;
    }
    return I2cWaitDone(I2C_I2C_MSTAT_RD_CMPLT);
}

/* S Addr+W Reg Data... P. Pin_Mark = 1 for the whole transaction. */
static I2cResult I2cWriteReg(uint8 addr, uint8 reg, const uint8 *data, uint8 len)
{
    I2cResult result;
    uint8     i;

    if (len > I2C_MAX_PAYLOAD)
    {
        return I2C_RES_BUS;
    }

    txBuf[0] = reg;
    for (i = 0u; i < len; i++)
    {
        txBuf[1u + i] = data[i];
    }

    Pin_Mark_Write(1u);
    result = I2cWriteRaw(addr, txBuf, (uint32)len + 1u, I2C_I2C_MODE_COMPLETE_XFER);
    Pin_Mark_Write(0u);
    return result;
}

static I2cResult I2cWriteReg8(uint8 addr, uint8 reg, uint8 value)
{
    return I2cWriteReg(addr, reg, &value, 1u);
}

/* S Addr+W Reg Sr Addr+R Data... P (or with STOP between parts if USE_REPEATED_START = 0) */
static I2cResult I2cReadReg(uint8 addr, uint8 reg, uint8 *data, uint8 len)
{
    I2cResult result;

    txBuf[0] = reg;

    Pin_Mark_Write(1u);
#if USE_REPEATED_START
    result = I2cWriteRaw(addr, txBuf, 1u, I2C_I2C_MODE_NO_STOP);
    if (result == I2C_RES_OK)
    {
        result = I2cReadRaw(addr, data, len, I2C_I2C_MODE_REPEAT_START);
    }
#else
    result = I2cWriteRaw(addr, txBuf, 1u, I2C_I2C_MODE_COMPLETE_XFER);
    if (result == I2C_RES_OK)
    {
        result = I2cReadRaw(addr, data, len, I2C_I2C_MODE_COMPLETE_XFER);
    }
#endif
    Pin_Mark_Write(0u);
    return result;
}

/* Address only: S Addr+W P. Returns 1 if the device answered ACK. */
static uint8 I2cProbe(uint8 addr)
{
    uint32 status;

    Pin_Mark_Write(1u);
    status = I2C_I2CMasterSendStart(addr, I2C_I2C_WRITE_XFER_MODE, I2C_TIMEOUT_MS);
    if (I2C_I2C_MSTR_ERR_TIMEOUT == I2C_I2CMasterSendStop(I2C_TIMEOUT_MS))
    {
        I2cRecover();
    }
    else if (I2C_I2C_MSTR_ERR_TIMEOUT == status)
    {
        I2cRecover();
    }
    Pin_Mark_Write(0u);

    return (uint8)(I2C_I2C_MSTR_NO_ERROR == status);
}

/* 16-bit signed number from two bytes (low byte first) */
static int16 S16Le(const uint8 *p)
{
    return (int16)(((uint16)p[1] << 8) | p[0]);
}

/* ---------- Bus scanner (step 6.2) ---------- */
static const char *KnownDevice(uint8 addr)
{
    switch (addr)
    {
        case 0x6Au: return "LSM6DS3TR-C";
        case 0x1Cu: return "LIS3MDL";
        case 0x76u: return "BMP280";
        case 0x24u: return "PCF8574 (LCD1602)";
        default:    return "unknown";
    }
}

static void ScanBus(void)
{
    uint8 addr;
    uint8 found = 0u;

    Print("Scan 0x08..0x77\r\n");
    for (addr = 0x08u; addr <= 0x77u; addr++)
    {
        if (I2cProbe(addr))
        {
            Print("  0x");
            PrintHex8(addr);
            Print(" ");
            Print(KnownDevice(addr));
            Print("\r\n");
            found++;
        }
    }
    Print("Found: ");
    PrintI32(found);
    Print("\r\n");
}

/* ---------- Identifiers (step 7) ---------- */
static void ReadOneId(const char *name, uint8 addr, uint8 reg, uint8 expected)
{
    uint8     id = 0u;
    I2cResult result = I2cReadReg(addr, reg, &id, 1u);

    Print(name);
    Print(": ");
    if (result != I2C_RES_OK)
    {
        Print(ResultName(result));
    }
    else
    {
        PrintHex8(id);
        Print((id == expected) ? " OK" : " WRONG");
    }
    Print("\r\n");
}

static void ReadIds(void)
{
    ReadOneId("LSM WHO_AM_I", 0x6Au, 0x0Fu, 0x6Au);
    ReadOneId("LIS WHO_AM_I", 0x1Cu, 0x0Fu, 0x3Du);
    ReadOneId("BMP ID",       0x76u, 0xD0u, 0x58u);
}

/* Writes {register, value} pairs one by one. On the first error prints
 * "<name>: write 0xRR NACK/BUS/TIMEOUT" and returns 0, otherwise 1. */
static uint8 WriteRegs(const char *name, uint8 addr, const uint8 regs[][2], uint8 count)
{
    I2cResult result;
    uint8     i;

    for (i = 0u; i < count; i++)
    {
        result = I2cWriteReg8(addr, regs[i][0], regs[i][1]);
        if (result != I2C_RES_OK)
        {
            Print(name);
            Print(": write 0x");
            PrintHex8(regs[i][0]);
            Print(" ");
            Print(ResultName(result));
            Print("\r\n");
            return 0u;
        }
    }
    return 1u;
}

/* ---------- 8.1 LSM6DS3TR-C ---------- */
static uint8 lsmReady = 0u;

static void LsmInit(void)
{
    static const uint8 resetReg[][2] = { { 0x12u, 0x01u } };   /* CTRL3_C: SW_RESET */
    static const uint8 config[][2] =
    {
        { 0x12u, 0x44u },                                       /* BDU = 1, IF_INC = 1 */
        { 0x10u, 0x40u },                                       /* CTRL1_XL: 104 Hz, +-2 g */
        { 0x11u, 0x40u },                                       /* CTRL2_G: 104 Hz, 250 dps */
    };
    uint8 ctrl = 0x01u;
    uint8 tries;

    lsmReady = 0u;
    if (!WriteRegs("LSM init", 0x6Au, resetReg, 1u))
    {
        return;
    }
    for (tries = 0u; tries < 20u; tries++)
    {
        CyDelay(1u);
        if ((I2C_RES_OK == I2cReadReg(0x6Au, 0x12u, &ctrl, 1u)) && (0u == (ctrl & 0x01u)))
        {
            break;
        }
    }
    if (0u != (ctrl & 0x01u))
    {
        Print("LSM init: reset not finished\r\n");
        return;
    }
    if (WriteRegs("LSM init", 0x6Au, config, 3u))
    {
        lsmReady = 1u;
    }
}

static void LsmPrint(void)
{
    uint8     d[14];
    I2cResult result;

    result = I2cReadReg(0x6Au, 0x20u, d, 14u);          /* OUT_TEMP, gyroscope, accelerometer */
    Print("LSM  ");
    if (result != I2C_RES_OK)
    {
        Print(ResultName(result));
        Print("\r\n");
        return;
    }

    Print("acc[mg] ");
    PrintI32(((int32)S16Le(&d[8])  * 61) / 1000);  Print(" ");
    PrintI32(((int32)S16Le(&d[10]) * 61) / 1000);  Print(" ");
    PrintI32(((int32)S16Le(&d[12]) * 61) / 1000);
    Print("  gyr[mdps] ");
    PrintI32(((int32)S16Le(&d[2]) * 875) / 100);   Print(" ");
    PrintI32(((int32)S16Le(&d[4]) * 875) / 100);   Print(" ");
    PrintI32(((int32)S16Le(&d[6]) * 875) / 100);
    Print("  T[C] ");
    PrintFixed2(2500 + (((int32)S16Le(&d[0]) * 100) / 256));
    Print("\r\n");
}

/* ---------- 8.2 LIS3MDL ---------- */
static uint8 lisReady = 0u;

static void LisInit(void)
{
    static const uint8 resetReg[][2] = { { 0x21u, 0x04u } };   /* CTRL_REG2: SOFT_RST */
    static const uint8 config[][2] =
    {
        { 0x20u, 0xF0u },                                       /* CTRL_REG1: TEMP_EN, UHP XY, 10 Hz */
        { 0x21u, 0x00u },                                       /* CTRL_REG2: +-4 gauss */
        { 0x22u, 0x00u },                                       /* CTRL_REG3: continuous conversion */
        { 0x23u, 0x0Cu },                                       /* CTRL_REG4: UHP Z */
    };

    lisReady = 0u;
    if (!WriteRegs("LIS init", 0x1Cu, resetReg, 1u))
    {
        return;
    }
    CyDelay(10u);
    if (WriteRegs("LIS init", 0x1Cu, config, 4u))
    {
        lisReady = 1u;
    }
}

static void LisPrint(void)
{
    uint8     d[8];
    I2cResult result;

    /* MSB of register address = 1: auto-increment when reading several bytes */
    result = I2cReadReg(0x1Cu, (uint8)(0x28u | 0x80u), d, 8u);
    Print("LIS  ");
    if (result != I2C_RES_OK)
    {
        Print(ResultName(result));
        Print("\r\n");
        return;
    }

    Print("mag[mG] ");
    PrintI32(((int32)S16Le(&d[0]) * 1000) / 6842);  Print(" ");
    PrintI32(((int32)S16Le(&d[2]) * 1000) / 6842);  Print(" ");
    PrintI32(((int32)S16Le(&d[4]) * 1000) / 6842);
    Print("  T[C] ");
    PrintFixed2(2500 + (((int32)S16Le(&d[6]) * 100) / 8));
    Print("\r\n");
}

/* ---------- 8.3 BMP280 ---------- */
static uint8  bmpReady = 0u;
static uint16 bmpT1;
static int16  bmpT2;
static int16  bmpT3;

static void BmpInit(void)
{
    uint8 cal[6];

    (void)I2cWriteReg8(0x76u, 0xE0u, 0xB6u);            /* reset */
    CyDelay(10u);

    if (I2C_RES_OK != I2cReadReg(0x76u, 0x88u, cal, 6u))   /* dig_T1..dig_T3 */
    {
        Print("BMP calibration read failed\r\n");
        return;
    }
    bmpT1 = (uint16)S16Le(&cal[0]);
    bmpT2 = S16Le(&cal[2]);
    bmpT3 = S16Le(&cal[4]);
    bmpReady = 1u;
}

/* Formula from Bosch documentation; result in hundredths of a degree Celsius */
static int32 BmpCompensateT(int32 adcT)
{
    int32 var1 = (((adcT >> 3) - ((int32)bmpT1 << 1)) * (int32)bmpT2) >> 11;
    int32 diff = (adcT >> 4) - (int32)bmpT1;
    int32 var2 = (((diff * diff) >> 12) * (int32)bmpT3) >> 14;

    return (((var1 + var2) * 5) + 128) >> 8;
}

static void BmpPrint(void)
{
    uint8     d[6];
    uint8     status = 0x08u;
    uint8     tries;
    I2cResult result;
    int32     rawT;
    int32     rawP;

    /* ctrl_meas: osrs_t x1, osrs_p x1, forced mode: start one measurement */
    result = I2cWriteReg8(0x76u, 0xF4u, 0x25u);
    for (tries = 0u; (result == I2C_RES_OK) && (tries < 20u) && (0u != (status & 0x08u)); tries++)
    {
        CyDelay(1u);
        result = I2cReadReg(0x76u, 0xF3u, &status, 1u);    /* status.measuring */
    }
    if (result == I2C_RES_OK)
    {
        result = I2cReadReg(0x76u, 0xF7u, d, 6u);
    }

    Print("BMP  ");
    if (result != I2C_RES_OK)
    {
        Print(ResultName(result));
        Print("\r\n");
        return;
    }

    rawP = ((int32)d[0] << 12) | ((int32)d[1] << 4) | (d[2] >> 4);
    rawT = ((int32)d[3] << 12) | ((int32)d[4] << 4) | (d[5] >> 4);
    Print("T[C] ");
    PrintFixed2(BmpCompensateT(rawT));
    Print("  raw P ");
    PrintI32(rawP);
    Print("\r\n");
}

/* ===================== VARIANT 9 ===================== */
#define LIS_ADDR             (0x1Cu)
#define LIS_CTRL_REG1        (0x20u)
#define LIS_CTRL_REG2        (0x21u)
#define LIS_CTRL_REG3        (0x22u)
#define LIS_CTRL_REG4        (0x23u)
#define LIS_STATUS_REG       (0x27u)
#define LIS_OUT_X_L          (0x28u)
#define LIS_AUTO_INC         (0x80u)
#define LIS_ZYXDA            (0x08u)        /* STATUS_REG bit 3: new X, Y, Z data */
#define LIS_LSB_PER_GAUSS    (6842)         /* +-4 gauss */
#define VAR_SAMPLES          (32u)
#define VAR_TIMEOUT_MS       (3000u)

/* Sample statistics: min, max, sum (int32) */
typedef struct
{
    int16 min;
    int16 max;
    int32 sum;
} AxisStats;

static void StatsReset(AxisStats *s)
{
    s->min = 32767;
    s->max = -32768;
    s->sum = 0;
}

static void StatsAdd(AxisStats *s, int16 v)
{
    if (v < s->min) { s->min = v; }
    if (v > s->max) { s->max = v; }
    s->sum += v;
}

static int32 SpanMilliGauss(const AxisStats *s)
{
    return (((int32)s->max - (int32)s->min) * 1000) / LIS_LSB_PER_GAUSS;
}

/* Waits for ZYXDA = 1 and reads 6 bytes X, Y, Z. 1 - success, 0 - error/timeout */
static uint8 LisReadNewSample(int16 xyz[3], uint32 deadline)
{
    uint8 status = 0u;
    uint8 d[6];

    for (;;)
    {
        if (I2C_RES_OK != I2cReadReg(LIS_ADDR, LIS_STATUS_REG, &status, 1u))
        {
            return 0u;
        }
        if (0u != (status & LIS_ZYXDA))
        {
            break;
        }
        if ((int32)(uptimeMs - deadline) >= 0)
        {
            return 0u;
        }
        CyDelayUs(500u);
    }

    if (I2C_RES_OK != I2cReadReg(LIS_ADDR, (uint8)(LIS_OUT_X_L | LIS_AUTO_INC), d, 6u))
    {
        return 0u;
    }
    xyz[0] = S16Le(&d[0]);
    xyz[1] = S16Le(&d[2]);
    xyz[2] = S16Le(&d[4]);
    return 1u;
}

/* Mode setup, collect 32 samples and print the span per axis */
static void LisModeTest(const char *label, uint8 reg1, uint8 reg4)
{
    AxisStats st[3];
    int16     xyz[3];
    uint32    t0;
    uint32    elapsed;
    uint8     n;
    uint8     a;

    const uint8 config[][2] =
    {
        { LIS_CTRL_REG2, 0x00u },                         /* +-4 gauss */
        { LIS_CTRL_REG3, 0x00u },                         /* continuous conversion */
        { LIS_CTRL_REG1, reg1  },                         /* OM XY + ODR 40 Hz */
        { LIS_CTRL_REG4, reg4  },                         /* OMZ */
    };

    /* mode not set - no point measuring, WriteRegs already printed the reason */
    if (!WriteRegs(label, LIS_ADDR, config, 4u))
    {
        return;
    }
    CyDelay(50u);                                         /* settling of the new mode */

    /* discard the first sample obtained right after the mode change */
    if (!LisReadNewSample(xyz, uptimeMs + VAR_TIMEOUT_MS))
    {
        Print(label);
        Print(": TIMEOUT\r\n");
        return;
    }

    for (a = 0u; a < 3u; a++)
    {
        StatsReset(&st[a]);
    }

    t0 = uptimeMs;
    for (n = 0u; n < VAR_SAMPLES; n++)
    {
        if (!LisReadNewSample(xyz, t0 + VAR_TIMEOUT_MS))
        {
            Print(label);
            Print(": read error\r\n");
            return;
        }
        for (a = 0u; a < 3u; a++)
        {
            StatsAdd(&st[a], xyz[a]);
        }
    }
    elapsed = uptimeMs - t0;

    Print(label);
    Print(": span X=");  PrintI32(SpanMilliGauss(&st[0]));
    Print(" Y=");        PrintI32(SpanMilliGauss(&st[1]));
    Print(" Z=");        PrintI32(SpanMilliGauss(&st[2]));
    Print(" mG, ");
    PrintI32((int32)VAR_SAMPLES);
    Print(" samples in ");
    PrintI32((int32)elapsed);
    Print(" ms  (mean X=");
    PrintI32(((st[0].sum / (int32)VAR_SAMPLES) * 1000) / LIS_LSB_PER_GAUSS);
    Print(" Y=");
    PrintI32(((st[1].sum / (int32)VAR_SAMPLES) * 1000) / LIS_LSB_PER_GAUSS);
    Print(" Z=");
    PrintI32(((st[2].sum / (int32)VAR_SAMPLES) * 1000) / LIS_LSB_PER_GAUSS);
    Print(" mG)\r\n");
}

static void VariantTask(void)
{
    /* low-power: CTRL_REG1 = 0x98 (TEMP_EN, OM = LP, 40 Hz), CTRL_REG4 = 0x00 (OMZ = LP) */
    LisModeTest("LP ", 0x98u, 0x00u);
    /* ultra-high performance: CTRL_REG1 = 0xF8 (TEMP_EN, OM = UHP, 40 Hz), CTRL_REG4 = 0x0C */
    LisModeTest("UHP", 0xF8u, 0x0Cu);
}

/* ---------- Experiment 5: write without a register (PCF8574, LCD1602) ----------
 * On the bus: S 0x24+W ACK <byte> ACK P - there is no register address, the byte is
 * put directly on pins P0..P7. Bit 3 (0x08) controls the LCD backlight. */
#define PCF_ADDR             (0x24u)
#define PCF_BACKLIGHT        (0x08u)

static void PcfWriteTest(const char *label, uint8 value)
{
    I2cResult result;

    Pin_Mark_Write(1u);
    result = I2cWriteRaw(PCF_ADDR, &value, 1u, I2C_I2C_MODE_COMPLETE_XFER);
    Pin_Mark_Write(0u);

    Print("PCF8574 0x");
    PrintHex8(value);
    Print(label);
    Print(ResultName(result));
    Print("\r\n");
}

static void PcfBacklightTest(void)
{
    PcfWriteTest(" (backlight off): ", 0x00u);
    CyDelay(1000u);                                       /* backlight is visibly off */
    PcfWriteTest(" (backlight on):  ", PCF_BACKLIGHT);
}

int main(void)
{
    CyGlobalIntEnable;

    CySysTickStart();
    (void)CySysTickSetCallback(0u, SysTickTick);

    Pin_Mark_Write(0u);
    SW_Tx_UART_Start();
    I2C_Start();

    Print("\r\n=== Lab_3 I2C ===\r\n");
    ScanBus();
    ReadIds();

    LsmInit();
    LisInit();
    BmpInit();

    /* Main part (step 8.4): print readings of all sensors once */
    if (lsmReady) { LsmPrint(); }
    if (lisReady) { LisPrint(); }
    if (bmpReady) { BmpPrint(); }
    PcfBacklightTest();
    Print("\r\n");

    for (;;)
    {
        if (lisReady)
        {
            VariantTask();          /* variant 9 instead of LsmPrint/LisPrint/BmpPrint */
        }
        if (i2cRecoverCount != 0u)
        {
            Print("I2C recovered after timeout: ");
            PrintI32((int32)i2cRecoverCount);
            Print(" time(s)\r\n");
        }
        Print("\r\n");
        CyDelay(1000u);
    }
}

/* [] END OF FILE */

```
