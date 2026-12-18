#!/usr/bin/env python3
"""Check a JMC OS DFU zip the way the Bangle.js 2 bootloader will, before flashing.

Independent of tools/mkdfu.py: it decodes the init packet from scratch and
checks the signature against the public key compiled into Espruino's
bootloader (targets/nrf5x_dfu/dfu_public_key.c), not against our PEM file.

Checks:
  * manifest names an application .bin and .dat that exist
  * init packet: signed, op INIT, type APPLICATION, hw_version 52,
    fw_version 0xff, SoftDevice list includes S140 6.x
  * app_size and SHA-256 match the .bin
  * ECDSA P-256 signature verifies with the bootloader's public key
  * the .bin's vector table points into RAM and into the image

Usage:  tools/check_dfu.py jmc-os.zip
"""

import hashlib
import json
import struct
import sys
import zipfile

import ecdsa
from ecdsa.util import sigdecode_string

# Espruino targets/nrf5x_dfu/dfu_public_key.c: X then Y, each little-endian.
BOOTLOADER_PK = bytes.fromhex(
    "4901b952c5ef41de27476a5527b31ce72d1ecb0fa00c3792be6ab2e99b240395"
    "6593690b5ef09cfda5c02ceef1eca5a1470a9b3f814c5fd407d8a31404c609d3")

APP_START, APP_END = 0x26000, 0xF4000
RAM_START, RAM_END = 0x20000000, 0x20040000
S140_6X = {0xA9, 0xAE, 0xB6}


def varint(buf, i):
    n = shift = 0
    while True:
        b = buf[i]
        i += 1
        n |= (b & 0x7F) << shift
        shift += 7
        if not b & 0x80:
            return n, i


def fields(buf):
    """Yield (field number, value) for a protobuf message; LEN fields as bytes."""
    i = 0
    while i < len(buf):
        k, i = varint(buf, i)
        num, wire = k >> 3, k & 7
        if wire == 0:
            v, i = varint(buf, i)
        elif wire == 2:
            n, i = varint(buf, i)
            v, i = buf[i:i + n], i + n
        else:
            raise ValueError(f"unexpected wire type {wire}")
        yield num, v


def raw_field(buf, want):
    """Return the raw bytes of LEN field `want` exactly as encoded."""
    for num, v in fields(buf):
        if num == want:
            return v
    raise KeyError(want)


def main():
    path = sys.argv[1]
    problems = []

    def check(ok, what):
        print(("  ok   " if ok else "  FAIL ") + what)
        if not ok:
            problems.append(what)

    z = zipfile.ZipFile(path)
    app = json.loads(z.read("manifest.json"))["manifest"]["application"]
    image, dat = z.read(app["bin_file"]), z.read(app["dat_file"])
    print(f"{path}: {app['bin_file']} {len(image)} bytes, "
          f"{app['dat_file']} {len(dat)} bytes")

    signed = raw_field(dat, 2)                       # Packet.signed_command
    sc = dict(fields(signed))
    command = sc[1]
    cmd = dict(fields(command))
    init_raw = raw_field(command, 2)                 # Command.init, as signed

    init, sd_req = {}, []
    for num, v in fields(init_raw):
        if num == 3:
            j = 0
            while j < len(v):
                x, j = varint(v, j)
                sd_req.append(x)
        else:
            init[num] = v
    h = dict(fields(init[8]))

    check(cmd.get(1) == 1, "command is INIT")
    check(sc.get(2) == 0, "signature type ECDSA P-256 / SHA-256")
    check(init.get(4) == 0, "firmware type APPLICATION")
    check(init.get(2) == 52, f"hw_version {init.get(2)} (bootloader wants 52)")
    check(init.get(1) == 0xFF, f"fw_version {init.get(1):#x} (Espruino uses 0xff)")
    check(S140_6X <= set(sd_req),
          "SoftDevice list " + ",".join(f"{x:#x}" for x in sd_req))
    check(init.get(9, 0) == 0, "not a debug packet")
    check(init.get(7) == len(image), f"app_size {init.get(7)} matches .bin")
    check(h.get(1) == 3 and h.get(2) == hashlib.sha256(image).digest()[::-1],
          "SHA-256 of .bin matches")

    sig = sc[3]
    vk = ecdsa.VerifyingKey.from_string(
        BOOTLOADER_PK[31::-1] + BOOTLOADER_PK[63:31:-1], curve=ecdsa.NIST256p)
    try:
        ok = vk.verify(sig[31::-1] + sig[63:31:-1], init_raw,
                       hashfunc=hashlib.sha256, sigdecode=sigdecode_string)
    except ecdsa.BadSignatureError:
        ok = False
    check(ok, "signature verifies with the bootloader's public key")

    sp, reset = struct.unpack_from("<II", image, 0)
    check(RAM_START < sp <= RAM_END, f"initial stack pointer {sp:#010x} in RAM")
    check(reset & 1 and APP_START <= (reset & ~1) < APP_START + len(image),
          f"reset vector {reset:#010x} is Thumb code inside the image")
    check(APP_START + len(image) <= APP_END,
          f"image ends at {APP_START + len(image):#x}, below {APP_END:#x}")

    if problems:
        sys.exit(f"{len(problems)} problem(s): do not flash this zip")
    print("all checks passed")


if __name__ == "__main__":
    main()
