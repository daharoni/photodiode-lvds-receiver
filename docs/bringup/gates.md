# Bring-up gates

No gate has been started. Goals marked "goal" are provisional, not user-approved requirements.

2026-12-14: Daniel deferred the bench and arena measurements ("we should move forward without them", decision 35); design work proceeds without them, so every G1 item below stays open and every number in the design docs stays calculated, not measured.

**A0 build 02 assembly hold (PROPOSED).** Do not connect USB or power to the proposed 166-placement assembly as delivered. Fit and independently inspect the 12 omitted SMD parts listed in the [board README](../../hardware/pcb/receiver-module/README.md), including the feedback and protection dividers, first. Keep J1 open. Leave D10 out for the protected dummy-load checks.

## G1: fast-path proof

Simulation inputs (SIMULATED, ngspice 47 with TI models, `docs/simulation/README.md`; no parasitics, no tolerances, nothing measured): compare each G1 measurement below with the simulated number named in its item. The sims could not show: the cascade OPA857 -> C51 -> OPA855 end to end; the TLV3605 or any noise/BER (no model); the real OPA855 clip level and recovery (the model clips 0.25-0.35 V below the datasheet VOL and limit-cycles); the OPA855 loop-gain phase in a second simulator (ngspice AC polarity quirk); the OPA857 at 6 pF in silicon (model validated only at 1.5 pF); PCB and package parasitics, tolerances, temperature.

Acceptance: optical eye at the fixed post-amp gain is open at target rate across the bias range and both TIA gains; supplies meet the worst-case 3V3 load with the fan-out buffer; the TIA to post-amp coupling and the comparator overdrive are within limits.

- [ ] Pre-board, no Rev A needed (review A4, decision 31): measure the optical power actually delivered to the APD in the real arena. Candidate emitter at the real geometry through the real bandpass filter onto a calibrated photodiode or the S12023-10 at M = 1; DC or lock-in photocurrent with the LED aimed at the receiver (direct plus diffuse) and aimed away (diffuse only); ambient with the LED off. Record arena dimensions and the wall material. This collapses the emitter working-point table in link-budget.md to one row and sets the LED current before the emitter is frozen.
- [ ] Verify APD VBR and gain-vs-bias curve per unit at room temperature (S12023-10; record operating voltage for M = 50 and 100)
- [ ] Confirm APD bias supply ripple/noise at the APD node with the TIA running (HV safety rules observed); compare SYNC/MODE float (pulse-skip) vs Burst
- [ ] Cathode-capacitor discharge test into a sacrificial TIA (C50 10 nF vs 4.7 nF)
- [ ] Verify bias temperature tracking over 15-35 C (M stays within the DAC_HV trim range)
- [ ] Verify ambient saturation margin with the real optical filter (OPA857 20k linear range, 60 uA input)
- [ ] Record wavelength and optical power; FDS010 checks only if the bench fallback is used
- [ ] Load-test supplies (3V3 with the fan-out buffer, 3V3_D, HV): sequencing, ripple, thermal, bias startup
- [ ] Optical eye/step/saturation test across the bias range and both TIA gains at the fixed post-amp gain (decision 12)
- [ ] Post-amp clip test: 2x and 10x over the 9 uA (20k) clip point with a 5-UI pattern; measure recovery and zero-crossing shift against the 3 ns datasheet figure. The simulation (OPA855 model, recovery under 1 ns, limit cycle at its 0.8 V floor) is not a prediction for the real part: look for any oscillation on OUT while overdriven and for the real clip level near 1.05-1.15 V
- [ ] OPA855 stability at RF 301 / RG 49.9 as built: closed-loop frequency response or a fast step at PA_OUT, compare with the simulated 0.1 dB peaking, 2.13 GHz -3 dB, about 1 % overshoot on 2 ns edges (with 0.5 pF of layout parasitics the sim gives 0.4 dB peaking near 0.85 GHz and 75 degrees of margin, decision 27; TP10 is on LPF_OUT since then, so probe PA_OUT at R56's U11-side pad); also check the idle level at OUT against both the model (1.578 V) and the derived 1.73 V
- [ ] OPA857 at 6 pF in both CTRL modes: -3 dB bandwidth, peaking and the eye at 50 Mb/s; compare with the simulated 20k 13.8 % overshoot / 12.6 ns to 2 % and 5k 1.7 % / 4.7 ns. The 20k eye at 6 pF is the key measurement (ISI risk); the 5k eye shows whether 5k can be the preferred mode
- [ ] VCM_REF buffer: step the load or the divider and look for ringing at VCM_REF with C101 1 uF and R102 10 ohm; compare with the simulated 87.6 deg PM and 0.96 mV shift per 100 mV via 1 k
- [ ] Comparator small-signal test: 5-30 mV pulses at VCM 1.65 V; delay, jitter, effective input noise; bias-current offset through the 1 k returns
- [ ] Chain noise at the comparator input with the APD (6 pF) connected, 20k and 5k
- [ ] Measure AC-coupling response to training, gaps and abrupt light changes (baseline wander with 8b/10b)
- [ ] CTRL (20k/5k) and bias-step switching transients: how long until the slicer is valid again
- [ ] eFuse U5 TPS259631 (decision 14): measure OV cut-off (calculated 5.76-6.20 V), UVLO rising/falling (4.06-4.32 V / 3.72-4.00 V), ILIM (0.68-0.84 A) and first-plug inrush with C32 47 nF and the estimated 25 uF on +5V (calculated ramp about 5.3 ms, about 23 mA); check FLT and the IMON test point
- [ ] Fan-out U50 (SN65LVDS104): LVDS eye at the receptacle on both TX pairs through a 2 m certified cable at 50 Mb/s, VOD and common mode against the ECP5 +-100 mV threshold, 3V3 current with outputs 1-3 enabled; J51 output 3 scope eye
- [ ] USB auto-reset and download through the 22 ohm R193/R194 and the USBLC6: esptool/browser flashing of an empty-flash module from a laptop root port, RESET/BOOT recovery, 3V3_D rise versus the EN RC
- [ ] Establish the actual HV_MON conversion on the protected setup before relying on firmware thresholds. The current BOARD_HV_MON_DIVIDER is 101.0, the unloaded ratio is 100.60 and ADS1115 loading is uncalibrated. Resolve the scale and verify thresholds across the operating range. Check U6 cathode current during rail droop.
- [ ] 3V3_D rail-loss test (decision 35a) on a protected dummy load (current-limited, HV-rated load, never an APD or TIA): with 5 V present, short 3V3_D, then remove it, then slowly collapse it with a bench supply; HV must stop each time (EN = 0.618 x 3V3_D, converter off below 3V3_D = 2.50 to 2.66 V calculated, LT8365 Rev. A p.4 thresholds). Also record RESET behaviour and a blank-flash module in the same test
- [ ] OVP limiter fault test (decision 35b) on a protected dummy load: open the FBX ladder (lift R8 or short FBX through 1 M), record the trip voltage at the cathode side and the SW peak with a probe at the switch node; calculated trip 229 V nominal, band 222.0 to 238.8 V, SW peak at most 143 V (150 V abs max). If the trip reads below 225 V, cap the firmware hv_max below it (the DAC top of range is 219 V)
- [ ] Discharge time below the clamp (decision 35d): with D5 fitted, turn HV off from 220 V and record the time for the APD-side bias to fall to 30 V with a high-impedance HV-rated method (not a 50 ohm termination); calculated tau 0.4 to 0.8 s, 220 V to 30 V in about 0.8 to 1.6 s
- [ ] Clamp current with D5 fitted (decision 35d): inject 10-250 uA at the APD node and confirm the clamp knee and the cathode short current (about 6 mA with R19 + R50) are unchanged by D5; check D5 reverse leakage does not shift the clamp
- [ ] D50 leakage (decision 35h): measure VBUS current into the SMF5.0A at 5.25 V and at the eFuse cut-off; its standoff is below the USB maximum, so leakage of some hundreds of uA is possible; if it is a problem, fit the SMF6.0A drop-in
- [ ] U4 peak current at boot and flash write (decision 35h): measure the 3V3_D current peaks against the 300 mA TPS7A2033 rating (the ESP32-C6-MINI-1 recommends a 0.5 A supply; the radio is never started)
- [ ] USB-alone self-test current: total +5V input current at dark, with HV at 220 V and 0.5-1 mA load, and at ESP32 boot/flash-write peaks, against the 0.19 A (0.24 A margin) estimate and the 0.5 A USB default; measure the CC1/CC2 voltages at the pins and at the ADC (CC1_SENSE/CC2_SENSE) with a real source port and with 2-3 laptops/hubs; confirm class and orientation classification

## G2: range-trim proof (replaces the detector-coupon proof; decision 12)

Goal: show that the ESP32's slow trim (APD bias via DAC_HV, TIA_CTRL 20k/5k) holds the link near the Q(M) optimum using RSSI and FPGA validity, and that no analog AGC is needed because intensity changes track animal motion.

- [ ] RSSI vs photocurrent across M and 20k/5k; monotonic, repeatable, temperature drift bounded
- [ ] PRBS BER vs photocurrent at fixed settings: confirm the single-setting window (10 to 12 dB optical unclipped from the Q = 6 floor to the post-amp clip, about 19 dB optical / 39 dB electrical to OPA857 saturation; decision 31) and the clip-region behaviour
- [ ] Trim-loop step response: light step of 10 dB up and down; time to valid frames; no oscillation between 20k/5k
- [ ] APD M vs bias and temperature per unit; DAC_HV EEPROM default and HV_DIS gating verified
- [ ] First boot of every board (decision 20): with a blank MCP4728 HV stays off; the firmware provisions the EEPROM itself (C = 0xFFF, B = 0x800, VREF = VDD) and self-test step 3 passes; J1 is never fitted before that

## G3: system-behaviour proof

- [ ] Dark start, weak light, sudden strong light, interruption and return (firmware trim + FPGA reacquisition)
- [ ] Threshold trim (DAC_TH) eye walk: BER vs threshold offset, centre found by firmware
- [ ] Latch/shutdown/independent-clock timeout behaviour; CAN link under load; module identity
- [ ] 6.63 MHz field injection with the module in the housing

## G4a: pre-order checks (before any board is ordered; split from G4 by decision 35)

A0 build 02 (2026-12-14, local DFM candidate). KiCad 10.0.5 ERC 0/0, saved and refilled DRC 11 accepted and zero opens, all 645 schematic pin/net associations matched. The prior independent review covered the design and assembly split. Build 02 changes the two center reliefs and silkscreen and requires vendor review. A separate review of the 166-position assembly split confirmed omission of D10, J51 and 12 hand-fit SMD parts. The selected stencil omits all hand-fit and DNP apertures. L2 land span/gap is 3.00/1.25 mm versus 2.00/0.90 mm in the Murata DFE201210U drawing. The calculated minimum longitudinal overlap is 0.175 mm at 0.10 mm offset. Keep L2 hand-fit only and inspect both fillets. Check U60 and J50 body centers, all rotations and the vendor rail plan at preview. No quote, CAM acceptance, hardware testing or manufacturing approval yet.

- Pre-order (decision 14 / fab settings): order the receiver module at JLCPCB with "Min via hole size/diameter" = 0.25 mm/(0.35/0.4 mm) (the high-precision tier; JLCPCB then auto-selects "4-Wire Kelvin Test" and "FR4 Tg155", extra cost), 6 layers, JLC06161H-3313, ENIG, impedance control; confirm the 90/100 ohm trace geometries in JLCPCB's impedance calculator (ours are computed, PROPOSED); the J50 hole waiver in `receiver-module.kicad_dru` relies on the DFM pass with that option on 2026-10-09 (`hardware/pcb/j50-dfm-test`). Via covering = "Epoxy Filled & Capped" for ALL vias (decision 30; 260 vias total on A0 build 02): confirm at quote time that JLCPCB's DFM accepts 0.25/0.45 vias with filling on that tier, and record the price. PROPOSED.

Acceptance: CAD and fab checks below pass before any board order.

- [ ] Impedance calculator, DFM and quote with filled and capped vias (above)
- [ ] Würth approval for the modified J50 center reliefs and written JLCPCB CAM confirmation of the two 0.45 × 1.60 mm plated slots (0.85 × 2.00 mm GND pads) and the 0.40 +0.05/-0 mm finished holes of the B-row pins (decision 35, review finding 12)
- [ ] BOM freeze with manufacturer part numbers (decision 35f: C8/C50 HRE CGA1210C0G103J631QT, L2 Murata DFE201210U-R47M=P2, U64 SN65HVD230DR, D5 S1JFL) consignment or hand-solder of D10 (not stocked by LCSC), U20 stock confirmed at order time (LCSC C3659272, low stock) or consigned, and the UNRESOLVED part checks of decision 35f closed: Bivar spacer fit on the S12023 leads, the HRE capacitor datasheet, the Murata L2 land pattern
- [ ] D10 spacer Bivar 116-060 (nylon, 1.5 mm, TO-18) on order with the board
- [ ] Final DRC disposition re-checked (11 items accepted in writing, decision 33, `docs/review/2026-10-22-rev-a-review/README.md`) after the decision 35 layout (routed 2026-12-14: 0 unconnected, DRC 11 unchanged); Daniel's own look at the routed board
- [ ] Pre-order CAD checks: symbols/footprints/pin maps, ERC, DRC, stackup
- [ ] Independent CAD review after decision 35 (the 2026-12-14 review found single faults earlier decisions did not cover)
- [ ] D10 pad spacing waiver (decision 25): confirm the ordered footprint has the 1.0 mm pads (lab-library PR #65, merged), then after assembly clean the APD end and conformal-coat the solder side around D10 with the window kept clear; the cathode-to-case gap is 0.80 mm, below the uncoated figure and above the 0.4 mm coated one ; mount D10 on its 1.5 mm insulating TO-18 spacer (decision 26) before soldering, window centred on the can, and record the spacer part once chosen

## G4b: system tests after build

Acceptance: BER measured against known transmitted truth meets the approved target (BER <= 1e-9 is a provisional goal); redundancy works.

- [ ] BER vs known transmitted truth
- [ ] Redundancy tests: skew, missing lane, conflicting frames, CRC errors, rejoin
- [ ] Laptop foreign-host test (decision 14): plug a module into two different laptops (ideally two OSes/vendors, USB 3 Type-C), scope the CAN pins and the LVDS pair: does the host treat the 10-25 kohm per pin CAN load as a termination, SS receiver-detect, SBU handling; module stays harmless and the CAN is silent; decide the foreign-host mitigations (draft open item 3) afterwards
- [ ] 3 m cable check (decision 14): for a specific candidate passive cable, DC continuity of the SS wires (A2 to B11 etc.: a few ohms for passive full-featured), then scope LVDS and CAN through it; accept 3 m only for that cable
- [ ] CAN with 14 stubs (decision 14): bus with one split termination at the breakout, 125 kbit/s, R199 100 k, stubs up to 3 m: error counters, edges
- [ ] CAN-to-LVDS crosstalk inside the cable (decision 14): CAN edges (about 2 V) against the adjacent LVDS pair (about 350 mV); BER with CAN traffic on versus off
- [ ] USB-PD charger or hub plugged into a module (decision 14): stays at 5 V, hard-reset VBUS dip tolerated; hub-powered current behaviour
