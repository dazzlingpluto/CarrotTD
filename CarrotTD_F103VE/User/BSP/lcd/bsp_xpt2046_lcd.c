#include <string.h>
#include "./lcd/bsp_xpt2046_lcd.h"
#include "./lcd/bsp_ili9341_lcd.h"

#define XPT2046_CALIB_MAGIC         ((uint32_t)0x5443414Cu) /* "TCAL" */
#define XPT2046_CALIB_VERSION       ((uint32_t)0x00000001u)

typedef struct {
    uint32_t        magic;
    uint32_t        version;
    uint32_t        scan_mode;
    uint32_t        lcd_id;
    XPT2046_Calib_t cal;
    uint32_t        checksum;
} XPT2046_CalibFlashRec_t;

static uint8_t s_calib_from_flash = 0u;

/* Default affine calibration parameters (EmbedFire F103VE 3.2" resistive panel). */
static const XPT2046_Calib_t s_default_calib_m3 = {
     0.089743f, -0.000289f, -20.612209f,
    -0.001374f,  0.064451f, -16.054003f
};

static const XPT2046_Calib_t s_default_calib_m5 = {
    -0.084744f,  0.000047f, 323.163147f,
    -0.002109f, -0.066371f, 260.985809f
};

static XPT2046_Calib_t s_active_calib = {
     0.089743f, -0.000289f, -20.612209f,
    -0.001374f,  0.064451f, -16.054003f
};

/* XPT2046 samples DIN on the rising clock edge. Keep setup/hold time at 72 MHz. */
static void HalfClockDelay(void)
{
    volatile unsigned count = 12u;
    while (count != 0u) {
        --count;
    }
}

static uint8_t TransferByte(uint8_t value)
{
    uint8_t received = 0u;
    unsigned bit;

    for (bit = 0u; bit < 8u; ++bit) {
        GPIO_WriteBit(macXPT2046_SPI_MOSI_PORT, macXPT2046_SPI_MOSI_PIN,
                      (value & 0x80u) ? Bit_SET : Bit_RESET);
        HalfClockDelay();
        macXPT2046_CLK_HIGH();
        HalfClockDelay();
        received = (uint8_t)((received << 1) | macXPT2046_MISO());
        macXPT2046_CLK_LOW();
        value <<= 1;
    }
    return received;
}

static uint16_t ReadChannel(uint8_t command)
{
    uint16_t result;

    macXPT2046_CS_ENABLE();
    TransferByte(command);
    result = (uint16_t)TransferByte(0u) << 8;
    result |= TransferByte(0u);
    macXPT2046_CS_DISABLE();

    /* 16 result clocks: 1 null bit + 12 data bits + 3 trailing bits. */
    return (uint16_t)((result >> 3) & 0x0FFFu);
}

void XPT2046_Init(void)
{
    GPIO_InitTypeDef pins;

    RCC_APB2PeriphClockCmd(macXPT2046_SPI_GPIO_CLK | macXPT2046_INT_GPIO_CLK, ENABLE);

    macXPT2046_CS_DISABLE();
    macXPT2046_CLK_LOW();

    pins.GPIO_Speed = GPIO_Speed_10MHz;
    pins.GPIO_Mode = GPIO_Mode_Out_PP;
    pins.GPIO_Pin = macXPT2046_SPI_CS_PIN;
    GPIO_Init(macXPT2046_SPI_CS_PORT, &pins);

    pins.GPIO_Pin = macXPT2046_SPI_CLK_PIN | macXPT2046_SPI_MOSI_PIN;
    GPIO_Init(macXPT2046_SPI_CLK_PORT, &pins);

    pins.GPIO_Mode = GPIO_Mode_IPU;
    pins.GPIO_Pin = macXPT2046_SPI_MISO_PIN | macXPT2046_INT_GPIO_PIN;
    GPIO_Init(macXPT2046_SPI_MISO_PORT, &pins);

    (void)ReadChannel(macXPT2046_CHANNEL_X); /* PD1:PD0 = 00 restores pen IRQ. */
}

uint8_t XPT2046_IsPressed(void)
{
    return (macXPT2046_INT_Read() == macXPT2046_INT_ActiveLevel) ? 1u : 0u;
}

uint16_t XPT2046_ReadAdc_Fliter(uint8_t channel)
{
    uint16_t samples[7];
    uint16_t key;
    unsigned i;
    int j;

    if (!XPT2046_IsPressed()) {
        return 0u;
    }

    /* Discard first conversion after switching X/Y channel so voltage settles. */
    (void)ReadChannel(channel);

    for (i = 0u; i < 7u; ++i) {
        samples[i] = ReadChannel(channel);
    }

    if (!XPT2046_IsPressed()) {
        return 0u;
    }

    /* Insertion sort ascending. */
    for (i = 1u; i < 7u; ++i) {
        key = samples[i];
        j = (int)i - 1;
        while ((j >= 0) && (samples[j] > key)) {
            samples[j + 1] = samples[j];
            j--;
        }
        samples[j + 1] = key;
    }

    /* Reject noisy reads or lift-off glitches. */
    if ((samples[5] - samples[1]) > 400u) {
        return 0u;
    }

    /* Average middle 3 samples. */
    return (uint16_t)(((uint32_t)samples[2] + (uint32_t)samples[3] + (uint32_t)samples[4] + 1u) / 3u);
}

uint8_t XPT2046_ReadRaw(uint16_t *adx, uint16_t *ady)
{
    uint16_t rx, ry;

    if ((adx == 0) || (ady == 0) || !XPT2046_IsPressed()) {
        return 0u;
    }

    rx = XPT2046_ReadAdc_Fliter(macXPT2046_CHANNEL_X);
    ry = XPT2046_ReadAdc_Fliter(macXPT2046_CHANNEL_Y);
    if ((rx <= 20u) || (rx >= 4075u) || (ry <= 20u) || (ry >= 4075u) || !XPT2046_IsPressed()) {
        return 0u;
    }

    *adx = rx;
    *ady = ry;
    return 1u;
}

uint8_t XPT2046_ReadPoint(XPT2046_Point_t *pt)
{
    uint16_t rx, ry;
    int32_t px, py;

    if (pt == 0) {
        return 0u;
    }
    if (!XPT2046_ReadRaw(&rx, &ry)) {
        return 0u;
    }

    px = (int32_t)(s_active_calib.dX_X * (float)rx + s_active_calib.dX_Y * (float)ry + s_active_calib.dX + 0.5f);
    py = (int32_t)(s_active_calib.dY_X * (float)rx + s_active_calib.dY_Y * (float)ry + s_active_calib.dY + 0.5f);

    if (px < 0) { px = 0; }
    if (py < 0) { py = 0; }
    if (px >= (int32_t)LCD_X_LENGTH) { px = (int32_t)LCD_X_LENGTH - 1; }
    if (py >= (int32_t)LCD_Y_LENGTH) { py = (int32_t)LCD_Y_LENGTH - 1; }

    pt->x = (int16_t)px;
    pt->y = (int16_t)py;
    pt->adx = rx;
    pt->ady = ry;
    return 1u;
}

void XPT2046_SetCalib(const XPT2046_Calib_t *cal)
{
    if (cal != 0) {
        s_active_calib = *cal;
    }
}

void XPT2046_GetCalib(XPT2046_Calib_t *cal)
{
    if (cal != 0) {
        *cal = s_active_calib;
    }
}

void XPT2046_ResetDefaultCalib(uint8_t scan_mode)
{
    if ((scan_mode == 5u) || ((scan_mode == 3u) && (lcdid == LCDID_ST7789V))) {
        s_active_calib = s_default_calib_m5;
    } else {
        s_active_calib = s_default_calib_m3;
    }
    s_calib_from_flash = 0u;
}

uint8_t XPT2046_SolveCalib3Pt(const int16_t disp_x[3], const int16_t disp_y[3],
                              const uint16_t ad_x[3], const uint16_t ad_y[3],
                              XPT2046_Calib_t *out)
{
    double x0, x1, x2, y0, y1, y2;
    double xd0, xd1, xd2, yd0, yd1, yd2;
    double det;

    if ((disp_x == 0) || (disp_y == 0) || (ad_x == 0) || (ad_y == 0) || (out == 0)) {
        return 0u;
    }

    x0 = (double)ad_x[0]; x1 = (double)ad_x[1]; x2 = (double)ad_x[2];
    y0 = (double)ad_y[0]; y1 = (double)ad_y[1]; y2 = (double)ad_y[2];

    xd0 = (double)disp_x[0]; xd1 = (double)disp_x[1]; xd2 = (double)disp_x[2];
    yd0 = (double)disp_y[0]; yd1 = (double)disp_y[1]; yd2 = (double)disp_y[2];

    det = (x0 - x2) * (y1 - y2) - (x1 - x2) * (y0 - y2);
    if ((det > -100.0) && (det < 100.0)) {
        return 0u;
    }

    out->dX_X = (float)(((xd0 - xd2) * (y1 - y2) - (xd1 - xd2) * (y0 - y2)) / det);
    out->dX_Y = (float)(((x0 - x2) * (xd1 - xd2) - (xd0 - xd2) * (x1 - x2)) / det);
    out->dX   = (float)((y0 * (x2 * xd1 - x1 * xd2) + y1 * (x0 * xd2 - x2 * xd0) + y2 * (x1 * xd0 - x0 * xd1)) / det);

    out->dY_X = (float)(((yd0 - yd2) * (y1 - y2) - (yd1 - yd2) * (y0 - y2)) / det);
    out->dY_Y = (float)(((x0 - x2) * (yd1 - yd2) - (yd0 - yd2) * (x1 - x2)) / det);
    out->dY   = (float)((y0 * (x2 * yd1 - x1 * yd2) + y1 * (x0 * yd2 - x2 * yd0) + y2 * (x1 * yd0 - x0 * yd1)) / det);

    return 1u;
}

static uint8_t IsFiniteCalibVal(float v)
{
    return ((v == v) && (v > -10000.0f) && (v < 10000.0f)) ? 1u : 0u;
}

static uint8_t IsCalibValid(const XPT2046_Calib_t *c)
{
    if (c == 0) {
        return 0u;
    }
    if (!IsFiniteCalibVal(c->dX_X) || !IsFiniteCalibVal(c->dX_Y) || !IsFiniteCalibVal(c->dX) ||
        !IsFiniteCalibVal(c->dY_X) || !IsFiniteCalibVal(c->dY_Y) || !IsFiniteCalibVal(c->dY)) {
        return 0u;
    }
    return 1u;
}

static uint32_t CalcRecChecksum(const XPT2046_CalibFlashRec_t *rec)
{
    const uint8_t *bytes;
    uint32_t word_count;
    uint32_t i;
    uint32_t word;
    uint32_t sum;

    bytes = (const uint8_t *)rec;
    word_count = (uint32_t)(sizeof(XPT2046_CalibFlashRec_t) / 4u) - 1u;
    sum = 0xA5A55A5Au;

    for (i = 0u; i < word_count; ++i) {
        memcpy(&word, bytes + (i * 4u), sizeof(word));
        sum = (sum * 33u) ^ word;
    }
    return sum;
}

uint8_t XPT2046_SolveCalib4Pt(const int16_t disp_x[4], const int16_t disp_y[4],
                              const uint16_t ad_x[4], const uint16_t ad_y[4],
                              XPT2046_Calib_t *out, float *max_err_px)
{
    double mx, my, mu, mv;
    double sxx, syy, sxy, sxu, syu, sxv, syv;
    double det;
    double a, b, c, d, e, f;
    double dx, dy, du, dv;
    double ex, ey, max_err;
    unsigned i;

    if ((disp_x == 0) || (disp_y == 0) || (ad_x == 0) || (ad_y == 0) || (out == 0)) {
        return 0u;
    }

    mx = 0.0; my = 0.0; mu = 0.0; mv = 0.0;
    for (i = 0u; i < 4u; ++i) {
        mx += (double)ad_x[i];
        my += (double)ad_y[i];
        mu += (double)disp_x[i];
        mv += (double)disp_y[i];
    }
    mx *= 0.25; my *= 0.25; mu *= 0.25; mv *= 0.25;

    sxx = 0.0; syy = 0.0; sxy = 0.0;
    sxu = 0.0; syu = 0.0; sxv = 0.0; syv = 0.0;
    for (i = 0u; i < 4u; ++i) {
        dx = (double)ad_x[i] - mx;
        dy = (double)ad_y[i] - my;
        du = (double)disp_x[i] - mu;
        dv = (double)disp_y[i] - mv;

        sxx += dx * dx;
        syy += dy * dy;
        sxy += dx * dy;
        sxu += dx * du;
        syu += dy * du;
        sxv += dx * dv;
        syv += dy * dv;
    }

    det = (sxx * syy) - (sxy * sxy);
    if (det < 10000.0) {
        return 0u;
    }

    a = ((syy * sxu) - (sxy * syu)) / det;
    b = ((-sxy * sxu) + (sxx * syu)) / det;
    c = mu - (a * mx) - (b * my);

    d = ((syy * sxv) - (sxy * syv)) / det;
    e = ((-sxy * sxv) + (sxx * syv)) / det;
    f = mv - (d * mx) - (e * my);

    max_err = 0.0;
    for (i = 0u; i < 4u; ++i) {
        ex = (a * (double)ad_x[i]) + (b * (double)ad_y[i]) + c - (double)disp_x[i];
        ey = (d * (double)ad_x[i]) + (e * (double)ad_y[i]) + f - (double)disp_y[i];
        if (ex < 0.0) { ex = -ex; }
        if (ey < 0.0) { ey = -ey; }
        if (ex > max_err) { max_err = ex; }
        if (ey > max_err) { max_err = ey; }
    }

    if (max_err_px != 0) {
        *max_err_px = (float)max_err;
    }
    if (max_err > 18.0) {
        return 0u;
    }

    out->dX_X = (float)a;
    out->dX_Y = (float)b;
    out->dX   = (float)c;
    out->dY_X = (float)d;
    out->dY_Y = (float)e;
    out->dY   = (float)f;

    return IsCalibValid(out);
}

uint8_t XPT2046_LoadCalibFromFlash(uint8_t scan_mode, uint16_t lcd_id)
{
    XPT2046_CalibFlashRec_t rec;

    memcpy(&rec, (const void *)XPT2046_CALIB_FLASH_ADDR, sizeof(rec));

    if (rec.magic != XPT2046_CALIB_MAGIC) {
        return 0u;
    }
    if (rec.version != XPT2046_CALIB_VERSION) {
        return 0u;
    }
    if (rec.scan_mode != (uint32_t)scan_mode) {
        return 0u;
    }
    if (rec.lcd_id != (uint32_t)lcd_id) {
        return 0u;
    }
    if (rec.checksum != CalcRecChecksum(&rec)) {
        return 0u;
    }
    if (!IsCalibValid(&rec.cal)) {
        return 0u;
    }

    s_active_calib = rec.cal;
    s_calib_from_flash = 1u;
    return 1u;
}

uint8_t XPT2046_SaveCalibToFlash(uint8_t scan_mode, uint16_t lcd_id,
                                 const XPT2046_Calib_t *cal)
{
    XPT2046_CalibFlashRec_t rec;
    uint32_t words[sizeof(XPT2046_CalibFlashRec_t) / 4u];
    uint32_t word_count;
    uint32_t i;
    uint32_t primask;
    FLASH_Status status;

    if (!IsCalibValid(cal)) {
        return 0u;
    }

    rec.magic     = XPT2046_CALIB_MAGIC;
    rec.version   = XPT2046_CALIB_VERSION;
    rec.scan_mode = (uint32_t)scan_mode;
    rec.lcd_id    = (uint32_t)lcd_id;
    rec.cal       = *cal;
    rec.checksum  = CalcRecChecksum(&rec);

    word_count = (uint32_t)(sizeof(rec) / 4u);
    memcpy(words, &rec, sizeof(rec));

    primask = __get_PRIMASK();
    __disable_irq();

    FLASH_Unlock();
    FLASH_ClearFlag(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPRTERR);

    status = FLASH_ErasePage(XPT2046_CALIB_FLASH_ADDR);
    if (status == FLASH_COMPLETE) {
        for (i = 0u; i < word_count; ++i) {
            status = FLASH_ProgramWord(XPT2046_CALIB_FLASH_ADDR + (i * 4u), words[i]);
            if (status != FLASH_COMPLETE) {
                break;
            }
        }
    }

    FLASH_Lock();
    __set_PRIMASK(primask);

    if (status != FLASH_COMPLETE) {
        return 0u;
    }
    if (memcmp((const void *)XPT2046_CALIB_FLASH_ADDR, &rec, sizeof(rec)) != 0) {
        return 0u;
    }

    s_calib_from_flash = 1u;
    return 1u;
}

uint8_t XPT2046_HasFlashCalib(void)
{
    return s_calib_from_flash;
}
