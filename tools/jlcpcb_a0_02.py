#!/usr/bin/env python3
"""Generate a vendor-specific pair from the untouched A0-02/JLCPCB release."""
import argparse
import csv
import hashlib
import io
from decimal import Decimal
from pathlib import Path

# Bind to the exact release, including part codes, sides, origins and angles.
DIGEST = {
    'BOM.csv': '290fc518ad72d9c16f4cfe6370eed065d56bbabc78eb0af769c9a1eaad3f7515',
    'CPL.csv': '8feff00de59ba6636153b29030b66520814de311afa708b7b9dfd53f889636da',
}
# Signed deltas in the file's coordinate system, after KiCad export.
ROTATIONS = {
    -90: 'U3 U11 U20 U50 U51 U52',
    180: 'Q1 Q2 Q3 Q4 U6 U60 D5',
    90: 'U5 U61 U62 U63 U64',
}
OFFSETS_MM = {'J50': ('-1.80', '0'), 'U60': ('0', '2.70')}
# Approved five-board assembly variants. Keep the schematic comment unchanged.
MATCHES = {
    'C25': ('C577179', 'CC1206JRNPOBBN102'),
    'R14': ('C860126', 'RT0603BRB07150KL'),
    'R40,R41': ('C54102370', 'FRC0805F2494TS'),
    'R54': ('C2083576', 'RQ73C1J49R9BTD'),
    'SW60,SW61': ('C5504987', '434133025816'),
    'U1': ('C48321', 'TPS79901DDCR'),
}


def read(source, name):
    data = (source / name).read_bytes()
    if hashlib.sha256(data).hexdigest() != DIGEST[name]:
        raise ValueError(f'Expected original build 02 {name}. Refusing to reapply offsets.')
    return list(csv.DictReader(io.StringIO(data.decode('utf-8'))))


def generate(source, destination):
    bom = read(source, 'BOM.csv')
    cpl = read(source, 'CPL.csv')
    by_group = {r['Designator']: r for r in bom}
    by_ref = {r['Designator']: r for r in cpl}
    for group, (code, mpn) in MATCHES.items():
        by_group[group]['LCSC Part #'] = code
        by_group[group]['Manufacturer Part Number'] = mpn
    for angle, refs in ROTATIONS.items():
        for ref in refs.split():
            row = by_ref[ref]
            row['Rotation'] = str((int(row['Rotation']) + angle) % 360)
    for ref, delta in OFFSETS_MM.items():
        for key, step in zip(('Mid X', 'Mid Y'), delta):
            row = by_ref[ref]
            row[key] = f'{Decimal(row[key]) + Decimal(step):.5f}'
    destination.mkdir(parents=True, exist_ok=False)
    for name, rows in [('BOM', bom), ('CPL', cpl)]:
        path = destination / f'{name}-A0-02-JLC.csv'
        with path.open('x', newline='', encoding='utf-8') as stream:
            writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
        print(path, hashlib.sha256(path.read_bytes()).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='original JLCPCB directory')
    parser.add_argument('destination', type=Path, help='new output directory')
    args = parser.parse_args()
    generate(args.source, args.destination)
