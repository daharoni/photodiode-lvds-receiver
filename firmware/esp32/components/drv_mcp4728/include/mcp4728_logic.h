/*
 * mcp4728_logic.h - pure-C (no ESP-IDF) MCP4728 register model and the
 * first-boot EEPROM provisioning logic. Host-tested in
 * firmware/esp32/test_host/test_dac_prov.c. PROPOSED; not run on hardware.
 *
 * Datasheet: Microchip DS22187E, docs/datasheets/mcp4728.pdf (Fig 5-15 p.45
 * Read reply, Table 4-2 p.24 factory EEPROM, s.5.6.3 p.36 Sequential Write).
 *
 * POR bit (byte 1 bit 6 of every Read-reply group, Fig 5-15 p.45): "1 = Set
 * (device is powered on with VDD > VPOR), 0 = powered off state". It is 1
 * during normal powered operation, so a set POR bit is NOT a reset indication
 * and nothing here looks at it. A DAC reset (3V3_D dip) is detected by
 * readback consistency of the live input registers (mcp4728_live_matches).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** One channel as returned by the Read command (DS22187E Fig 5-15 p.45). */
typedef struct {
    uint8_t vref;    /* 0 = VDD, 1 = internal 2.048 V (Table 4-3 p.25) */
    uint8_t pd;      /* power-down bits PD1:PD0, 0 = normal */
    uint8_t gain;    /* GX, 0 = x1 */
    uint16_t code;   /* 12-bit */
} mcp4728_ch_t;

typedef struct {
    mcp4728_ch_t input[4];    /* DAC input registers */
    mcp4728_ch_t eeprom[4];   /* power-on EEPROM contents */
    bool rdy;                 /* RDY/BSY bit of the first byte: 1 = EEPROM idle */
} mcp4728_regs_t;

/** Decode a 24-byte Read reply (Fig 5-15 p.45): per channel 6 bytes, input
 *  register (3) then EEPROM (3). Byte 1: RDY/BSY POR DAC1 DAC0 0 A2 A1 A0;
 *  byte 2: VREF PD1 PD0 GX D11..D8; byte 3: D7..D0. The POR bit is ignored.
 *  Returns false if a channel-select field does not match (framing check). */
bool mcp4728_decode(const uint8_t raw[24], mcp4728_regs_t *out);

/** README s.4 step 4 criteria applied to r->eeprom: C = VDD ref, PD 00,
 *  0xFFF; B = VDD ref, PD 00, 0x800; A and D PD 00 (normal mode). */
bool mcp4728_eeprom_defaults_ok(const mcp4728_regs_t *r);

/** True if input register ch is {VREF = VDD, PD 00, gain x1, code}. */
bool mcp4728_live_matches(const mcp4728_regs_t *r, uint8_t ch, uint16_t code);

/* ---- first-boot provisioning (decision 20, README s.4 step 4) ----------- */

typedef struct {
    /** Read command into *r; 0 = success. */
    int (*read)(mcp4728_regs_t *r, void *ctx);
    /** Sequential Write of the defaults, wait for the EEPROM write to end;
     *  0 = success. Called at most once per dacprov_state_t. */
    int (*write_defaults)(void *ctx);
    void *ctx;
} dacprov_ops_t;

typedef struct {
    bool attempted;       /* a write was started in this power cycle (see below) */
} dacprov_state_t;

typedef enum {
    DACPROV_ALREADY_OK = 0,   /* EEPROM already correct, nothing written */
    DACPROV_WRITTEN_OK,       /* written and the re-read matches */
    DACPROV_READ_FAILED,      /* first Read failed: nothing written */
    DACPROV_WRITE_FAILED,     /* the write command or its wait failed */
    DACPROV_VERIFY_FAILED,    /* written, but the re-read still differs: DAC_EEPROM fault */
    DACPROV_REFUSED_REPEAT,   /* EEPROM wrong but a write was already attempted this power cycle */
} dacprov_result_t;

/** Provision the EEPROM if it reads blank or wrong: Read, compare, at most one
 *  Sequential Write per *st (never a second one, whatever the outcome), re-read,
 *  compare. The caller must hold HV off (HV_DIS high) throughout; this function
 *  does no GPIO. *st persists across the boot step and the console command; the
 *  firmware also keeps it across software resets (RTC no-init memory) so a
 *  reset loop cannot repeat the write while the DAC stays powered. The final
 *  register image is returned in *last when non-NULL. */
dacprov_result_t dacprov_run(dacprov_state_t *st, const dacprov_ops_t *ops, mcp4728_regs_t *last);

const char *dacprov_result_name(dacprov_result_t r);

#ifdef __cplusplus
}
#endif
