# Receiver A0 build 02 · JLCPCB placement overlay

**PROPOSED for assembly.** The corrected preview was reviewed on 2026-12-14.
U30 and vendor production proof remain open. The original board, footprints,
Gerbers and stencil stay at [build 02](https://github.com/daharoni/photodiode-lvds-receiver/releases/tag/pcb-rev-a0-build-02).

From the repository root, supply the extracted release directory and a new output directory.

```sh
python3 tools/jlcpcb_a0_02.py A0-02/JLCPCB /tmp/receiver-a0-02-jlc
```

Upload the generated pair together. The [generator](../../tools/jlcpcb_a0_02.py)
requires the exact released BOM and CPL by SHA-256 to prevent applying offsets
twice or to a changed board. For another build, compare each LCSC code, footprint,
layer, origin and angle with the new pad coordinates before carrying offsets forward.

## VERIFIED in the placement preview

All 77 part groups remained matched after reprocessing. The placement lists
matched the 92 top and 74 bottom references by side and JLCPCB part code.
The BOM maps U1, C25, R14, R40/R41, R54 and SW60/SW61 to the reviewed
alternates. Use the LCSC and MPN columns for sourcing. U1's original comment
retains the schematic reel suffix DDCT while the selected device is DDCR.

Deltas below apply directly to the released CPL (mm, negative Y, degrees
modulo 360). No additional bottom-side mirroring is applied. Compared with
the release's Assembly/Pin-check.csv and the board copper in the viewer.

| References | Angle change | Position change | Visual check |
|---|---:|---|---|
| U3, U11, U20, U50, U51, U52 | −90° | none | Lead axes and orientation markers against top pads |
| Q1–Q4, U6 | 180° | none | Single lead opposite paired pads |
| U5, U61–U64 | +90° | none | Bottom lead rows align, including SOIC and MSOP |
| D5 | 180° | none | Anode indicator to the right in mirrored bottom view, cathode on HV_OUT |
| J50 | 0° | X −1.80 to 118.26 | Both pairs of shell tabs aligned with slots and SMT tails over A pads |
| U60 | 180° | Y +2.70 to −88.70 | Pad-array origin replaces body center. Antenna faces the board edge and body fits the outline |

## UNRESOLVED before production

U30 (C2863402, OPA2320AIDR) displayed a placeholder at the correct SOIC
center. Keep the original 0° until a vendor proof shows the actual leads.
In bottom view with USB left, pad 1 is lower right at CPL coordinates
(78.175, −76.545) mm, on the inverting input of channel A.
Verify that corner, diode polarity, module lands and connector holes on the
proof. [JLCPCB's preview guide](https://jlcpcb.com/help/article/pcb-assembly-faqs-part-2)
explains the limits of orientation markers. All original CAM and hand-fit holds remain.

## Reproduction check

The uploaded pair had these SHA-256 digests.

```text
ad1a7e3ceebf98fa33191984ca0c536e2f99682597980b144e6216d3e583d767  BOM-A0-02-JLC.csv
f106a2eb4f96d8e4758b29119e3249580539a2ae34cadce7c4d176b2d2989918  CPL-A0-02-JLC.csv
```
