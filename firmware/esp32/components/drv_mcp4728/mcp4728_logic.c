/* mcp4728_logic.c - pure-C part of the MCP4728 driver, see mcp4728_logic.h. */
#include "mcp4728_logic.h"
#include "board_pins.h"

#define VREF_VDD   0
#define PD_NORMAL  0
#define GAIN_X1    0

bool mcp4728_decode(const uint8_t raw[24], mcp4728_regs_t *out)
{
    for (int ch = 0; ch < 4; ch++) {
        for (int k = 0; k < 2; k++) {
            const uint8_t *p = raw + ch * 6 + k * 3;
            if (((p[0] >> 4) & 3) != ch) {
                return false;                 /* DAC1:DAC0 of byte 1; RDY (bit 7) and POR (bit 6) are not examined per channel */
            }
            mcp4728_ch_t *c = k == 0 ? &out->input[ch] : &out->eeprom[ch];
            c->vref = (p[1] >> 7) & 1;
            c->pd = (p[1] >> 5) & 3;
            c->gain = (p[1] >> 4) & 1;
            c->code = (uint16_t)(((p[1] & 0x0F) << 8) | p[2]);
        }
    }
    out->rdy = (raw[0] >> 7) & 1;
    return true;
}

bool mcp4728_eeprom_defaults_ok(const mcp4728_regs_t *r)
{
    const mcp4728_ch_t *a = &r->eeprom[0], *b = &r->eeprom[BOARD_DAC_CH_TH];
    const mcp4728_ch_t *c = &r->eeprom[BOARD_DAC_CH_HV], *d = &r->eeprom[3];
    return c->vref == VREF_VDD && c->pd == PD_NORMAL && c->code == BOARD_DAC_HV_SAFE_CODE &&
           b->vref == VREF_VDD && b->pd == PD_NORMAL && b->code == BOARD_DAC_TH_ZERO_CODE &&
           a->pd == PD_NORMAL && d->pd == PD_NORMAL;                      /* README s.4 step 4 */
}

bool mcp4728_live_matches(const mcp4728_regs_t *r, uint8_t ch, uint16_t code)
{
    if (ch > 3) {
        return false;
    }
    const mcp4728_ch_t *c = &r->input[ch];
    return c->vref == VREF_VDD && c->pd == PD_NORMAL && c->gain == GAIN_X1 && c->code == code;
}

dacprov_result_t dacprov_run(dacprov_state_t *st, const dacprov_ops_t *ops, mcp4728_regs_t *last)
{
    mcp4728_regs_t r;
    if (ops->read(&r, ops->ctx) != 0) {
        return DACPROV_READ_FAILED;
    }
    if (last) {
        *last = r;
    }
    if (mcp4728_eeprom_defaults_ok(&r)) {
        return DACPROV_ALREADY_OK;
    }
    if (st->attempted) {
        return DACPROV_REFUSED_REPEAT;        /* no second write in this power cycle */
    }
    st->attempted = true;                     /* set before the write: a hang or reset mid-write still counts */
    if (ops->write_defaults(ops->ctx) != 0) {
        return DACPROV_WRITE_FAILED;
    }
    if (ops->read(&r, ops->ctx) != 0) {
        return DACPROV_VERIFY_FAILED;         /* cannot prove it: treated as not provisioned */
    }
    if (last) {
        *last = r;
    }
    return mcp4728_eeprom_defaults_ok(&r) ? DACPROV_WRITTEN_OK : DACPROV_VERIFY_FAILED;
}

const char *dacprov_result_name(dacprov_result_t r)
{
    static const char *const n[] = {"already ok", "written", "read failed", "write failed", "verify failed",
                                    "refused (already attempted this power cycle)"};
    return (unsigned)r <= DACPROV_REFUSED_REPEAT ? n[r] : "?";
}
