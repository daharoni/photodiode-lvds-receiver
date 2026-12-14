# Independent design review, 2026-12-14 (Codex, gpt-6.3-astra)

An independent review of Rev A at commit d293438, run read-only on the
working tree. The full report is `review.md`. `independent.txt` is the first
pass the reviewer recorded before reading the October review. The small
check scripts it ran are `checks.py` (output in `checks.out`), `gate.c` (a
host model of the HV gate) and `rssi*.cir` (ngspice decks of the RSSI
follower driving C198). The vendor sheets it fetched were not kept. Nothing
in this review was measured, and VERIFIED in the report means checked against
documents, software, the netlist or the CAD files only.

The decisions taken on the findings are decision 35 in
`docs/decision-log.md` (Daniel delegated the choices on 2026-12-14). The
firmware fixes are in commit a853494 and the hardware and docs in commit
cc5c437 and the one after it.

| # | Finding (short) | Severity | Outcome |
|---|---|---|---|
| 1 | Loss of 3V3_D defeats the HV inhibit and its backup | Blocker | Fixed on paper: EN divider fed from 3V3_D (35a). G1 rail-loss test open. |
| 2 | Limiter sees a delayed, load-dependent voltage | Blocker | Fixed on paper: limiter on its own divider (35b). G1 trip test open. |
| 3 | Firmware uses the pre-decision-19 DAC network | Blocker | Fixed in firmware (35i), with a plant test on the host. |
| 4 | Laptop self-test drives CAN onto the host's SuperSpeed pins | Blocker | Firmware half fixed: loopback only after `can txtest` (35i). Host-side electrical check stays open under G4b (foreign host). |
| 5 | HV_MON cannot show cathode discharge | Blocker | Fixed on paper: D5 across the clamp (35d); 50 ohm cathode method withdrawn. G1 discharge test open. |
| 6 | Factory DAC blocks first arming; POR bit misread | Major | Fixed in firmware: EEPROM provisioned at boot, readback check (35i). |
| 7 | Strong-light endpoint exceeds the APD limit | Major | Fixed in docs: on-state limit about 150 uA, `docs/optical-link-interface.md`. |
| 8 | ADC capacitors on the source side of R206-R208 | Major | Fixed (35c). |
| 9 | Adjustable rail has little low-corner allowance | Major | Fixed: R1/R2 0.1 % (35f). |
| 10 | U4 below the ESP32 supply recommendation | Major | Accepted: radio never started; G1 peak-current test (35h). |
| 11 | External HV spacing below the project rule | Major | Fixed: DRC rule "hv pad to zone" 1.25 mm (35e). |
| 12 | J50 finished-hole agreement | Major | Accepted: written JLCPCB CAM confirmation in G4a. |
| 13 | Obsolete U64 and unproven HV parts | Major | Fixed: SN65HVD230DR, C8/C50 630 V C0G named (35f). |
| 14 | VBUS TVS standoff below maximum VBUS | Major | Accepted: SMF5.0A kept, G1 leakage test; SMF6.0A is the upgrade (35h). |
| 15 | Filter specification lacks an off-axis aperture check | Minor | Accepted: note in `hardware/mechanical/README.md`. |

"Fixed on paper" means the schematic and docs are changed; none of it has run
on a board.
