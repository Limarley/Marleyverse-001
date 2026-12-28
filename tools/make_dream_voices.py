#!/usr/bin/env python3
"""Writes Source/DreamVoices.h: 32 original voices for Marleyverse-001, in the DX7 32-voice format."""
import sys
P = lambda a, d, s, r, l2=80: ([a, d, s, r], [99, l2, 0, 0])        # plucked: decays to silence
S = lambda a, d, s, r, l2=95, l3=90: ([a, d, s, r], [99, l2, l3, 0])  # sustained
ORG = S(96, 60, 60, 78, 99, 99)
def O(ratio, level, env, vel=2, det=0, scale=2, ams=0, fixed=None):
    """ratio: frequency ratio (coarse and fine are derived)"""
    if fixed is not None: coarse, fine, mode = fixed[0], fixed[1], 1
    else:
        coarse = 0 if ratio < 1 else int(ratio); unit = 0.5 if coarse == 0 else coarse
        fine, mode = round((ratio / unit - 1) * 100), 0
    return dict(env=env, coarse=coarse, fine=fine, mode=mode, level=level, vel=vel, det=det + 7, scale=scale, ams=ams)
VOICES = []
def V(name, alg, fb, *ops, lfo=(35, 0, 0, 0, 0), pms=2, sync=1, transpose=24, pitch=None):
    """ops: operator 1 to 6. lfo: speed, delay, pitch depth, amp depth, wave"""
    assert len(name) <= 10 and len(ops) == 6, name
    b = []
    for o in reversed(ops):
        r, l = o['env']
        b += r + l + [39, 0, 0, 0, (o['det'] << 3) | o['scale'], (o['vel'] << 2) | o['ams'], o['level'], (o['coarse'] << 1) | o['mode'], o['fine']]
    b += (pitch or [99, 99, 99, 99, 50, 50, 50, 50]) + [alg - 1, (sync << 3) | fb] + list(lfo[:4]) + [(pms << 4) | (lfo[4] << 1), transpose]
    b += name.ljust(10).encode()
    assert len(b) == 128 and all(0 <= x < 128 for x in b), name
    VOICES.append(bytes(b))
OFF = O(1, 0, ORG)
SINE, SQUARE = 4, 3

# Pads and atmospheres
slow = S(38, 35, 30, 34); slower = S(30, 28, 26, 30); drift = S(28, 22, 20, 32, 80, 70)
V('NIGHT SKY',  5, 4, O(1, 96, slow, 1, -4), O(1, 62, drift, 2), O(1, 95, slow, 1, 4), O(2, 58, slower, 2), O(2, 82, slower, 1, 2), O(3, 52, drift, 2), lfo=(28, 40, 7, 0, SINE))
V('PALE MOON', 22, 5, O(1, 95, slow, 1, 3), O(1, 60, slower, 2), O(1, 90, slow, 1, -5), O(2, 84, slow, 1, 4), O(4, 72, slower, 1, -2), O(1, 58, drift, 2), lfo=(24, 50, 6, 0, SINE))
V('RED DOOR',   2, 6, O(1, 97, slow, 1, 2), O(1, 70, drift, 3), O(0.5, 95, slow, 1, -3), O(1, 66, slow, 2), O(1, 55, drift, 2), O(3, 50, slower, 1), lfo=(18, 30, 9, 0, SINE))
V('LIMINAL',    5, 2, O(1, 96, slower, 1, -6), O(3.5, 48, drift, 2), O(1, 95, slower, 1, 6), O(1.41, 46, slower, 2), O(0.5, 88, slow, 1), O(1, 58, drift, 1), lfo=(12, 0, 12, 0, SINE), pms=3)
V('GLASS FOG',  5, 3, O(2, 90, slow, 1, -3), O(7, 44, slower, 3), O(1, 96, slow, 1, 3), O(2, 56, drift, 2), O(4, 74, slower, 1), O(11, 40, drift, 2), lfo=(30, 60, 5, 0, SINE))
V('CHOIR 001',  5, 5, O(1, 97, S(48, 40, 35, 42), 1, 2), O(1, 58, slow, 2), O(2, 84, S(44, 40, 35, 42), 1, -3), O(1, 54, slow, 1), O(5, 66, slow, 1, 4), O(1, 50, slow, 1), lfo=(36, 45, 11, 0, SINE))
V('SLOW TAPE', 16, 5, O(1, 99, slow, 1), O(1, 60, drift, 2, 3), O(0.5, 56, slow, 1, -4), O(1, 48, slower, 1), O(2, 54, drift, 2, 5), O(1, 50, slower, 1), lfo=(8, 0, 20, 0, SINE), pms=3)
V('AFTERIMAGE', 5, 6, O(1, 94, S(80, 30, 24, 26, 78, 60), 3, -5), O(2, 64, S(84, 38, 24, 26, 60, 40), 4), O(1, 94, S(26, 26, 24, 28), 1, 5), O(1, 62, slower, 2), O(3, 76, S(24, 24, 24, 28), 1), O(1, 50, slower, 1), lfo=(26, 50, 7, 0, SINE))
# Keys
ep = P(96, 32, 24, 52, 88); tine = P(98, 58, 40, 60, 55); body = P(95, 40, 28, 55, 82)
V('VELVET EP',  5, 4, O(1, 98, ep, 2, 2), O(1, 66, body, 5), O(1, 96, ep, 2, -3), O(1, 58, body, 4), O(1, 84, tine, 5), O(13, 60, tine, 6))
V('DUSK KEYS',  5, 5, O(1, 98, ep, 2, -3), O(1, 72, body, 6), O(1, 94, ep, 2, 4), O(3, 52, tine, 5), O(2, 80, body, 3), O(7, 50, tine, 6), lfo=(32, 0, 5, 0, SINE))
V('MARLEY EP',  5, 6, O(1, 99, ep, 2, 3), O(1, 62, body, 6), O(1, 97, ep, 2, -4), O(1, 68, body, 5), O(2, 82, tine, 4, 2), O(15, 57, tine, 6), lfo=(30, 20, 4, 0, SINE))
V('TOY ROOM',   5, 2, O(2, 97, P(99, 45, 38, 60, 70), 3, 2), O(6, 54, P(99, 62, 50, 60, 40), 5), O(1, 88, P(99, 40, 34, 58, 75), 2, -4), O(4, 48, tine, 4), O(8, 70, P(99, 66, 55, 60, 45), 4), O(3, 44, tine, 3))
V('BENT PIANO', 3, 6, O(1, 98, P(97, 36, 25, 58, 85), 3, 3), O(1, 74, P(96, 42, 28, 58, 78), 5), O(4, 52, tine, 6), O(1, 96, P(97, 34, 24, 58, 84), 3, -5), O(2, 66, P(96, 45, 30, 58, 70), 5), O(1, 60, body, 4))
V('CATHEDRAL', 32, 4, O(0.5, 92, ORG, 0, 1), O(1, 94, ORG, 0, -2), O(2, 88, ORG, 0, 2), O(3, 78, ORG, 0), O(4, 80, ORG, 0, -3), O(8, 68, ORG, 0, 3), lfo=(38, 30, 4, 0, SINE))
V('REDORGAN',   5, 6, O(1, 97, ORG, 0, 2), O(1, 68, ORG, 1), O(2, 90, ORG, 0, -3), O(2, 56, ORG, 1), O(3, 84, P(98, 60, 50, 70, 60), 3), O(6, 50, tine, 3), lfo=(42, 0, 8, 0, SINE))
V('HARPSI-X',   5, 7, O(1, 96, P(99, 48, 34, 68, 78), 1), O(3, 76, P(99, 44, 32, 68, 80), 2), O(2, 90, P(99, 50, 36, 68, 75), 1, 3), O(5, 68, P(99, 48, 36, 68, 74), 2), O(1, 88, P(99, 46, 34, 68, 78), 1, -3), O(1, 80, P(99, 40, 30, 68, 84), 2))
# Bells and mallets
bell = P(98, 34, 26, 32, 80); bmod = P(98, 38, 28, 32, 70)
V('DOORBELL',   5, 3, O(1, 96, bell, 2, 2), O(3.5, 66, bmod, 3), O(2, 88, bell, 2, -4), O(1.41, 64, bmod, 3), O(4, 78, P(98, 50, 40, 40, 60), 3), O(2.76, 60, tine, 3))
V('ICE BELLS',  5, 2, O(2, 94, bell, 2, 3), O(7, 58, bmod, 4), O(4, 84, bell, 2, -3), O(9, 50, bmod, 4), O(1, 90, P(98, 30, 24, 32, 85), 2), O(5.4, 48, bmod, 3))
V('MUSIC BOX',  5, 0, O(4, 95, P(99, 48, 36, 45, 72), 3, 1), O(5, 46, tine, 4), O(2, 88, P(99, 45, 34, 45, 74), 2, -2), O(11, 44, tine, 4), O(8, 72, P(99, 62, 50, 50, 50), 4), OFF, transpose=24)
V('NIGHTVIBES', 5, 2, O(1, 98, P(98, 33, 27, 45, 82), 2), O(4, 52, P(98, 50, 40, 50, 55), 5), O(1, 90, P(98, 31, 26, 45, 84), 2, 3), O(1, 46, body, 3), O(4, 74, P(98, 52, 40, 50, 50), 4), OFF, lfo=(40, 0, 4, 0, SINE))
V('WOODBLOOM',  5, 3, O(1, 99, P(99, 56, 42, 62, 68), 2), O(2.4, 62, P(99, 72, 60, 65, 30), 6), O(1, 92, P(99, 52, 40, 60, 70), 2, 4), O(4, 54, P(99, 68, 55, 65, 35), 5), O(3, 80, P(99, 70, 55, 65, 40), 4), O(5, 58, tine, 5))
V('KALIMBA 7',  5, 1, O(1, 99, P(99, 46, 36, 55, 74), 2, -2), O(5.5, 50, P(99, 68, 55, 60, 35), 6), O(1, 90, P(99, 42, 34, 52, 78), 2, 3), O(3, 48, tine, 5), O(6, 72, P(99, 64, 52, 60, 45), 5), OFF)
# Bass
low = dict(transpose=12)
V('DEEP DREAM', 1, 5, O(1, 99, S(97, 45, 35, 68, 92, 82), 1), O(1, 66, P(97, 50, 32, 65, 75), 5), O(0.5, 94, S(97, 45, 35, 68, 92, 84), 1), O(1, 58, P(97, 48, 34, 65, 72), 4), OFF, OFF, **low)
V('RUBBER 001', 16, 6, O(1, 99, S(98, 42, 32, 70, 88, 70), 1), O(1, 76, P(98, 56, 38, 68, 62), 6), O(0.5, 70, P(98, 48, 34, 68, 72), 4), O(1, 56, P(98, 60, 45, 68, 50), 4), O(3, 62, P(98, 64, 48, 68, 45), 6), O(1, 58, body, 3), **low)
V('FM GROWL',   2, 7, O(1, 98, S(96, 50, 40, 70, 96, 90), 1, 2), O(1, 82, S(70, 40, 34, 68, 80, 68), 5), O(1, 96, S(96, 50, 40, 70, 96, 90), 1, -3), O(2, 74, S(64, 40, 34, 68, 82, 66), 4), O(1, 64, S(80, 40, 34, 68, 85, 70), 3), O(1, 60, ORG, 2), **low)
V('SUB FLOOR',  5, 0, O(1, 99, S(96, 50, 40, 66, 97, 94), 0), O(1, 40, P(96, 55, 40, 66, 60), 4), O(0.5, 92, S(96, 50, 40, 66, 97, 94), 0), OFF, O(2, 66, P(98, 62, 50, 68, 45), 5), O(1, 52, tine, 4), **low)
# Leads and strings
lead = S(90, 55, 45, 68, 97, 94)
V('NEON LEAD',  5, 6, O(1, 97, lead, 1, 3), O(1, 76, S(86, 48, 40, 66, 88, 80), 4), O(1, 95, lead, 1, -4), O(2, 68, S(84, 46, 40, 66, 86, 78), 4), O(2, 80, lead, 1), O(1, 64, lead, 2), lfo=(37, 55, 12, 0, SINE), pms=3)
V('LONELY SIN', 5, 0, O(1, 99, S(66, 50, 45, 56, 97, 95), 1), O(1, 42, S(60, 45, 40, 55, 80, 70), 3), O(2, 70, S(60, 45, 40, 55, 90, 80), 2, 2), OFF, OFF, OFF, lfo=(34, 50, 16, 0, SINE), pms=3)
V('STRINGS 01', 2, 7, O(1, 97, S(52, 40, 35, 48), 1, 4), O(1, 74, S(50, 38, 34, 48, 92, 88), 2), O(1, 96, S(50, 40, 35, 48), 1, -5), O(1, 70, S(48, 38, 34, 48, 92, 88), 2, 3), O(2, 60, slow, 2), O(1, 56, slow, 2), lfo=(34, 35, 9, 0, SINE))
V('BRASS FOG', 22, 6, O(1, 95, S(64, 45, 40, 58), 1, 3), O(1, 74, S(54, 42, 38, 55, 88, 80), 4), O(1, 90, S(62, 45, 40, 58), 1, -4), O(1, 88, S(60, 45, 40, 58), 1, 5), O(2, 80, S(60, 45, 40, 58), 1), O(1, 72, S(52, 42, 38, 55, 88, 80), 4), lfo=(33, 45, 7, 0, SINE))
# Strange things
V('EYE BLINK',  5, 7, O(1, 95, P(99, 50, 40, 50, 70), 2), O(1.73, 78, P(99, 46, 38, 50, 68), 4), O(3, 86, P(99, 58, 44, 50, 60), 3), O(0.5, 74, P(99, 52, 40, 50, 66), 4), O(5, 76, tine, 3), O(1, 70, tine, 3), lfo=(70, 0, 40, 0, SQUARE), pms=4, pitch=[94, 70, 60, 60, 60, 46, 50, 50])
V('LAST TRAIN', 2, 7, O(1, 94, slower, 1, 6), O(0.5, 78, slower, 2), O(1.5, 90, slower, 1, -6), O(1.41, 72, drift, 2), O(2.76, 66, slower, 2), O(1, 74, slower, 1), lfo=(6, 0, 45, 0, 0), pms=4)

assert len(VOICES) == 32 and len({v[118:] for v in VOICES}) == 32
data = b''.join(VOICES)
with open(sys.argv[1] if len(sys.argv) > 1 else 'Source/DreamVoices.h', 'w') as f:
    f.write('// 32 original voices. Generated by tools/make_dream_voices.py: edit that file, not this one.\n#pragma once\n#include <cstdint>\nnamespace dx7 {\ninline constexpr uint8_t kDreamVoices[4096] = {\n')
    for i in range(0, 4096, 32): f.write(','.join(map(str, data[i:i + 32])) + ',\n')
    f.write('};\n}\n')
