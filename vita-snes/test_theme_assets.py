#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
from pathlib import Path
import re,struct
root=Path(__file__).resolve().parent.parent
source=(root/'vita-snes/themes.h').read_text(encoding='utf-8')
names=re.findall(r'\{"([^"\n]+)",\{rgb\(',source)
assert names==['Mother 3','Onett Blue','Ness Stripe','Magicant Pink','PSI Glow','Saturn Valley','Fourside Nights','Summers Sunset','Twoson Forest','Happy Happy','Starman Silver','Dark Mode']
data=(root/'gpsp-native/fonts/strawberry.bin').read_bytes()
def width(text,face):
    return sum(struct.unpack_from('<HHBBbbH',data,(face*95+ord(ch)-32)*10)[-1] for ch in text)/64
for name in names:
    assert width(name,4)<=140,(name,width(name,4))
    assert width(name,3)<=320,(name,width(name,3))
data=(root/'gpsp-native/fonts/unicode.bin').read_bytes()
h=struct.unpack_from('<6I',data);codes=set(struct.unpack_from('<%dI'%h[3],data,24))
assert all(ord(c)<128 or ord(c) in codes for c in 'Th?me????')
print('Theme list names fit both menu layouts; localized heading glyphs are present')
