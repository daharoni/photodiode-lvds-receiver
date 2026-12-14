/* test_dac_prov.c - host tests of the MCP4728 first-boot provisioning logic and register model
 * (drv_mcp4728/mcp4728_logic.c; decision 20, README s.4 step 4). A fake DAC stands in for the
 * I2C part; nothing here has run against a real MCP4728. */
#include "test_harness.h"
#include "mcp4728_logic.h"
#include "board_pins.h"

typedef struct {
    mcp4728_regs_t regs;
    int reads, writes;
    int fail_read_at;        /* 1-based read index that fails, 0 = never */
    bool fail_write;
    bool write_has_effect;   /* false: the EEPROM stays as it was (stuck part) */
} fake_t;

static void blank_regs(mcp4728_regs_t *r)
{
    memset(r, 0, sizeof(*r));
    for (int i = 0; i < 4; i++) {
        r->eeprom[i].vref = 1;      /* DS22187E Table 4-2 p.24: factory EEPROM is code 0 with VREF = internal 2.048 V */
        r->input[i].vref = 1;
    }
}

static void good_regs(mcp4728_regs_t *r)
{
    memset(r, 0, sizeof(*r));       /* VREF = VDD, PD 00, gain x1, code 0 on A and D */
    r->eeprom[BOARD_DAC_CH_HV].code = BOARD_DAC_HV_SAFE_CODE;
    r->eeprom[BOARD_DAC_CH_TH].code = BOARD_DAC_TH_ZERO_CODE;
    for (int i = 0; i < 4; i++) r->input[i] = r->eeprom[i];
}

static void blank(fake_t *f) { memset(f, 0, sizeof(*f)); blank_regs(&f->regs); f->write_has_effect = true; }
static void good(fake_t *f) { memset(f, 0, sizeof(*f)); good_regs(&f->regs); f->write_has_effect = true; }

static int fk_read(mcp4728_regs_t *r, void *ctx)
{
    fake_t *f = ctx;
    f->reads++;
    if (f->fail_read_at && f->reads == f->fail_read_at) return -1;
    *r = f->regs;
    return 0;
}

static int fk_write(void *ctx)
{
    fake_t *f = ctx;
    f->writes++;
    if (f->fail_write) return -1;
    if (f->write_has_effect) good_regs(&f->regs);
    return 0;
}

static dacprov_result_t run(dacprov_state_t *st, fake_t *f)
{
    dacprov_ops_t ops = {.read = fk_read, .write_defaults = fk_write, .ctx = f};
    return dacprov_run(st, &ops, NULL);
}

TEST(blank_part_is_provisioned_once_and_verified)
{
    fake_t f; blank(&f);
    ASSERT_TRUE(!mcp4728_eeprom_defaults_ok(&f.regs));
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_WRITTEN_OK);
    ASSERT_EQ(f.writes, 1);
    ASSERT_EQ(f.reads, 2);                              /* Read, write, re-read */
    ASSERT_TRUE(mcp4728_eeprom_defaults_ok(&f.regs));
    ASSERT_EQ(f.regs.eeprom[BOARD_DAC_CH_HV].code, 0xFFF);
    ASSERT_EQ(f.regs.eeprom[BOARD_DAC_CH_TH].code, 0x800);
}

TEST(correct_part_is_not_written)
{
    fake_t f; good(&f);
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_ALREADY_OK);
    ASSERT_EQ(f.writes, 0);
    ASSERT_EQ(f.reads, 1);
    ASSERT_TRUE(!st.attempted);
}

TEST(wrong_channel_c_code_is_provisioned)
{
    fake_t f; good(&f);
    f.regs.eeprom[BOARD_DAC_CH_HV].code = 0;            /* blank channel C only: maximum bias if it were loaded */
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_WRITTEN_OK);
    ASSERT_EQ(f.writes, 1);
}

TEST(reread_still_wrong_gives_verify_failed_and_no_second_write)
{
    fake_t f; blank(&f);
    f.write_has_effect = false;                          /* write acknowledged but the EEPROM does not change */
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_VERIFY_FAILED);      /* the caller latches DAC_EEPROM */
    ASSERT_EQ(f.writes, 1);
    /* a second call in the same power cycle (console `dac provision confirm`, or a reboot into the same
     * RTC flag) must not write again */
    ASSERT_EQ(run(&st, &f), DACPROV_REFUSED_REPEAT);
    ASSERT_EQ(run(&st, &f), DACPROV_REFUSED_REPEAT);
    ASSERT_EQ(f.writes, 1);
}

TEST(write_failure_counts_as_the_attempt)
{
    fake_t f; blank(&f);
    f.fail_write = true;
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_WRITE_FAILED);
    ASSERT_TRUE(st.attempted);
    f.fail_write = false;
    ASSERT_EQ(run(&st, &f), DACPROV_REFUSED_REPEAT);
    ASSERT_EQ(f.writes, 1);
}

TEST(read_failure_writes_nothing)
{
    fake_t f; blank(&f);
    f.fail_read_at = 1;
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_READ_FAILED);
    ASSERT_EQ(f.writes, 0);
    ASSERT_TRUE(!st.attempted);
}

TEST(reread_failure_after_write_is_not_provisioned)
{
    fake_t f; blank(&f);
    f.fail_read_at = 2;
    dacprov_state_t st = {0};
    ASSERT_EQ(run(&st, &f), DACPROV_VERIFY_FAILED);
    ASSERT_EQ(f.writes, 1);
}

TEST(attempt_flag_carried_over_a_software_reset_blocks_the_write)
{
    fake_t f; blank(&f);
    dacprov_state_t st = {.attempted = true};            /* RTC flag survived a reset loop */
    ASSERT_EQ(run(&st, &f), DACPROV_REFUSED_REPEAT);
    ASSERT_EQ(f.writes, 0);
}

/* ---- POR bit and register decode ---- */
static void build_raw(uint8_t raw[24], uint8_t por, uint8_t rdy, const mcp4728_regs_t *r)
{
    for (int ch = 0; ch < 4; ch++) {
        for (int k = 0; k < 2; k++) {
            const mcp4728_ch_t *c = k == 0 ? &r->input[ch] : &r->eeprom[ch];
            uint8_t *p = raw + ch * 6 + k * 3;
            p[0] = (uint8_t)((rdy << 7) | (por << 6) | (ch << 4));
            p[1] = (uint8_t)((c->vref << 7) | (c->pd << 5) | (c->gain << 4) | (c->code >> 8));
            p[2] = (uint8_t)(c->code & 0xFF);
        }
    }
}

TEST(por_bit_set_is_normal_operation_and_is_ignored)
{
    /* DS22187E Fig 5-15 p.45: POR = 1 means powered on with VDD > VPOR. A reply with POR set in every
     * group must decode to the same registers as one with POR clear, and must not look like a reset. */
    fake_t f; good(&f);
    f.regs.input[BOARD_DAC_CH_HV].code = 3000;
    uint8_t a[24], b[24];
    build_raw(a, 1, 1, &f.regs);
    build_raw(b, 0, 1, &f.regs);
    mcp4728_regs_t ra, rb;
    ASSERT_TRUE(mcp4728_decode(a, &ra));
    ASSERT_TRUE(mcp4728_decode(b, &rb));
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(ra.input[i].code, rb.input[i].code);
        ASSERT_EQ(ra.eeprom[i].code, rb.eeprom[i].code);
        ASSERT_EQ(ra.input[i].vref, rb.input[i].vref);
        ASSERT_EQ(ra.eeprom[i].pd, rb.eeprom[i].pd);
    }
    ASSERT_TRUE(mcp4728_eeprom_defaults_ok(&ra));
    ASSERT_TRUE(mcp4728_live_matches(&ra, BOARD_DAC_CH_HV, 3000));
    ASSERT_TRUE(ra.rdy);
}

TEST(decode_rejects_wrong_channel_field)
{
    fake_t f; good(&f);
    uint8_t raw[24];
    build_raw(raw, 1, 1, &f.regs);
    raw[6] ^= 0x10;                                      /* channel B group claims channel A */
    mcp4728_regs_t r;
    ASSERT_TRUE(!mcp4728_decode(raw, &r));
}

TEST(live_register_consistency_catches_a_reset_dac)
{
    fake_t f; good(&f);
    f.regs.input[BOARD_DAC_CH_HV].code = 1700;
    ASSERT_TRUE(mcp4728_live_matches(&f.regs, BOARD_DAC_CH_HV, 1700));
    /* DAC reset: input register reloaded from EEPROM (0xFFF) while the firmware believes 1700 */
    f.regs.input[BOARD_DAC_CH_HV] = f.regs.eeprom[BOARD_DAC_CH_HV];
    ASSERT_TRUE(!mcp4728_live_matches(&f.regs, BOARD_DAC_CH_HV, 1700));
    ASSERT_TRUE(mcp4728_live_matches(&f.regs, BOARD_DAC_CH_HV, 0xFFF));
    f.regs.input[BOARD_DAC_CH_HV].pd = 1;                /* power-down is never acceptable */
    ASSERT_TRUE(!mcp4728_live_matches(&f.regs, BOARD_DAC_CH_HV, 0xFFF));
    ASSERT_TRUE(!mcp4728_live_matches(&f.regs, 4, 0));
}

TH_MAIN
