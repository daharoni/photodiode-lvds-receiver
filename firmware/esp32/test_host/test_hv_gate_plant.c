/* test_hv_gate_plant.c - HV gate against a dynamic model of the decision-19 bias transfer.
 *
 * The plant is built here from the resistor values of the as-built netlist, independently of
 * board_pins.h, so a wrong firmware constant cannot hide behind a matching test constant:
 *   Vout = Vfb (1 + Rt/Rb(T) + Rt/Rd) - code/4096 x 3.3 V x Rt/Rd
 *   Rt = 4 x 2.05 M, Rd = R13 10 k + R14 150 k, Rb = R12 86.6 k + NTC 10 k B3950 (T)
 * It is NOT instantaneous: the output follows the commanded value with a first-order lag
 * (tau 100 ms) limited to a finite slew (40 V/s), and the ADC value the gate sees is stale
 * (a sample is latched every 100 ms from the plant as it was 100 ms earlier, so 100-200 ms old),
 * the way sense.c reports. All numbers are calculated or assumed; nothing is measured.
 *
 * Built twice (test_host/CMakeLists.txt): with the current constants (every target must reach ON
 * and never trip) and as test_hv_gate_plant_old with the pre-decision-19 constants
 * (0.01495 V/code, 104 V at 0xFFF, 150-code step, 400-code not-following, 10 s timeout), where the
 * same plant must NOT let every target reach ON, which shows the old numbers were wrong. */
#include <math.h>
#include "test_harness.h"
#include "hv_gate.h"
#include "board_pins.h"

#define PLANT_RT      8.2e6
#define PLANT_RD      160e3
#define PLANT_VFB     1.6
#define PLANT_TAU_S   0.100
#define PLANT_SLEW    40.0     /* V/s, finite */

static double plant_vtrue(int code, double temp_c)
{
    const double ntc = 10e3 * exp(3950.0 * (1.0 / (temp_c + 273.15) - 1.0 / 298.15));
    const double rb = 86.6e3 + ntc;
    return PLANT_VFB * (1.0 + PLANT_RT / rb + PLANT_RT / PLANT_RD) - (code / 4096.0) * 3.3 * PLANT_RT / PLANT_RD;
}

typedef struct {
    hvg_t g;
    hvg_in_t in;
    hvg_out_t out;
    uint32_t now;
    int code;
    double v;                 /* true plant bias */
    double temp_c;
    double hist[20];          /* plant bias every 10 ms, newest at hist[0] */
    double sampled;           /* ADC value latched at the last 100 ms boundary */
    uint32_t seq;
    fault_word_t faults;
    double peak_v;
    uint32_t on_ms;           /* ms from request to ON, 0 = never */
} sim_t;

static void sim_init(sim_t *s, double target_v, double hv_max, double temp_c)
{
    memset(s, 0, sizeof(*s));
    hvg_init(&s->g);
    s->code = 0xFFF;
    s->temp_c = temp_c;
    s->v = 5.0;
    for (int i = 0; i < 20; i++) s->hist[i] = 5.0;
    s->sampled = 5.0;
    s->in.dac_verified = s->in.adc_ok = s->in.sense_ok = true;
    s->in.hv_min_v = 100.0f;
    s->in.hv_max_v = (float)hv_max;
    s->in.hv_set_v = (float)target_v;
    s->in.ramp_target_v = (float)target_v;
    s->now = 1000;
}

static void sim_tick(sim_t *s)
{
    const double dt = 0.010;
    s->now += 10;
    /* plant: lag + slew toward the commanded bias (5 V when HV_DIS is high) */
    const double vt = hvg_hv_dis(&s->g) ? 5.0 : plant_vtrue(s->code, s->temp_c);
    double dv = (vt - s->v) * dt / PLANT_TAU_S;
    if (dv > PLANT_SLEW * dt) dv = PLANT_SLEW * dt;
    if (dv < -PLANT_SLEW * dt) dv = -PLANT_SLEW * dt;
    s->v += dv;
    if (s->v > s->peak_v) s->peak_v = s->v;
    for (int i = 19; i > 0; i--) s->hist[i] = s->hist[i - 1];
    s->hist[0] = s->v;
    if (s->now % 100 == 0) {
        s->sampled = s->hist[10];        /* stale: the plant as it was 100 ms before the latch */
        s->seq++;
    }
    s->in.now_ms = s->now;
    s->in.bias_v = (float)s->sampled;
    s->in.sample_seq = s->seq;
    s->in.dac_code = s->code;
    s->in.blocking_fault = (s->faults & FAULT_HV_BLOCKING_MASK) != 0;
    hvg_step(&s->g, &s->in, &s->out);
    s->faults |= s->out.fault_bits;
    hvg_cmd_t cmd;
    if (hvg_take_cmd(&s->g, &cmd)) {
        s->code = cmd.code;
        hvg_report(&s->g, cmd.gen, true);
    }
}

typedef struct { bool on; bool tripped; double peak; double final_v; uint32_t ms; } result_t;

static result_t ramp(double target, double hv_max, double temp_c, uint32_t limit_ms)
{
    sim_t s;
    sim_init(&s, target, hv_max, temp_c);
    s.in.now_ms = s.now;
    s.in.bias_v = 5.0f;
    hvg_request(&s.g, true, &s.in, 0.0f, 0.0f);
    uint32_t t0 = s.now;
    result_t r = {0};
    while ((s.now - t0) < limit_ms && hvg_state(&s.g) != HVG_ON && hvg_state(&s.g) != HVG_FAULT) sim_tick(&s);
    r.on = hvg_state(&s.g) == HVG_ON;
    r.tripped = s.faults != 0 || hvg_state(&s.g) == HVG_FAULT;
    r.ms = s.now - t0;
    if (r.on) {
        /* hold ON for 3 s: no trip, bias stays near the target */
        for (int i = 0; i < 300; i++) sim_tick(&s);
        r.tripped = s.faults != 0 || hvg_state(&s.g) != HVG_ON;
    }
    r.peak = s.peak_v;
    r.final_v = s.v;
    return r;
}

#ifndef EXPECT_FAILURE
TEST(plant_transfer_matches_board_constants)
{
    /* The firmware constants must equal the independently computed 25 C transfer. */
    ASSERT_NEAR(plant_vtrue(0xFFF, 25.0), BOARD_HV_V_AT_SAFE_CODE, 0.15);
    ASSERT_NEAR(plant_vtrue(0, 25.0), 219.42, 0.05);
    ASSERT_NEAR((plant_vtrue(0, 25.0) - plant_vtrue(0xFFF, 25.0)) / 4095.0, BOARD_HV_V_PER_CODE, 1e-5);
    ASSERT_NEAR(plant_vtrue(2048, 25.0), 134.86, 0.05);
}

TEST(gate_reaches_on_at_100_150_200_v_with_slewing_plant_and_stale_adc)
{
    const double targets[3] = {100.0, 150.0, 200.0};
    for (int i = 0; i < 3; i++) {
        result_t r = ramp(targets[i], 200.0, 25.0, HVG_RAMP_TIMEOUT_MS + 2000);
        printf("    target %.0f V: on=%d tripped=%d time %u ms peak %.1f V final %.1f V\n", targets[i], r.on,
               r.tripped, (unsigned)r.ms, r.peak, r.final_v);
        ASSERT_TRUE(r.on);
        ASSERT_TRUE(!r.tripped);
        ASSERT_NEAR(r.final_v, targets[i], 2.5);
        ASSERT_TRUE(r.peak < 205.0);                 /* never above hv_max + 5 V */
        ASSERT_TRUE(r.ms < HVG_RAMP_TIMEOUT_MS);
    }
}

TEST(gate_reaches_on_over_temperature)
{
    /* 0xFFF is 42.6 V at 15 C and 55.4 V at 35 C (0.642 V/C): the loop closes on the measured bias. */
    const double temps[2] = {15.0, 35.0};
    for (int i = 0; i < 2; i++) {
        result_t r = ramp(150.0, 200.0, temps[i], HVG_RAMP_TIMEOUT_MS + 2000);
        printf("    150 V at %.0f C: on=%d tripped=%d time %u ms peak %.1f V\n", temps[i], r.on, r.tripped,
               (unsigned)r.ms, r.peak);
        ASSERT_TRUE(r.on);
        ASSERT_TRUE(!r.tripped);
        ASSERT_NEAR(r.final_v, 150.0, 2.5);
    }
}

TEST(reaches_hv_max_at_the_temperature_corners)
{
    const double temps[2] = {15.0, 35.0};
    for (int i = 0; i < 2; i++) {
        result_t r = ramp(200.0, 200.0, temps[i], HVG_RAMP_TIMEOUT_MS + 2000);
        printf("    200 V at %.0f C: on=%d tripped=%d time %u ms peak %.1f V final %.1f V\n", temps[i], r.on, r.tripped,
               (unsigned)r.ms, r.peak, r.final_v);
        ASSERT_TRUE(r.on);
        ASSERT_TRUE(!r.tripped);
        ASSERT_NEAR(r.final_v, 200.0, 2.5);
    }
}

TEST(timeout_covers_the_longest_ramp_and_the_old_10s_did_not)
{
    /* Worst case: the top of the DAC range, 219 V with hv_max 220 (code 0 is 219.4 V at 25 C), from the 0xFFF
     * floor (50.3 V): 169 V / 20 V/s = 8.5 s plus the 1 s arrival dwell. Before decision 19 the floor was 104 V
     * and a 10 s timeout was enough. (At 15 C the top of the range is only 211.7 V, so 219 V is unreachable
     * there; the span is 169 V at any temperature.) */
    result_t r = ramp(219.0, 220.0, 25.0, HVG_RAMP_TIMEOUT_MS + 2000);
    printf("    219 V from the 25 C floor: on=%d tripped=%d time %u ms peak %.1f V\n", r.on, r.tripped, (unsigned)r.ms, r.peak);
    ASSERT_TRUE(r.on);
    ASSERT_TRUE(!r.tripped);
    ASSERT_TRUE(r.ms > 9000);                        /* a 10 s timeout leaves under 1 s of margin ... */
    ASSERT_TRUE(r.ms + 3000 < HVG_RAMP_TIMEOUT_MS);  /* ... 15 s keeps at least 3 s */
}
#else
TEST(variant_fails_on_the_decision_19_plant)
{
    const double targets[3] = {100.0, 150.0, 200.0};
    int bad = 0;
    for (int i = 0; i < 3; i++) {
        result_t r = ramp(targets[i], 200.0, 25.0, HVG_RAMP_TIMEOUT_MS + 2000);
        printf("    variant, target %.0f V: on=%d tripped=%d time %u ms peak %.1f V final %.1f V\n", targets[i],
               r.on, r.tripped, (unsigned)r.ms, r.peak, r.final_v);
        if (!r.on || r.tripped || fabs(r.final_v - targets[i]) > 2.5 || r.peak >= targets[i] + 5.0) bad++;
    }
    ASSERT_TRUE(bad >= 1);   /* the old numbers do not give a clean arrival at every target */
}
#endif

TH_MAIN
