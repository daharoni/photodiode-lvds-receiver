/*
 * drv_mcp4728.h - MCP4728 quad 12-bit DAC driver (I2C 0x60).
 *
 * Datasheet: Microchip DS22187E (2010), docs/datasheets/mcp4728.pdf, read
 * from the PDF text for this file. Status: PROPOSED; not run on hardware.
 * DAC_TH = channel B (index 1), DAC_HV = channel C (index 2) (board contract).
 * All I2C transactions take board_i2c_mutex(). Failures set FAULT_I2C_DAC.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "mcp4728_logic.h"   /* mcp4728_regs_t, mcp4728_eeprom_defaults_ok, dacprov_* (pure C) */

#ifdef __cplusplus
extern "C" {
#endif

#define MCP4728_CH_A 0
#define MCP4728_CH_B 1   /* DAC_TH */
#define MCP4728_CH_C 2   /* DAC_HV */
#define MCP4728_CH_D 3

/** Add the I2C device (0x60, 400 kHz) to board_i2c_bus() and configure
 *  RDY/BSY (input). LDAC is configured by drv_gpio_init() (output, held
 *  high). Needs board_i2c_init() first. */
esp_err_t mcp4728_init(void);

/** Read command (R/W = 1, 24 bytes): DS22187E s.5.6.9 p.37 and Fig 5-15 p.45.
 *  NOT the General Call Read (that only returns address bits, s.5.4.4).
 *  ESP_ERR_INVALID_RESPONSE if the channel-select bits of a returned byte
 *  do not match the expected channel (framing check, PROPOSED). */
esp_err_t mcp4728_read_all(mcp4728_regs_t *out);

/** Volatile write of one channel's input register and output (EEPROM untouched):
 *  Multi-Write, UDAC = 0 (output updates at the 4th byte ACK, DS22187E s.5.6.2
 *  p.35 and Fig 5-8 p.39) with LDAC held high so only this channel updates
 *  (Table 4-5 p.26), VREF = VDD, PD = 00, gain x1. ch 0..3, code 0..0xFFF, else ESP_ERR_INVALID_ARG. */
esp_err_t mcp4728_write_volatile(uint8_t ch, uint16_t code);

/** Program the power-on defaults into EEPROM with the Sequential Write command
 *  (s.5.6.3 p.36, Fig 5-9 p.40): A normal 0, B 0x800, C 0xFFF, D normal 0, all
 *  VREF = VDD, PD = 00, gain x1. Waits for RDY/BSY (pin and bit) up to 60 ms
 *  (TWRITE 25 ms typ, 50 ms max, p.6). Does not verify and does not guard
 *  against repeats: use mcp4728_provision(). Does not touch HV_DIS. */
esp_err_t mcp4728_write_eeprom_defaults(void);

/** First-boot provisioning (decision 20, README s.4 step 4): Read, compare the
 *  EEPROM with the defaults, and only if it differs do one Sequential Write,
 *  wait, re-read and compare (dacprov_run). Refuses (ESP_ERR_INVALID_STATE,
 *  nothing done) while HV is enabled. At most one write per power cycle: the
 *  attempt flag lives in RTC no-init memory, survives software, watchdog and
 *  brown-out resets and is cleared by a power-on reset, so a reset loop cannot
 *  repeat the write. Returns ESP_OK for ALREADY_OK and WRITTEN_OK, otherwise
 *  ESP_FAIL (or the I2C error) with *res set; FAULT_DAC_EEPROM is latched for
 *  WRITE_FAILED, VERIFY_FAILED and REFUSED_REPEAT, FAULT_I2C_DAC by the I2C
 *  helpers. *last gets the last register image read (may be NULL). */
esp_err_t mcp4728_provision(dacprov_result_t *res, mcp4728_regs_t *last);

/** Read back and require input[ch] == {vref 0, pd 0, gain x1, code} (mcp4728_live_matches). Sets FAULT_I2C_DAC
 *  on mismatch (protocol s.5 bit 0). ESP_FAIL on mismatch. */
esp_err_t mcp4728_readback_verify(uint8_t ch, uint16_t code);

/** Last code written (or read back) for channel ch, -1 if unknown. Does no
 *  I2C. Review finding 9: lets app_safety walk down from the real code. */
int mcp4728_last_code(uint8_t ch);

/** Pure parser of a 24-byte Read response (exposed for tests). */
esp_err_t mcp4728_parse_read(const uint8_t raw[24], mcp4728_regs_t *out);

#ifdef __cplusplus
}
#endif
