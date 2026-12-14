/*
 * drv_mcp4728.c - MCP4728 driver. Datasheet: Microchip DS22187E (2010),
 * docs/datasheets/mcp4728.pdf. Every constant cites the page it was read on.
 * Status: PROPOSED, compiled but not run on hardware.
 */
#include "drv_mcp4728.h"
#include <string.h>
#include "board_i2c.h"
#include "board_pins.h"
#include "board_time.h"
#include "app_safety.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_system.h"
#include "fault.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "mcp4728";

/* Command bytes (first byte after the address), DS22187E Table 5-1 p.34:
 * Multi-Write = 0 1 0 0 0 DAC1 DAC0 UDAC (Fig 5-8 p.39);
 * Sequential Write = 0 1 0 1 0 DAC1 DAC0 UDAC (Fig 5-9 p.40). */
#define CMD_MULTI_WRITE     0x40
#define CMD_SEQ_WRITE       0x50
#define CMD_UDAC_UPLOAD     0x00   /* UDAC = 0: output updates (Table 4-3 p.25) */

/* Second data byte layout, Fig 5-8 p.39: VREF PD1 PD0 Gx D11..D8. */
#define VREF_VDD            0      /* Table 4-3 p.25 */
#define PD_NORMAL           0
#define GAIN_X1             0

/* LDAC (IO6) is held HIGH by drv_gpio_init(). With LDAC = 1 and UDAC = 0 the
 * selected channel's output updates at the last data byte's ACK and the other
 * channels are not touched (DS22187E Table 4-5 p.26, s.5.6.2 p.35). No LDAC
 * pulse is used (review finding 10; the simpler of the two options). */

#define I2C_TIMEOUT_MS      20     /* PROPOSED: a 24-byte read is ~0.6 ms at 400 kHz */
#define MUTEX_TIMEOUT_MS    100    /* PROPOSED */
#define EEPROM_WAIT_MS      60     /* TWRITE 50 ms max, DS22187E p.6 (25 typ) plus 10 ms margin */
#define EEPROM_FIRST_DELAY_MS 2    /* let RDY/BSY fall after the stop condition: PROPOSED */

static i2c_master_dev_handle_t s_dev;

static esp_err_t take(void)
{
    SemaphoreHandle_t m = board_i2c_mutex();
    if (!m || !s_dev) {
        return ESP_ERR_INVALID_STATE;
    }
    return xSemaphoreTake(m, ticks_at_least_1(MUTEX_TIMEOUT_MS)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}

static void give(void) { xSemaphoreGive(board_i2c_mutex()); }

esp_err_t mcp4728_init(void)
{
    i2c_master_bus_handle_t bus = board_i2c_bus();
    if (!bus) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_dev) {
        return ESP_OK;
    }
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BOARD_I2C_ADDR_MCP4728,
        .scl_speed_hz = BOARD_I2C_FREQ_HZ,
    };
    SemaphoreHandle_t m = board_i2c_mutex();
    if (m && xSemaphoreTake(m, ticks_at_least_1(MUTEX_TIMEOUT_MS)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    esp_err_t e = i2c_master_bus_add_device(bus, &cfg, &s_dev);
    if (m) {
        xSemaphoreGive(m);
    }
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "add device: %s", esp_err_to_name(e));
        return e;
    }
    /* RDY/BSY: open drain with an external pull-up (DS22187E s.3.5 p.30, about 100 k). */
    const gpio_config_t rdy = {
        .pin_bit_mask = 1ULL << BOARD_PIN_DAC_RDY,
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&rdy);
    /* LDAC is configured (output, high) by drv_gpio_init(). */
    return ESP_OK;
}

/* Last code written to (or read back from) each channel's input register.
 * -1 = unknown. A plain int per channel; updated after the I2C transfer. */
static volatile int s_last_code[4] = {-1, -1, -1, -1};

int mcp4728_last_code(uint8_t ch) { return ch < 4 ? s_last_code[ch] : -1; }

esp_err_t mcp4728_parse_read(const uint8_t raw[24], mcp4728_regs_t *out)
{
    /* Fig 5-15 p.45; decoding is pure C (mcp4728_logic.c). The POR bit is not examined: it is 1 in
     * normal powered operation (see mcp4728_logic.h). */
    return mcp4728_decode(raw, out) ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t mcp4728_read_all(mcp4728_regs_t *out)
{
    uint8_t raw[24];
    esp_err_t e = take();
    if (e != ESP_OK) {
        return e;
    }
    e = i2c_master_receive(s_dev, raw, sizeof(raw), I2C_TIMEOUT_MS);   /* address + R/W=1: Read command */
    give();
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "read: %s", esp_err_to_name(e));
        fault_set(FAULT_I2C_DAC);
        return e;
    }
    e = mcp4728_parse_read(raw, out);
    if (e == ESP_OK) {
        for (int i = 0; i < 4; i++) {
            s_last_code[i] = out->input[i].code;
        }
    }
    return e;
}

esp_err_t mcp4728_write_volatile(uint8_t ch, uint16_t code)
{
    if (ch > 3 || code > 0xFFF) {
        return ESP_ERR_INVALID_ARG;
    }
    const uint8_t buf[3] = {
        (uint8_t)(CMD_MULTI_WRITE | (ch << 1) | CMD_UDAC_UPLOAD),
        (uint8_t)((VREF_VDD << 7) | (PD_NORMAL << 5) | (GAIN_X1 << 4) | (code >> 8)),
        (uint8_t)(code & 0xFF),
    };
    esp_err_t e = take();
    if (e != ESP_OK) {
        return e;
    }
    e = i2c_master_transmit(s_dev, buf, sizeof(buf), I2C_TIMEOUT_MS);
    give();
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "write ch%u: %s", (unsigned)ch, esp_err_to_name(e));
        fault_set(FAULT_I2C_DAC);
        return e;
    }
    s_last_code[ch] = code;
    return ESP_OK;
}

static bool rdy_pin_high(void) { return gpio_get_level(BOARD_PIN_DAC_RDY) != 0; }

esp_err_t mcp4728_write_eeprom_defaults(void)
{
    /* Defaults per README s.4 step 4 and the coordinator contract. */
    static const uint16_t codes[4] = {0x000, BOARD_DAC_TH_ZERO_CODE, BOARD_DAC_HV_SAFE_CODE, 0x000};
    uint8_t buf[1 + 4 * 2];
    buf[0] = (uint8_t)(CMD_SEQ_WRITE | (MCP4728_CH_A << 1) | CMD_UDAC_UPLOAD);   /* start at channel A */
    for (int i = 0; i < 4; i++) {
        buf[1 + i * 2] = (uint8_t)((VREF_VDD << 7) | (PD_NORMAL << 5) | (GAIN_X1 << 4) | (codes[i] >> 8));
        buf[2 + i * 2] = (uint8_t)(codes[i] & 0xFF);
    }
    esp_err_t e = take();
    if (e != ESP_OK) {
        return e;
    }
    e = i2c_master_transmit(s_dev, buf, sizeof(buf), I2C_TIMEOUT_MS);   /* 9 bytes + address <= 10, p.40 */
    give();
    if (e != ESP_OK) {
        fault_set(FAULT_I2C_DAC);
        return e;
    }
    /* EEPROM programming starts at the 4th byte ACK of the last channel (Fig 5-9 note 2 p.40);
     * commands are ignored while RDY/BSY is low (s.5.6.3 p.36). Wait for the pin and the bit. */
    vTaskDelay(ticks_at_least_1(EEPROM_FIRST_DELAY_MS));
    TickType_t start = xTaskGetTickCount();
    for (;;) {
        if (rdy_pin_high()) {
            mcp4728_regs_t r;
            if (take() == ESP_OK) {
                uint8_t raw[24];
                esp_err_t re = i2c_master_receive(s_dev, raw, sizeof(raw), I2C_TIMEOUT_MS);
                give();
                if (re == ESP_OK && mcp4728_parse_read(raw, &r) == ESP_OK && r.rdy) {
                    break;
                }
            }
        }
        if ((xTaskGetTickCount() - start) > ticks_at_least_1(EEPROM_WAIT_MS)) {
            ESP_LOGE(TAG, "EEPROM write did not finish in %d ms", EEPROM_WAIT_MS);
            fault_set(FAULT_I2C_DAC);
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(ticks_at_least_1(1));
    }
    return ESP_OK;                       /* verification is the caller's re-read (mcp4728_provision) */
}

/* ---- provisioning wrapper (logic in mcp4728_logic.c, host-tested) ---------------- */
#define PROV_MAGIC 0xD4C0DE20u
static RTC_NOINIT_ATTR uint32_t s_prov_magic;      /* PROV_MAGIC = a write was attempted since the last power-on reset */

static int prov_read(mcp4728_regs_t *r, void *ctx) { (void)ctx; return mcp4728_read_all(r) == ESP_OK ? 0 : -1; }
static int prov_write(void *ctx) { (void)ctx; return mcp4728_write_eeprom_defaults() == ESP_OK ? 0 : -1; }

esp_err_t mcp4728_provision(dacprov_result_t *res, mcp4728_regs_t *last)
{
    dacprov_result_t dummy;
    if (!res) {
        res = &dummy;
    }
    if (app_safety_hv_enabled()) {
        return ESP_ERR_INVALID_STATE;       /* HV must be off for the whole procedure */
    }
    static bool s_checked;
    if (!s_checked) {                       /* once per boot, or a console call would clear the flag again */
        s_checked = true;
        if (esp_reset_reason() == ESP_RST_POWERON) {
            s_prov_magic = 0;               /* RTC memory content is undefined after a power-on reset */
        }
    }
    dacprov_state_t st = {.attempted = (s_prov_magic == PROV_MAGIC)};
    const dacprov_ops_t ops = {.read = prov_read, .write_defaults = prov_write, .ctx = NULL};
    *res = dacprov_run(&st, &ops, last);
    if (st.attempted) {
        s_prov_magic = PROV_MAGIC;
    }
    switch (*res) {
    case DACPROV_ALREADY_OK:
    case DACPROV_WRITTEN_OK:
        return ESP_OK;
    case DACPROV_READ_FAILED:
        return ESP_FAIL;                    /* FAULT_I2C_DAC already set by mcp4728_read_all */
    default:
        fault_set(FAULT_DAC_EEPROM);
        ESP_LOGE(TAG, "EEPROM provisioning: %s", dacprov_result_name(*res));
        return ESP_FAIL;
    }
}

esp_err_t mcp4728_readback_verify(uint8_t ch, uint16_t code)
{
    if (ch > 3) {
        return ESP_ERR_INVALID_ARG;
    }
    mcp4728_regs_t r;
    esp_err_t e = mcp4728_read_all(&r);
    if (e != ESP_OK) {
        return e;
    }
    const mcp4728_ch_t *c = &r.input[ch];
    if (!mcp4728_live_matches(&r, ch, code)) {
        ESP_LOGE(TAG, "readback ch%u: code 0x%03x vref %u pd %u, expected 0x%03x", (unsigned)ch,
                 (unsigned)c->code, (unsigned)c->vref, (unsigned)c->pd, (unsigned)code);
        fault_set(FAULT_I2C_DAC);
        return ESP_FAIL;
    }
    return ESP_OK;
}
