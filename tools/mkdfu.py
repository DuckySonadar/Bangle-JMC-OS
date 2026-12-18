#!/usr/bin/env python3
"""Package a JMC OS build as a signed DFU zip for the Bangle.js 2 bootloader.

The Bangle.js 2 ships with Espruino's bootloader, which is Nordic's nRF5 SDK 15
"secure DFU" bootloader with Espruino's public signing key baked in. It accepts
the same zip that `nrfutil pkg generate` writes:

    manifest.json   names the two files below
    <name>.bin      the application image, from its first byte to its last
    <name>.dat      the "init packet": a protobuf that describes the image
                    (size, SHA-256, hardware and SoftDevice it needs), signed
                    with ECDSA P-256

This script writes that zip without nrfutil, whose 5.x Python package is
Python 2 code. The encoding mirrors nrfutil 5.2.0 (nordicsemi/dfu/package.py,
init_packet_pb.py, signing.py, nrfhex.py, dfu-cc.proto). It was checked against
nrfutil itself once: the .bin is byte-identical, the init packet decodes to the
same fields, and both signatures verify. tools/check_dfu.py re-checks any zip
against the public key in Espruino's bootloader.

Where it differs from nrfutil, none of it changes what the bootloader accepts:
  * the SoftDevice IDs are written in the order given; nrfutil passes them
    through a Python set(), so its order depends on the Python version, and the
    bootloader only checks membership;
  * the signature uses RFC 6979 deterministic nonces and zip entries carry a
    fixed timestamp, so the same build always gives the same zip;
  * it needs only the standard library, intelhex and ecdsa.

Usage:
    tools/mkdfu.py build/zephyr/zephyr.hex -o jmc-os.zip
"""

import argparse
import hashlib
import io
import json
import os
import sys
import zipfile

from intelhex import IntelHex
import ecdsa
from ecdsa.util import sigencode_string

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_KEY = os.path.join(HERE, "keys", "espruino_dfu_private_key.pem")

# The values Espruino's own Bangle.js 2 build passes to nrfutil
# (boards/BANGLEJS2.py, DFU_SETTINGS):
#   --application-version 0xff --hw-version 52 --sd-req 0xa9,0xae,0xb6
# 0xA9, 0xAE and 0xB6 are the firmware IDs of S140 6.0.0, 6.1.0 and 6.1.1,
# the SoftDevices a Bangle.js 2 can carry.
FW_VERSION = 0xFF
HW_VERSION = 52
SD_REQ = (0xA9, 0xAE, 0xB6)

# Where the application must sit: after the MBR and SoftDevice, and before the
# storage pages and the bootloader. Matches the board's devicetree partitions.
APP_START = 0x26000
APP_END = 0xF4000

# dfu-cc.proto enums
OP_INIT = 1
FW_APPLICATION = 0
HASH_SHA256 = 3
VALIDATE_GENERATED_CRC = 1
SIG_ECDSA_P256_SHA256 = 0

# Protobuf wire types
VARINT, LEN = 0, 2

# A fixed timestamp for zip entries, so builds are reproducible.
ZIP_DATE = (2026, 1, 1, 0, 0, 0)


def varint(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        if n:
            out.append(b | 0x80)
        else:
            out.append(b)
            return bytes(out)


def key(field, wire):
    return varint((field << 3) | wire)


def f_varint(field, n):
    return key(field, VARINT) + varint(n)


def f_bytes(field, data):
    return key(field, LEN) + varint(len(data)) + data


def init_command(app_size, sha256_le):
    """Encode dfu.InitCommand exactly as nrfutil 5.2.0 does.

    nrfutil sets every field below explicitly, so proto2 writes even the ones
    that are zero or false. Fields are written in field-number order.
    """
    hash_msg = f_varint(1, HASH_SHA256) + f_bytes(2, sha256_le)
    boot_validation = f_varint(1, VALIDATE_GENERATED_CRC) + f_bytes(2, b"")
    sd_req = b"".join(varint(v) for v in SD_REQ)
    return b"".join([
        f_varint(1, FW_VERSION),
        f_varint(2, HW_VERSION),
        f_bytes(3, sd_req),              # packed repeated uint32
        f_varint(4, FW_APPLICATION),
        f_varint(5, 0),                  # sd_size
        f_varint(6, 0),                  # bl_size
        f_varint(7, app_size),
        f_bytes(8, hash_msg),
        f_varint(9, 0),                  # is_debug = false
        f_bytes(10, boot_validation),
    ])


def sign(init_cmd, pem):
    """ECDSA P-256 over SHA-256 of the init command, as nrfutil signs it.

    nrfutil returns r and s each byte-reversed (little-endian), which is the
    order the bootloader's crypto backend expects.
    """
    sk = ecdsa.SigningKey.from_pem(pem)
    if sk.curve != ecdsa.NIST256p:
        sys.exit("signing key is not a P-256 key")
    sig = sk.sign_deterministic(init_cmd, hashfunc=hashlib.sha256,
                                sigencode=sigencode_string)
    return sig[31::-1] + sig[63:31:-1]


def packet(init_cmd, signature):
    command = f_varint(1, OP_INIT) + f_bytes(2, init_cmd)
    signed = (f_bytes(1, command)
              + f_varint(2, SIG_ECDSA_P256_SHA256)
              + f_bytes(3, signature))
    return f_bytes(2, signed)


def load_image(hex_path):
    ih = IntelHex(hex_path)
    segments = ih.segments()
    lo, hi = ih.minaddr(), ih.maxaddr() + 1
    if lo != APP_START:
        sys.exit(f"image starts at {lo:#x}, expected {APP_START:#x}: "
                 "was it built for the bangle_js2 board?")
    # nrfutil rounds the image up to a whole 32-bit word, padding with 0xFF
    # (nordicsemi/dfu/nrfhex.py, nRFHex.size); so do we.
    hi = (hi + 3) & ~3
    if hi > APP_END:
        sys.exit(f"image ends at {hi:#x}, past the end of the app area "
                 f"({APP_END:#x})")
    ih.padding = 0xFF
    return ih.tobinstr(start=lo, end=hi - 1), segments


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("hex", help="zephyr.hex from the build")
    ap.add_argument("-o", "--output", default="jmc-os.zip")
    ap.add_argument("-k", "--key", default=DEFAULT_KEY,
                    help="PEM signing key (default: Espruino's public key)")
    ap.add_argument("-n", "--name", default="jmc-os",
                    help="base name of the .bin/.dat inside the zip")
    args = ap.parse_args()

    image, segments = load_image(args.hex)
    sha256_le = hashlib.sha256(image).digest()[::-1]
    init_cmd = init_command(len(image), sha256_le)
    with open(args.key, "rb") as f:
        signature = sign(init_cmd, f.read())
    dat = packet(init_cmd, signature)

    bin_name, dat_name = args.name + ".bin", args.name + ".dat"
    manifest = {"manifest": {"application": {"bin_file": bin_name,
                                             "dat_file": dat_name}}}

    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in ((bin_name, image), (dat_name, dat),
                           ("manifest.json",
                            json.dumps(manifest, indent=4).encode())):
            info = zipfile.ZipInfo(name, ZIP_DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)
    with open(args.output, "wb") as f:
        f.write(buf.getvalue())

    used = APP_END - APP_START
    print(f"{args.output}: app {len(image)} bytes "
          f"({100 * len(image) / used:.1f}% of {used // 1024} KB), "
          f"{APP_START:#x}..{APP_START + len(image):#x}, "
          f"{len(segments)} segment(s), init packet {len(dat)} bytes")
    print(f"sha256 {hashlib.sha256(image).hexdigest()}")


if __name__ == "__main__":
    main()
