/* test_hv_gate.c - host tests of the HV gate state machine (hv_gate.c).
 * Plant model: bias = 104 V + (0xFFF - code) x 14.95 mV while HV_DIS is low
 * (PROPOSED numbers from README s.1; not measured), 5 V while it is high.
 * These tests exercise the logic only; nothing here says anything about the
 * real supply. */
#include "test_harness.h"
#include "hv_gate.h"
#include "board_pins.h"

typedef struct {
    hvg_t g;
    hvg_in_t in;
    hvg_out_t out;
    uint32_t now;
    int code;                 /* DAC_HV code as the plant sees it */
    int fail_next_writes;     /* executor failures to inject */
    bool hold_executor;       /* executor does nothing */
    bool stuck_bias;          /* HV_MON ignores the DAC */
    float stuck_v;
    float plant_gain;         /* fraction of the nominal bias change the plant delivers */
    float plant_max_v;
    fault_word_t faults;      /* latched fault word, as app_safety would hold it */
    int min_code_written;
    int n_writes;
    bool dis_low_seen_without_arm;
    bool arm_ok_seen;
} ctx_t;

static void ctx_init(ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hvg_init(&c->g);
    c->code = 0xFFF;
    c->plant_gain = 1.0f;
    c->plant_max_v = 1000.0f;
    c->min_code_written = 0xFFF;
    c->in.dac_verified = true;
    c->in.adc_ok = true;
    c->in.sense_ok = true;
    c->in.hv_min_v = 100.0f;
    c->in.hv_max_v = 200.0f;
    c->in.hv_set_v = 150.0f;
    c->in.ramp_target_v = 150.0f;
    c->now = 1000;
}

static float plant_bias(const ctx_t *c)
{
    if (c->stuck_bias) return c->stuck_v;
    if (hvg_hv_dis(&c->g)) return 5.0f;
    float v = 1.6*(1+8200.0/96.6+8200.0/160.1) - 3.3*c->code/4096.0*8200.0/160.1;
    return v > c->plant_max_v ? c->plant_max_v : v;
}

static void tick(ctx_t *c)
{
    c->now += 10;
    c->in.now_ms = c->now;
    c->in.bias_v = plant_bias(c);
    c->in.sample_seq = c->now / 100;
    c->in.dac_code = c->code;
    c->in.blocking_fault = (c->faults & FAULT_HV_BLOCKING_MASK) != 0;
    hvg_step(&c->g, &c->in, &c->out);
    c->faults |= c->out.fault_bits;
    if (c->out.adc_bad) c->in.adc_ok = false;
    /* executor */
    hvg_cmd_t cmd;
    if (!c->hold_executor && hvg_take_cmd(&c->g, &cmd)) {
        bool ok = true;
        if (c->fail_next_writes > 0) { c->fail_next_writes--; ok = false; }
        if (ok) {
            c->code = cmd.code;
            c->n_writes++;
            if (cmd.kind != HVG_CMD_ARM && cmd.kind != HVG_CMD_SAFE && cmd.code < c->min_code_written)
                c->min_code_written = cmd.code;
        }
        hvg_report(&c->g, cmd.gen, ok);
    }
}

static void run_ms(ctx_t *c, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10) tick(c);
}

static void run_until_state(ctx_t *c, hvg_state_t s, uint32_t max_ms)
{
    for (uint32_t t = 0; t < max_ms && hvg_state(&c->g) != s; t += 10) tick(c);
}

static bool request(ctx_t *c, bool on, float cap, float target)
{
    c->in.now_ms = c->now;
    c->in.bias_v = plant_bias(c);
    c->in.blocking_fault = (c->faults & FAULT_HV_BLOCKING_MASK) != 0;
    return hvg_request(&c->g, on, &c->in, cap, target);
}

int main(void){
 for(int target=100;target<=200;target+=50){
 ctx_t c;ctx_init(&c);request(&c,true,target==100?120:0,target);
 for(int i=0;i<1200;i++){
 int prior=c.code; tick(&c);
 if(c.code!=prior || c.g.state==HVG_ON || c.g.state==HVG_FAULT)
 printf("%d ms=%d code=%d V=%.2f state=%s %s\n",target,c.now,c.code,plant_bias(&c),hvg_state_name(c.g.state),hvg_reason_name(c.g.last_reason));
 if(c.g.state==HVG_ON || c.g.state==HVG_FAULT)break;
 }
 }
}
