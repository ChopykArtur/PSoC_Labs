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
