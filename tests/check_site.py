#!/usr/bin/env python3
"""Checks Dynamic Camera's assumptions against an untouched speed.exe v1.3.
usage: check_site.py path/to/speed.exe"""
import struct, sys

exe = open(sys.argv[1], 'rb').read()
fail = 0
def b(va, n):            # .text and .rdata: file offset = va - 0x400000 for .text
    return exe[va - 0x400000: va - 0x400000 + n]
def rd(va):              # .rdata
    return struct.unpack_from('<I', exe, va - 0x890000 + 0x490000)[0]
def check(ok, what):
    global fail
    print(('ok   ' if ok else 'FAIL ') + what)
    fail |= not ok

pe = struct.unpack_from('<I', exe, 0x3c)[0]
check(struct.unpack_from('<I', exe, pe + 8)[0] == 0x438E4C8C, 'speed.exe v1.3 timestamp')
site = b(0x47DDFE, 5)
check(site == bytes.fromhex('e8cd22ffff'), 'call at 0x47DDFE: ' + site.hex(' '))
check(0x47DE03 + struct.unpack('<i', site[1:])[0] == 0x4700D0, 'call target is Camera::SetCameraMatrix 0x4700D0')
check(b(0x47DDF2, 12) == bytes.fromhex('8b4e1c538d94248400000052'), 'mov ecx,[esi+1C]; push ebx(dT); push matrix')
check(b(0x47D3C0, 6) == bytes.fromhex('558bec83e4f0'), 'Update: push ebp / mov ebp,esp / and esp,-16')
check(b(0x47D685, 3) == bytes.fromhex('8b5d08'), 'ebx = [ebp+8] = dT')
check(rd(0x894CC8 + 8) == 0x47D3C0, 'CubicCameraMover vtable slot 2 = Update 0x47D3C0')
check(b(0x481C42, 6) == bytes.fromhex('c706c84c8900'), 'CubicCameraMover constructor writes that vtable')
check(b(0x47D41C, 6) == bytes.fromhex('8b8e80000000') and b(0x47D423, 6) == bytes.fromhex('89869c000000'),
      'mover +0x80 = CameraAnchor, +0x9C = camera used this frame')
check(b(0x469030, 6) == bytes.fromhex('899610000000') or b(0x469030, 3) == bytes.fromhex('895610'),
      'CameraAnchor::Update stores |velocity| at +0x10')
check(b(0x4700F1, 6) == bytes.fromhex('8dbbe0000000'), 'SetCameraMatrix copies CurrentKey (matrix at +0)')
sys.exit(fail)
