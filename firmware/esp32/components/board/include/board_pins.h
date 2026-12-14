/* Board pin and constant map. Source: firmware/esp32/README.md s.1 (PROPOSED
 * hardware, docs/schematic/ sheets). Nothing here is measured. */
#pragma once

#define BOARD_PIN_HV_DIS      0   /* HIGH or Hi-Z = APD supply OFF. Written only by app_safety. */
#define BOARD_PIN_SHDN_N      1   /* TLV3605 shutdown, active low; pull-up keeps comparator on */
#define BOARD_PIN_I2C_SDA     2
#define BOARD_PIN_I2C_SCL     3
#define BOARD_PIN_CC1_SENSE   4   /* ADC1_CH4 */
#define BOARD_PIN_CC2_SENSE   5   /* ADC1_CH5 */
#define BOARD_PIN_DAC_LDAC    6
#define BOARD_PIN_AUX         7
#define BOARD_PIN_BOOT        9
#define BOARD_PIN_USB_DN      12
#define BOARD_PIN_USB_DP      13
#define BOARD_PIN_CAN_RX      18  /* swapped 2026-10-10 */
#define BOARD_PIN_CAN_TX      19
#define BOARD_PIN_TIA_CTRL    20  /* 1 = 20k, 0 = 5k; pull-up gives 20k */
#define BOARD_PIN_DAC_RDY     22  /* MCP4728 RDY/BSY, open drain */
#define BOARD_PIN_LED         23

#define BOARD_I2C_ADDR_MCP4728 0x60
#define BOARD_I2C_ADDR_ADS1115 0x48
/* 400 kHz fast mode: MCP4728 DS22187E p.1 (standard/fast/high-speed) and
 * ADS1115 SBAS444E (I2C timing table, fast mode) both support it. VERIFIED
 * by text search of docs/datasheets; the 4.7 k pull-up rise time at 400 kHz is
 * UNRESOLVED (not calculated). */
#define BOARD_I2C_FREQ_HZ      400000

#define BOARD_CAN_BITRATE      125000  /* protocol doc s.1 */

/* MCP4728 channel map (README s.1): index 0=A, 1=B, 2=C, 3=D */
#define BOARD_DAC_CH_TH        1   /* channel B = DAC_TH */
#define BOARD_DAC_CH_HV        2   /* channel C = DAC_HV */

/* ADS1115 channel map */
#define BOARD_ADC_AIN_HV_MON   0
#define BOARD_ADC_AIN_RSSI     1
#define BOARD_ADC_AIN_VTH_MON  2
#define BOARD_ADC_AIN_GND      3

#define BOARD_HV_MON_DIVIDER   101.0f   /* bias = AIN0 x 101 */

/* Safe DAC codes (README s.4 steps 4-5) */
#define BOARD_DAC_HV_SAFE_CODE 0xFFF    /* minimum bias */
#define BOARD_DAC_TH_ZERO_CODE 0x800    /* zero threshold offset */

/* ---- DAC_HV -> APD bias transfer (decision 19, calculated, NOT measured) ----
 * The one place these numbers live; hv_gate, app_range, range_m_est, the
 * self-test and the host tests all use BOARD_HV_V_PER_CODE and
 * BOARD_HV_V_AT_SAFE_CODE. Derived from the as-built netlist (kicad-cli
 * export 2026-12-14) and docs/calculations/apd-bias-design.md s.3b / tools/
 * apd_bias_design.py (LT8365 Rev. A p.3, VFB = 1.6 V):
 *   Vout = Vfb (1 + Rt/Rb + Rt/Rd) - Vdac Rt/Rd,  Vdac = code/4096 x VDD
 *   Rt = R8+R9+R10+R11 = 4 x 2.05 M = 8.2 M, Rd = R13 10 k + R14 150 k = 160 k
 *   (RV1/R15 pot leg is DNP), Rb = R12 86.6 k + TH1 10 k at 25 C = 96.6 k,
 *   VDD = 3.3 V (MCP4728 VREF = VDD).
 * => 41.29 mV of bias per code (the bias FALLS as the code rises), code 0 =
 *    219.4 V, 0xFFF = 50.33 V at 25 C. Temperature: +0.642 V/C of bias at a
 *    fixed code (design value of the NTC network), so 0xFFF is about 42.6 V at
 *    15 C and 55.4 V at 35 C; Vfb tolerance (1.568-1.636 V, LT8365 p.3) moves
 *    the whole curve by about +-4.8 V and VDD tolerance changes the per-code
 *    slope in proportion. Nominal 25 C values below. PROPOSED until G1. */
#define BOARD_HV_RT_OHM        8.2e6f
#define BOARD_HV_RD_OHM        160.0e3f
#define BOARD_HV_RB25_OHM      96.6e3f
#define BOARD_HV_VFB_V         1.6f
#define BOARD_DAC_VREF_V       3.3f
#ifndef BOARD_HV_V_PER_CODE     /* the guards let the host tests rebuild with the pre-decision-19 numbers */
#define BOARD_HV_V_PER_CODE    (BOARD_DAC_VREF_V / 4096.0f * BOARD_HV_RT_OHM / BOARD_HV_RD_OHM)   /* 0.041290 V */
#endif
/* Bias at DAC_HV = 0xFFF at the cold end (15 C), 42.6 V (apd_bias_design.py, calculated, Vfb tolerance not
 * included): reference of the open-loop code bound, so the loop can always reach hv_max when cold. */
#ifndef BOARD_HV_V_AT_SAFE_CODE_COLD
#define BOARD_HV_V_AT_SAFE_CODE_COLD 42.6f
#endif
/* Bias at DAC_HV = 0xFFF (minimum bias) at 25 C: 50.33 V. Used for the
 * open-loop code bound (hv_gate.h) and as the expected floor. */
#ifndef BOARD_HV_V_AT_SAFE_CODE
#define BOARD_HV_V_AT_SAFE_CODE (BOARD_HV_VFB_V * (1.0f + BOARD_HV_RT_OHM / BOARD_HV_RB25_OHM + \
                                                   BOARD_HV_RT_OHM / BOARD_HV_RD_OHM) - 4095.0f * BOARD_HV_V_PER_CODE)
#endif
