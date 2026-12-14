# Rev A optical receiver | Independent design review

**PROPOSED — Hold the order.** First make the APD supply fail off, give the limiter an independent fast sense path and reconcile the running control code with R14. Preserve the analog-first chain. The highest risks I found are outside the nominal 50 Mb/s signal path.

**VERIFIED — Scope and evidence.** Reviewed the read-only working tree at `d293438bed2e1716aebfe168d1ab8c12f6cf908b`. Nothing on this receiver has been measured. VERIFIED below means document, software, netlist or CAD evidence only. PROPOSED covers my severity, calculations, models, consequences and remedies. UNRESOLVED identifies missing evidence. Blockers 1–2 gate HV hardware release, 3 gates automatic bias, 4 gates laptop connection and 5 gates HV service and testing. I recorded the independent pass in `independent.txt` before opening `docs/review/2026-10-22-rev-a-review/` (October). NEW refers to the specific failure or contradiction, even where October covered the general subject. Decision numbers refer to `docs/decision-log.md`.

**VERIFIED — Reading the locations.** Sheet names refer to `hardware/pcb/receiver-module/*.kicad_sch`, PCB to `receiver-module.kicad_pcb` there. Coordinates are mm from the upper-left outline centerline, right/down, subtract (50,50) from KiCad. Schematic net references are also searchable in the exported `net.xml`. Firmware paths start at `firmware/esp32/`, component paths at its `components/`. Bias notes refer to `docs/calculations/apd-bias-design.md`. Archived data sheets are under `docs/datasheets/`. Supplementary vendor sheets and calculations are in this report's working directory.

## Blockers

### 1. Loss of 3V3_D defeats both the HV inhibit and its backup | ALREADY KNOWN in part

**VERIFIED.** Power Q3 (33.66,8.43), R33/R34, U3.1, U6.1 and Controller U63.4. R33 pulls the disable FET gate to **3V3_D**. R22/R23 still pull EN to half of **5V_HVIN** when Q3 is off. U3 starts by 1.90 V (LT8365 Rev A pp.2,4,7). U63 AIN0 reaches HV_MON through 10 kΩ R206. Its protection diodes return to the very rail that has failed ([ADS1115 SBAS444E pp.4,13, Eq.3](https://www.ti.com/lit/ds/symlink/ads1115.pdf#page=13)). October power m4 identified the enable failure. The common failure with U6 is NEW evidence against decisions **20, 21, 23 and 32**.

**PROPOSED.** With 5 V present and a hard short on 3V3_D, EN tends to 2.5 V. If AIN0 clamps at an illustrative 0.6 V, nodal analysis at 220 V gives HV_MON ≈0.745 V and OVP_REF ≈0.408 V, far below 1.24 V. A low DAC output also commands high bias. A good FBX ladder can still regulate, so this single fault does not itself prove runaway. It permits uncommanded bias with the monitor and limiter compromised.

**PROPOSED fix.** Make EN default low on the boost side. Require valid analog and digital rails and an affirmative, level-isolated MCU permit to release it. Give OVP its own divider. Keep J1 out of normal builds. The decision against pulling an ESP pin directly to 5 V holds. **UNRESOLVED** — Verify missing, shorted, late and collapsing rails, RESET, blank flash and DAC reset with a protected dummy load. Require no switching without a valid permit.

### 2. The 228 V limiter sees a delayed, load-dependent voltage | NEW

**VERIFIED.** Decision **23** addressed October S6, but its static calculation omits the fitted filter. Power C28 and Controller C197 are **both** 10 nF on HV_MON, before R206 (`net.xml` net 52). TP53 (22.93,45.65) shares it. R20+R32 = 9.98 MΩ, R21+R45 = 100.2 kΩ. U6 is TLV431AIDBZR at (18.90,14.50). [TLV431 SLVS139Z pp.3–6,21–22](https://www.ti.com/lit/ds/symlink/tlv431.pdf#page=21) distinguishes regulation current from comparator response. U3 SW and D1–D4 are rated 150 V (LT8365 Rev A p.2, [DFLS1150 DS30593 Rev 11-2 p.2](https://www.diodes.com/assets/Datasheets/DFLS1150.pdf)).

**PROPOSED screen** (`checks.py`, `checks.out`). Unloaded ratio **100.60**, trip 227.68 V, time constant **1.984 ms**. For the bias notes §6 fault assumption of 25 V/ms, the equivalent sensed rise is slope × [t − τ(1 − exp(−t/τ))]. Starting in equilibrium gives the following voltage *before* comparator or shutdown delay.

| Start | HV_OUT at threshold | Half-output with the project's 20% ringing assumption |
|---|---:|---:|
| 220 V | 250.4 V | 150.2 V |
| 150 V | 273.1 V | 163.9 V |
| 100 V | 275.8 V | 165.5 V |

**PROPOSED.** Even statically, a 1 MΩ probe on TP53 raises trip to **250.3 V**. Independent 1% divider corners and the AI full-temperature reference limits alone give 218.7–236.9 V. A 0.5 µA REF current would shift trip by another 5.0 V in magnitude. At EN = 1.545 V, R22/R23 can supply only (5 − 2×1.545)/20k = 95.5 µA, below the 100 µA recommended minimum, with 70.5 µA at 4.5 V. October m5's ADC calibration cannot fix this.

**PROPOSED fix.** Separate fast protection from filtered telemetry and test access. Use a properly biased comparator/reference with specified delay and a latched inhibit. Set its tolerance and time budget from the allowed SW peak. **UNRESOLVED** — Actual fault slope, capacitor bias loss, REF behavior near threshold, ADC duty and ringing. Model open feedback and a grounded FBX across corners before any powered fault test. The table is a sensitivity calculation, not a predicted waveform.

### 3. Firmware still controls the previous DAC network | NEW

**VERIFIED.** Decision **19** changed R14 to 150 kΩ. With R13 and R212 the DC leg is 160.1 kΩ, pot DNP. `board/include/board_pins.h:42–53` retains 104 V and 14.95 mV/code. `app_safety/hv_gate.c:27–31,303–334`, `app_range/app_range.c:128,245` and `test_host/test_hv_gate.c:1–53` use these constants. `app_selftest/app_selftest.c:51–60,376–458` targets hv_min, checks 95–115 V and 10–30 V/V. README §8 now calls for a pinned full-scale check at 40–60 V and 40–65 V/V. October S2 fixed the schematic and updated prose. That fix has not reached the code.

**PROPOSED model, VERIFIED software outcome.** At 25 °C, ideal VDD = 3.3 V, VFB = 1.6 V, use Vout = 1.6(1 + 8200/96.6 + 8200/160.1) − (3.3 × code/4096)(8200/160.1). Full scale ≈50.4 V, slope magnitude **41.27 mV/code**. A 133-code move is 5.49 V. The original 18/18 host tests passed. In a scratch harness using the same state machine, ideal instantaneous plant, 10 ms ticks and 100 ms sample sequence, **100, 150 and 200 V all timed out**. At 100 V the code alternates between 2947 and 2814. Changing only the two constants in a scratch header gave ON at all three targets (`gate.c`, `gate.c.out`, `corrected/board_pins.h`, `control.out`). This isolates the model mismatch. **UNRESOLVED** — Actual loop stability, lag and ADC calibration.

**PROPOSED fix.** Keep R14. Derive the transfer once from fitted values, verify against independent test vectors, include finite slew and stale samples, and make step 9 explicitly hold 0xFFF before the slope test. At 20 V/s the nominal 50→220 V ramp plus 1 s dwell consumes 9.5 of the 10 s timeout. Recheck timeout and attainable limits across temperature.

### 4. The laptop self-test drives CAN onto the host's SuperSpeed pins | NEW

**VERIFIED.** Decision **14** and `docs/research/decision-14-draft-usbc-single-connector.md:73` rely on silence. Self-test step 7 runs on a quiet non-bus connection (`app_selftest/app_selftest.c:316–330,521–531`). `can_link/can_link.c:165–174,617–658` creates a transmitting node on the real pins and queues eight frames. [ESP-IDF v5.5.5 C6 TWAI, node flags](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/peripherals/twai.html) explicitly says loopback also transmits to the bus. Self-test suppresses ACK errors. R199 ties U64.8 to ground through 91 kΩ, with no standby GPIO. CAN_P/N reach J50 A11/A10 and B11/B10. U50.1–3 are also hard enabled. October controller m5 and approach B5 missed this path.

**PROPOSED fix.** Gate physical CAN testing on positive fixture identification. In laptop mode skip it with an explicit result or isolate the transceiver for internal digital loopback. Provide hardware default-off control for the two cable LVDS outputs and CAN driver before claiming arbitrary-host operation. Preserve USB D± and the one connector. **UNRESOLVED** — Host electrical response and interoperability. Check reset, flash, quick and full tests in both orientations on an instrumented fixture before laptop trials. No host damage is inferred.

### 5. HV_MON cannot establish cathode discharge | NEW

**VERIFIED.** The dividers bleed HV_OUT, upstream of Q1/Q4. C8 on APD_BIAS and C50 on HV_K have no dedicated downstream bleeder. R19/R50 are series elements. October approach B2/B4 and bias notes §§4,7 apply a ~0.5 s estimate to the supply. `app_selftest/app_selftest.c:359–374` sees only the upstream decay. The bias notes §7 item 4 also suggest a 50 Ω termination at the cathode.

**PROPOSED.** At 220 V the two downstream 10 nF capacitors hold about 0.484 mJ together. Their discharge depends on D10, leakage and reverse paths in the clamp. In a fast upstream collapse, a possible return is through R19, R16 and the forward B–C junctions of Q2 and Q4. Even 1.5 mA reversed through R16 puts about 6 V across Q2 E–B ([MMBT3904 DS30036 Rev 27-2 p.2](https://www.diodes.com/assets/Datasheets/MMBT3904.pdf)). **UNRESOLVED** — Reverse stress, residual voltage with D10 absent or dark, and time to a safe service state. Decision **24** improves forward gain but provides no rated discharge guarantee.

**PROPOSED fix.** Add a voltage-rated downstream discharge path sized for the service interval and allowable bias sag. Check the reverse path and every energy-storage node separately. Do not infer safe handling from TP53, elapsed time or firmware status. Remove the direct 50 Ω instruction. It collapses the bias and exposes the input to the charged capacitor. Use a suitably rated high-impedance HV measurement system and qualify its noise floor separately. A [Tektronix example, p.10](https://download.tek.com/manual/077050901RevA-web.pdf#page=10) limits its 50 Ω input to 5 V RMS. No powered tests were performed.

## Major

### 6. A factory DAC blocks first arming and POR reports current power state | ALREADY KNOWN

**VERIFIED.** October S3 was closed on decision **20**. `main/app_main.c:96–138` sets FAULT_DAC_EEPROM on mismatch, writes volatile values and keeps verification false. The EEPROM writer is called from `app_console/console.c:181`, not boot. This fails closed on a healthy rail. MCP4728 DS22187E pp.4,23–24,45, Table 4-2 and Fig.5-15 give factory code zero, **2.2 V typical** with no table maximum, 2.0 V typical in prose, and POR=1 for powered operation. `drv_mcp4728/drv_mcp4728.c:95–116` ignores bit 6. Treating a set bit as a fault would flag normal reads.

**PROPOSED fix.** Implement the agreed provision-and-reread sequence with HV inhibited, validate live and stored B/C reference, mode and codes, and test interrupted writes. Use supply supervision and code/readback consistency for reset detection. **UNRESOLVED** — Brownout ordering cannot be guaranteed by comparing 2.3 V with a typical POR number.

### 7. The strong-light endpoint exceeds the APD limit | NEW

**VERIFIED.** `docs/optical-link-interface.md:17,20–23` assumes 0.48 A/W, 100 µW on-state and M=5. That is **240 µA**, the U10 low-gain swing endpoint (OPA857 SBOS630D p.15). [S12023-10 KAPD1007E19 pp.1–2](https://www.hamamatsu.com/resources/pdf/ssd/s12023-02_etc_kapd1007e.pdf) specifies **200 µA absolute maximum**, including momentary excursions. C50 is directly across the cathode return after the current limiter. October B2's steady-state clamp argument does not bound the on-state pulse.

**PROPOSED.** A 20 ns, 240 µA pulse takes only 4.8 pC, or 0.48 mV from 10 nF. At 50% duty the average can be just 120 µA. The zero-ambient arithmetic ceiling at M=5 is 83 µW before margin, much lower while M is high. The 38 dB claim needs revision. Decision **31**'s weak-end estimate can stand. Keep decisions **8/12**, specify peak limits including ambient and sudden illumination at the previous gain, and qualify each detector's safe range before automatic bias search. **UNRESOLVED** — Real M versus bias, VBR minimum, overshoot and optical exposure. The separate C50-to-shorted-TIA dump remains open as October and G1 acknowledge (OPA857 p.5, 10 mA input limit).

### 8. The ADC capacitors are on the source side, loading the RSSI follower | NEW

**VERIFIED.** Controller C197–199 sit on HV_MON, RSSI and VTH_MON. Each ADC_AIN0–2 net contains only U63 and its resistor. C198 at (23.8,42.45) puts 10 nF directly on U30B pins 6/7 via 27.7 mm of RSSI routing, with no R207 isolation. October controller's “10k + 10n” check missed the ordering. OPA320/2320 SBOS513F §7.3.8 p.19 Figs.36–37 describes about 1 nF in unity gain and series isolation. The repository's Sim 3 covers U30A.

**PROPOSED simulation.** ngspice 47, TI SBOM438 as shipped, 3.424 V, 10 mV step in 100 ns about 2 V, lumped 10 nF and simplified ADC resistance. With 0.01 Ω the capacitor node overshot **86% of the step**, last outside 2% at **11.4 µs**. With 22 Ω it was monotonic within numerical resolution and settled in **0.81 µs** (`rssi*.cir`, `checks.py`). **UNRESOLVED** — Real detector slew, parasitics, ADC kickback and oscillation. The model settled in both cases.

**PROPOSED fix.** Put the intended reservoir capacitors at the ADC pins behind the resistors, recalculate settling and loading for multiplexed operation, and keep protection independent per #2. Verify RSSI stability at TP31 and the sampled response with the channels cycling.

### 9. The adjustable rail has almost no low-corner allowance | ALREADY KNOWN

**VERIFIED.** October frontend m2, decision **32**. Power U1, R1/R2 18.7/10 kΩ 1%. TPS799 SBVS056L pp.4–5 lists 1.169–1.217 V and ±0.5 µA FB current. OPA855 SBOS622D p.5 minimum 3.3 V. U10 and U50 maximum recommended 3.6 V (SBOS630D p.5, SLLS396G p.4).

**PROPOSED.** Divider extremes alone give 3.312–3.539 V. Adding independent ±IFB×R1 as a conservative screen gives **3.302–3.548 V**, before trace drop, resistor drift and ripple. The recorded 3.34–3.50 V window is optimistic. Keep the retargeting and use a 0.1% matched low-drift divider. At 101 mA and 5.25 V input the DDC thermal metric gives ~42 °C rise, package-board dependent. VCM_REF now tracks ~1.71 V and OUTN ~1.90 V nominal, so re-center test expectations. **UNRESOLVED** — Check min/max at U11.7 under load and temperature, including startup and HV transitions.

### 10. U4 falls short of the module’s supply specification | ALREADY KNOWN

**VERIFIED.** U60 MINI-1 v1.5 Table 6-2 p.26 specifies a 0.5 A minimum external supply capability. U4 supplies 300 mA including U62–64 ([TPS7A20 SBVS338H pp.1,4–6](https://www.ti.com/lit/ds/symlink/tps7a20.pdf)). October controller m3 closed on radio-off firmware. That reduces expected demand but leaves the explicit supply recommendation unmet.

**PROPOSED fix.** For a robust build, size a thermally capable digital regulator for the module plus peripherals. Screen a [TPS7A91-class 1 A LDO](https://www.ti.com/product/TPS7A91) with exposed pad, accounting for its layout and heat. Re-budget U5 and USB current separately. At 300 mA continuous, 5.25 V in and 187.1 °C/W, the existing DBV estimate is +109 °C. **UNRESOLVED** — Actual boot/flash/CAN peaks and enclosure temperature. No claim that normal radio-off operation draws 500 mA.

### 11. External HV spacing is below the project's rule outside D10 | ALREADY KNOWN in part

**VERIFIED.** Bias notes §7 rule 1 specifies 1.5 mm external. PCB rules exclude zones from the 1.25 mm pad test. Front GND fill comes within **1.00 mm** of C8.1, C25.1, C50.1 and R11.2, and **0.60 mm** of R10.2 (58.80,14.93), about three quarters of HV_OUT. Exposed Q1.2 (17.80,7.68) to R32.2 HV_MON (17.45,10.09) is **1.410 mm**, R50.2 to C50.2 GND **1.425 mm**. D10.3 to case is 0.796 mm on both faces. October PCB fast-path M1 and its coverage noted the D10 and pour gaps. The two additional exposed pairs are new examples.

**PROPOSED fix.** Keep decisions **25/26/29** scoped to their stated exceptions. Enforce the intended external rule on fills and unrelated pads or document a qualified alternative. Specify cleaning and insulation on the component face under the spacer as well as the solder side. The spacer separates the flange vertically. It does not increase lateral annulus spacing. **UNRESOLVED** — Actual surface creepage after soldering, coating coverage, contamination, enclosure and insulation qualification. These are CAD copper distances, not a safety certification.

### 12. J50 needs a finished-hole agreement | ALREADY KNOWN

**VERIFIED.** October PCB/DFM m7 left the 0.20 mm shell slots open. I checked the actual PTH file in `hardware/pcb/j50-dfm-test/release/j50-dfm-test-gerbers.zip`. It does include the 0.20 mm G85 tooling. The receiver export also uses T1 = 0.200 with 0.80 mm travel at (69.00,25) and (72.10,25) on S1 (`drills/receiver-module-PTH.drl:286,288`). The high-precision quote pass in `docs/pcb/j50-receptacle-dfm.md` §5 is meaningful. It does not specify finished dimensions.

**VERIFIED — NEW tolerance issue.** [Würth 632723300011 rev 003.000 p.1](https://www.we-online.com/components/products/datasheet/632723300011.pdf#page=1) calls out 0.40 +0.05/−0 mm for the B row. [JLCPCB capabilities, holes and slots](https://jlcpcb.com/capabilities/pcb-capabilities) gives a generic +0.13/−0.08 mm PTH tolerance and 0.35 mm minimum plated slot on multilayer boards. The nominal board thickness and connector edge registration (64.42 + 10.58 = 75 mm) look consistent.

**PROPOSED fix.** Keep J50 and its local waiver pending written CAM confirmation of the full-board slots, 0.40–0.45 mm finished holes and shell plating. The generic hole range is 0.32–0.53 mm. Check fit on a sample before committing assembly volume. Do not enlarge holes blindly. **UNRESOLVED** — Actual process capability, pin tolerances and assembly yield. Confirm two-sided placement, hybrid through-hole soldering, panel support around the overhang and separate D10 spacer installation.

### 13. The order list contains an obsolete U64 and unproven HV footprints | NEW

**VERIFIED.** U64 at (62.47,35.78) is SN65HVD230D. [TI SLOS346O, Package Option Addendum p.1](https://www.ti.com/lit/ds/symlink/sn65hvd230.pdf) lists **D obsolete, DR active**, same SOIC-8 and VP230 marking. [JLCPCB C12084](https://jlcpcb.com/partdetail/TexasInstruments-SN65HVD230DR/C12084) lists DR. October recorded the general absence of procurement data.

**VERIFIED.** Bias notes §6 explicitly assume a 1210 part for C8/C50 (10 nF, 500 V C0G). The [KEMET C1812C103JCGACTU p.1](https://search.kemet.com/component-documentation/download/specsheet/C1812C103JCGACTU#page=1) I could verify is ±5%, −55 to +125 °C and **1812**. C20 is 0805, the suggested 4.7 µF 50 V 12105C475KAT2A is 1210. L2 is 0805, the reference manual lists 74479876147 as 0806 (DC2838A manual p.4, items 7,13). R30 is 1206 against an 0805 example. The example list cannot double as a placement BOM.

**PROPOSED fix.** Order DR. Lock C8/C50 first. If a larger package is needed, redo decision **26**'s clearance and cathode loop check before fab. Match the L2 land pattern to its drawing. **UNRESOLVED** — A purchasable 1210 meeting the full spec, the exact build BOM and inventory. Failure to locate a match does not prove none exists.

### 14. The VBUS TVS standoff is below maximum normal VBUS | NEW

**VERIFIED.** Decision **34** explicitly compares 5.0 V and 5.25 V in the wrong direction. D50 (71.55,17.18) is correctly polarized with a nearby ground via. [Littelfuse SMF series p.2, SMF5.0A](https://www.littelfuse.com/assetdocs/tvs-diodes-smf-datasheet?assetguid=7eb8a5b6-bdd0-4561-8f19-0c3cc6f9b2af#page=2) gives 400 µA at 5.0 V, breakdown 6.4–7.0 V at 10 mA and 9.2 V at 21.7 A. Panjit Rev.13 p.1 note 6 requires standoff at least equal to continuous voltage. October power m2's missing TVS was addressed. Leakage at 5.25 V is still unspecified.

**PROPOSED fix.** Qualify a ≥5.5 V standoff part with suitable pulse clamp, leakage and package. Verify both sides of U5 at hot plug and sustained overvoltage. U5 OVLO can reach ~6.20 V from divider and threshold alone, already above U4's 6.0 V recommended input (U4 EN tied to IN). See [TPS2596 SLVSET8A pp.5,7](https://www.ti.com/lit/ds/symlink/tps2596.pdf) and [TPS7A20 pp.4–5](https://www.ti.com/lit/ds/symlink/tps7a20.pdf). Check the threshold band against U4 including EN and propagation delay. **UNRESOLVED** — Actual leakage and pulse transfer. This comparison alone predicts neither normal avalanche nor downstream damage.

## Minor

### 15. The filter specification lacks an off-axis aperture check | NEW

**VERIFIED.** Requirements row 1b says 630/765 nm. The optical interface line 17 and decision **31** use 850 nm. Decision **4** permits interchangeable filters. D10's nominal optical axis is (10.27,25), **1.27 mm left of the footprint origin**. [Hamamatsu KAPD1007E19 p.4, KAPDA0136EC](https://www.hamamatsu.com/resources/pdf/ssd/s12023-02_etc_kapd1007e.pdf#page=4) gives a 2 mm minimum window, 1 mm active diameter, ±0.2 mm centering and nominal 3.7/2.8 mm heights. TH1 at (8.65,31.625) is 6.82 mm from that axis. October considered physical obstructions and thermal tracking.

**PROPOSED.** At 35 cm lateral and 50 cm height, the simple air-ray displacement over 0.9 mm is 0.63 mm. Add 0.50 mm active radius and even one 0.20 mm alignment allowance and the sum exceeds the 1.0 mm clear radius. This flags possible clipping. **UNRESOLVED** — Refraction, actual clear diameter, spacer tilt, filter passband shift and temperature lag. Retain the swappable holder, identify the actual emitter/filter pair per test, align to the case center and extend October A4 to the assembled stack at field edges and corners. Correlate TH1 with can temperature under load.

## Other checks and dispositions

### Signal path, return currents and test access

**VERIFIED** against the six sheets, board, exported `parts`, `stats` and cited sources. Lengths are sums of CAD segments, including branches where noted. Distances to ground vias are center-to-center, not loop inductances.

| Circuit | VERIFIED evidence | PROPOSED judgment or UNRESOLVED test |
|---|---|---|
| D10 → U10 | Pin 1 anode to U10.15, 2 case GND, 3 cathode HV_K. Test_SD 13 low, Test_IN 14 high, NC 16 open, exposed pad grounded. R57 defaults high gain, R214 isolates JP10. KAPD1007E19 p.4 and OPA857 SBOS630D pp.4–7,15,19. TIA_IN is 3.914 mm on front copper with corresponding In1 void. | October B1 / decision 17 holds. Preserve the void and avoid input probing. Sim 2 in `docs/simulation/README.md` reports 13.8% overshoot and 12.6 ns settling at 6 pF, 20 kΩ. Check total capacitance with real leads, spacer and pad fringing. |
| U11 → U20 | U11 FB1, OUT6, PD8 high, pin 2 open, FB and OUT segments 1.38 and 1.55 mm. R53/R54 = 301/49.9 Ω, both 0.1%. R56/C54 = 49.9 Ω / 47 pF C0G. OPA855 SBOS622D pp.4–7,17,29. U20 R81 pulls SHDN_N high, LE/HYS floating with R82/83 DNP. R87 and C87 return OUT+ to IN+. TLV3605 SNOSDA2F Table 4-1, pp.7–8. | Min resistive noise gain ≈7.020, so decision 32 holds here. Nominal unloaded pole 67.9 MHz. Grounded probe capacitance at TP10/11/20/21 changes the result. Use low-capacitance differential observation, include the unpopulated TP21 land, check both edge directions and longest runs at 20 ns/UI. Shutdown does not establish a defined data level. |
| U20 → U50 → J50/J51 | R180 100 Ω at A/B. U50.4 supply, **5 GND, 8 EN4** low, 9/10 open (SLLS396G pp.3–5,16). Pin 8's via in decision 28 serves a logic input. P/N lengths 11.69/7.58 mm including the P feedback branch. OUT1 20.98/19.78, OUT2 11.84/11.90, no signal vias. Check `docs/schematic/connector.md` pin table. | Branch removed from length accounting gives ~7.35/7.58 mm. Preserve decision 33's accepted pad jogs. Light pulls OUT down, J50 routes Z to A2/B2 and Y to A3/B3, restoring positive logic on SSTXp. J51.3 is Y. Provide one 100 Ω differential debug load, R177 DNP by default. Check the unterminated enabled channel's coupling in normal use. |
| U51/52, U61, U64 | TPD6E05U06 SLVSBO7O Table 4-3 has I/O on 8,9,11–14. Opposite routing pads need copper continuity. GND 5/10. U61 is the USB clamp, VBUS 5, GND 2, pairs 1/6 and 3/4 (USBLC6-2SC6 DS4260 pp.1–3). R181/184 are 5.1 kΩ Rd. R193/194 are 22 Ω. D− uses a via and 2.55 mm inner escape. U64 6/7 are CAN_N/P, Vref unused, split termination R182/183/C180 DNP (SLOS346O pin table). CAN_P/N each use three vias and 7.08/6.40 mm inner routing. | Verify both USB orientations, bus ends and J51 stub in the actual harness. No long In1 split found under front LVDS trunks, with local clearances near B-row holes. Check the inner transitions against actual In3 pours. Confirm JLC06161H-3313 and 100 Ω LVDS / 90 Ω USB with the fabricator. No field solution or eye measurement here. |
| Returns | C56/C57 ground vias 0.44 mm, C52 0.50, C80/82 ≤0.063. U50.5 1.21, C184/185 1.66/3.01, U51.5 2.30, U52.10 1.76, U4.2 2.02 and C196.1 2.17 mm. | October P8 remains partial. Prioritize ESD ground escape and U50 pin 5 / C184 over the static EN4 via. Check loop area with both sides visible. |

### Power and control

- **VERIFIED.** U3.14/16 share SW, EP17 grounded, NC6 open. R7 now feeds D3 from V1, D2 fitted, R28 grounds BIAS, SYNC selectable. LT8365 Rev A pp.2–4,7,30 and DC2838A schematic REV02 support decision **18**. [L1 74437324100 p.1](https://www.we-online.com/components/products/datasheet/74437324100.pdf#page=1) quotes typical 1.5 A at 10% and 3.15 A at 30% inductance loss. Bias notes §5 estimate 0.355 A peak in normal use. The switch limit can reach 2.7 A. SW copper totals 11.57 mm at 0.30 mm width. Five 5V_HVIN segments still measure 0.15 mm. The eFuse end has one +5V via at (61.05,19.03).
- **PROPOSED.** Finish the hot-loop and supply-neck work in the board README. Shorten D1–C5–EP, keep SW compact, check current-limit behavior at temperature. C5–7 are 100 nF 200 V X7R 1206, roughly 110 V each at 220 V nominal. Require effective capacitance curves at operating bias, tolerance, aging and temperature for these, C19/C20, C25 and regulator bypass parts. Confirm stability with actual pump values, low load and SYNC mode. No substitution of high-K ceramic for the specified cathode C0G without a new analysis.
- **VERIFIED.** Q1/Q4 are 300 V MMBTA42, Q2 a 40 V MMBT3904 and Q3 a 20 V DMN2056U (local `pdf/Q1.pdf`, `Q2.pdf`, `Q3.pdf`, pp.1–2). R17/18/20/32 now specify 150 V 0805, consistent with Yageo RC0805 p.3. Decision **22** holds for nominal voltage sharing. R19/R50 are 27/10 kΩ, 200 V 1206. **PROPOSED.** With HV_K suddenly shorted and C8 charged, R50 could initially see close to 220 V, 4.84 W, on a roughly 100 µs scale. Require a pulse-rated part or series stack. **UNRESOLVED** — G1 transient SOA of all clamp junctions, high-temperature diode leakage, resistor voltage coefficients and TH1 beta tolerance.
- **VERIFIED.** U5 IN4/OUT5, EP and pin 1 grounded, dVdt C32 47 nF, ILM R38 1.21 kΩ, FLT TP4 pull-up R39 DNP (SLVSET8A pin table and `power.md`). For U60, SW60/61 pull EN/BOOT low. R190/C190 provide nominal 10 ms EN timing, R191/R192 pull BOOT/GPIO8 high, USB pins 17/18, radio unused by design. U62 LDAC and RDY have pull-ups, U63 ADDR grounded and spare AIN3 returned through R209, ALERT unused. See `controller.md`, MINI-1 pin table, DS22187E pin descriptions and SBAS444E p.3. **PROPOSED.** Provide an appropriate pull-up while observing TP4, check straps on cold boot and distinguish TP60 (ESP EN) from U3 EN. Retain TP50/51 with local ground access, UART recovery TP62/63 and I²C TP64/65. Provide safe fixture access to the downstream bias separately.
- **VERIFIED.** D30 pin 3 cathode goes to TIA_TAP, pin 1 anode to RSSI_HOLD and U30B ([Nexperia BAS70 Table 2](https://assets.nexperia.com/documents/data-sheet/BAS70.pdf#page=1)). U30A provides the buffered reference. D60 is the STATUS LED (`control.md`, `controller.md`, netlist). **UNRESOLVED** — I did not verify BAS70 leakage across temperature or D60 bin/current for a final MPN. Calibrate RSSI against optical level, including recovery following loss of signal.

### Sourcing screen

**VERIFIED** — The following catalog records provide procurement leads for the schematic MPNs. The TI package addenda in the cited sheets list active order codes for U1/4/5/6/10/11/20/30/50/51/52/63. See #13 for U64. [ADI LT8365](https://www.analog.com/en/products/lt8365.html), [Microchip MCP4728](https://www.microchip.com/en-us/product/MCP4728) and [ST USBLC6-2](https://www.st.com/en/protections-and-emi-filters/usblc6-2.html) have production or active product records.

| Group | Catalog leads |
|---|---|
| Regulator and protection | [U1 C2863508](https://jlcpcb.com/partdetail/TexasInstruments-TPS79901DDCT/C2863508), [U3 C673785](https://www.lcsc.com/product-detail/C673785.html), [U4 C2862740](https://jlcpcb.com/partdetail/TexasInstruments-TPS7A2033PDBVR/C2862740), [U5 C2155778](https://jlcpcb.com/partdetail/TexasInstruments-TPS259631DDAR/C2155778), [U6 C56765](https://www.lcsc.com/product-detail/C56765.html) |
| HV and discretes | [D1–4 C156325](https://www.lcsc.com/product-detail/C156325.html), [Q1/4 C429857](https://www.lcsc.com/product-detail/C429857.html), [Q2 C94514](https://www.lcsc.com/product-detail/C94514.html), [Q3 C332302](https://www.lcsc.com/product-detail/C332302.html), [L1 C2045720](https://jlcpcb.com/partdetail/WurthElektronik-74437324100/C2045720) |
| Signal | [U10 C970230](https://www.lcsc.com/product-detail/C970230.html), [U11 C1409030](https://www.lcsc.com/product-detail/C1409030.html), [U20 TLV3605RVKR at TI](https://www.ti.com/product/TLV3605/part-details/TLV3605RVKR), [U30 C2863402](https://www.lcsc.com/product-detail/C2863402.html), [D30 C109295](https://www.lcsc.com/product-detail/C109295.html) |
| Cable | [U50 C1522664](https://jlcpcb.com/partdetail/TexasInstruments-SN65LVDS104PW/C1522664), [U51/52 C962978](https://www.lcsc.com/product-detail/C962978.html), [U61 C7519](https://www.lcsc.com/product-detail/C7519.html), [D50 C151296](https://jlcpcb.com/partdetail/Littelfuse-SMF50A/C151296), [J50 C2830802](https://jlcpcb.com/partdetail/WURTHELEKTRONIK-632723300011/C2830802) |
| Control | [U60 C5736265](https://www.lcsc.com/product-detail/C5736265.html), [U62 C478093](https://www.lcsc.com/product-detail/C478093.html), [U63 C37593](https://www.lcsc.com/product-detail/C37593.html), [U64 DR C12084](https://jlcpcb.com/partdetail/TexasInstruments-SN65HVD230DR/C12084) |

**UNRESOLVED** — No confirmed JLC/LCSC match for D10 or U20. Reserve or consign these before layout freeze. Catalog entries do not guarantee inventory, reel suffix, JLC assembly eligibility, or lifecycle beyond the manufacturer checks above. No order uploaded or placed. **PROPOSED** — Check the accepted quote against the exact BOM, rotations, DNP list, solder process and stencil. Specify filled **and capped** vias per decision 30 for all **225** current vias (`geom.json`), including thermal and bypass pads. Confirm fiducials, rails and support at U60 and J50.

## Reproduction and limits

- **VERIFIED.** KiCad root ERC reported 0 errors and 0 warnings (`erc`, ignored checks listed at end). I compared 635 unique ref/pin assignments from `net.xml` with saved PCB pads. Seven autogenerated unused-pin names differ on U51/U60. No functional discrepancy found after normalizing escaped slashes. `extract.py` reads the scratch board with KiCad Python. `geom.py` and `connect.py` use the exported polygons, pads, tracks and vias. No split pad groups found across 121 named net groups (`connectivity.txt`). This approximate same-net overlap test does not check shorts, clearances, thermal reliefs, rule exceptions or stale fills.
- **UNRESOLVED.** KiCad CLI DRC with schematic parity and the Python DRC path aborted during macOS GUI initialization. Automatic approval review rejected the unsandboxed CLI retry with “approval request failed”. I could not reproduce decision 33's recorded 11 accepted DRC items independently. Rerun DRC, parity, zone refill and CAM review on the final fabrication revision. No KiCad GUI was opened.
- **VERIFIED.** For #3, compile `gate.c` and `components/app_safety/hv_gate.c` with the project's test_host, board/include and app_safety/include paths. Prepend `-Icorrected` for the control. The scratch header changes only the DAC mapping constants. See also `test_hv_gate.c.out`. For #8 run ngspice in batch on `rssi0.01.cir` and `rssi22.cir`, then `python3 checks.py` for both the step data and HV screens. The 22 Ω case has no fifth threshold crossing for the optional ringing diagnostic. The reported capacitor metrics use the saved traces, not that diagnostic.
- **UNRESOLVED.** No prototype, power-up, electrical or optical measurements. No independent full-chain BER/EMI simulation, converter loop or failure-transient signoff, FPGA or remote-board audit, production tolerance analysis of every passive, exhaustive library/3D collision review, insulation certification or JLC release check. Performance under the 6.63 MHz field and within the enclosure remains open.

**PROPOSED release sequence.** Close #1–2 and #5 on the schematic first. Run the #3 regression with the implemented transfer and prove #4 silent on a fixture. Freeze actual parts and CAM tolerances, rerun CAD checks, then validate on a protected dummy load before fitting D10. Use the revised optical peak limit in the first illuminated test.
