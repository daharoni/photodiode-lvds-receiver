"""Hand calculations for decision 35 (EN divider from 3V3_D, separate OVP divider, discharge time). PROPOSED, not simulated, not measured."""
import math, itertools
# ---- OVP: separate divider HV_OUT -> Rt (2 x 4.99M) -> OVP_REF -> Rb -> GND, Cb on OVP_REF
VREF = dict(nom=1.240, min25=1.228, max25=1.252, minT=1.215, maxT=1.265)   # TLV431AI, SLVS139Z table 5.6
IREF_MAX = 0.5e-6                                                          # TLV431A Iref max
def trip(rt, rb, vref, iref=0.0):
    return vref * (1 + rt / rb) + iref * rt
for rb_nom, tol_b in [(53.6e3, 0.001), (54.9e3, 0.001), (54.2e3, 0.001)]:
    rt_nom = 2 * 4.99e6
    print(f"Rb {rb_nom/1e3:.1f}k: nominal trip {trip(rt_nom, rb_nom, VREF['nom']):.1f} V")
rt_nom, rb_nom = 2 * 4.99e6, 54.2e3   # first draft (rejected: Iref x 10 M widens the band); adopted values in the variants table
lo = min(trip(rt_nom*(1+a), rb_nom*(1+b), v, i) for a in (-.01,.01) for b in (-.001,.001) for v in (VREF['minT'],) for i in (0,))
hi = max(trip(rt_nom*(1+a), rb_nom*(1+b), v, i) for a in (-.01,.01) for b in (-.001,.001) for v in (VREF['maxT'],) for i in (IREF_MAX,))
print(f"Rb 54.2k 0.1%, Rt 1%, TLV431AI full temp, Iref 0..0.5uA: trip band {lo:.1f} .. {hi:.1f} V")
# step response of the OVP tap: tau = (Rt||Rb) * (Cb + Cstray)
for cb in (0, 100e-12, 1e-9):
    tau = (rt_nom * rb_nom / (rt_nom + rb_nom)) * (cb + 2e-12)
    lag = 25e3 * tau   # 25 V/ms = 25e3 V/s ramp -> steady lag = slope * tau
    print(f"Cb {cb*1e12:.0f} pF: tau {tau*1e6:.2f} us, lag at 25 V/ms {lag:.3f} V")
# compare: shared HV_MON node today (C28 + C197 = 20 nF behind ~99k)
tau_old = (9.98e6*100.2e3/(9.98e6+100.2e3)) * 20e-9
print(f"today: tau {tau_old*1e3:.2f} ms, lag at 25 V/ms {25e3*tau_old:.1f} V (steady), plus start transient")
# SW stress at the worst trip: half the output plus 20 % ringing (bias notes assumption)
print(f"SW peak at hi trip, half output +20 %: {hi/2*1.2:.1f} V (150 V abs max)")
# ---- EN divider from 3V3_D: Rtop to 3V3_D, Rbot to GND
rt_en, rb_en = 6.19e3, 10.0e3
def en(v, a=0, b=0): return v * rb_en*(1+b) / (rt_en*(1+a) + rb_en*(1+b))
v3_min = 3.3 * (1 - 0.015)   # TPS7A20 output accuracy, PROPOSED +-1.5 %
print(f"EN at 3V3_D {v3_min:.3f} V, worst 1 %: {min(en(v3_min,a,b) for a in (-.01,.01) for b in (-.01,.01)):.3f} V (rising max 1.90 V)")
print(f"EN at 3.3 V nominal {en(3.3):.3f} V; HV stops below 3V3_D = {1.545/en(1):.2f} .. {1.645/en(1):.2f} V")
for vk in (1.24, 1.545):
    isink = (v3_min - vk)/ (rt_en*1.01) - vk/(rb_en*0.99)
    print(f"current the divider offers the TLV431 at EN {vk} V: {isink*1e6:.0f} uA (IK(min) 80 uA max)")
print(f"Q3 sink current {3.3/rt_en*1e3:.2f} mA; divider draw from 3V3_D {3.3/(rt_en+rb_en)*1e6:.0f} uA")
# ---- discharge with the clamp bypass diode: everything bleeds through the HV_OUT dividers
r_fb = 8.2e6 + 96.6e3; r_mon = 9.98e6 + 100.2e3; r_ovp = 2 * 2.49e6 + 27.1e3   # adopted OVP divider (decision 35b)
r_par = 1 / (1/r_fb + 1/r_mon + 1/r_ovp)
for c_hv in (0.15e-6, 0.32e-6):   # doubler caps C5-C7 3x100nF X7R derated ~50 % .. nominal, + C25 1nF + C8/C50 20nF
    c = c_hv + 1e-9 + 20e-9
    print(f"bleed {r_par/1e6:.2f} Mohm, C {c*1e9:.0f} nF: tau {r_par*c:.2f} s; 220 V -> 30 V in {r_par*c*math.log(220/30):.2f} s")
print("--- divider variants (top 1 %, bottom 0.1 %, TLV431AI full temp, Iref 0..0.5 uA)")
for rt_each, rb in [(2.49e6, 27.4e3), (2.49e6, 27.1e3), (2.49e6, 26.7e3), (1.0e6, 10.9e3), (1.0e6, 11.0e3)]:
    rt = 2*rt_each
    lo = min(trip(rt*(1+a), rb*(1+b), VREF['minT']) for a in (-.01,.01) for b in (-.001,.001))
    hi = max(trip(rt*(1+a), rb*(1+b), VREF['maxT'], IREF_MAX) for a in (-.01,.01) for b in (-.001,.001))
    print(f"Rt 2x{rt_each/1e6:.2f}M Rb {rb/1e3:.1f}k: nominal {trip(rt,rb,VREF['nom']):.1f} V, band {lo:.1f} .. {hi:.1f} V, SW peak {hi/2*1.2:.1f} V, bleed {220/(rt+rb)*1e6:.0f} uA, {220**2/(rt+rb)*1e3:.1f} mW")
print("--- adopted (decision 35b): Rt 2 x 2.49M 1 %, Rb 27.1k 0.1 %, Cb 100 pF")
rt, rb = 2 * 2.49e6, 27.1e3
print(f"tau {(rt*rb/(rt+rb))*(100e-12+2e-12)*1e6:.2f} us")
