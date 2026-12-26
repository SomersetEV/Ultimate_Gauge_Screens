#!/usr/bin/env python3
"""Makes the update file (.sevfw) that the phone app sends to the screens.

    python tools/make_bundle.py keygen            once: make the signing key
    python tools/make_bundle.py make -o NAME.sevfw [firmware.bin ...]
    python tools/make_bundle.py check NAME.sevfw

`make` with no images takes the three gauges' PlatformIO builds, and the
speedo's build if there is one beside this repo. Each image says which screen
it is for and its version, through its "SEVFW:" marker (gu_protocol.h).

Needs the `cryptography` package. PlatformIO's own Python has it:
    ~/.platformio/penv/Scripts/python tools/make_bundle.py ...

File format, all numbers little-endian:
    0   "SEVB", format = 1, number of screens, 2 zero bytes, file size (4)
    12  one 96-byte header per screen (gu_protocol.h)
        ECDSA P-256 signature of everything above, SHA-256, r then s (64)
        the zlib-compressed images, in the same order
Each header holds its image's hashes, so the signature covers the images too.
"""

import argparse
import hashlib
import re
import struct
import sys
import zlib
from pathlib import Path

try:
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature, encode_dss_signature
except ImportError:
    sys.exit("This needs the 'cryptography' package. See the top of this file.")

REPO = Path(__file__).resolve().parent.parent
SPEEDO = REPO.parent / "ESP32P4speedo" / "project"
DEFAULT_KEY = Path.home() / ".sevfw" / "signing_key.pem"
DEFAULT_PUBLIC = SPEEDO / "main" / "update" / "update_key.h"
DEFAULT_IMAGES = [
    REPO / f"Ultimate_Gauge_Board_PIO_{name}" / ".pio/build/esp32-s3-devkitc1-n8r8/firmware.bin"
    for name in ("Power", "SOC", "Temps")
]

TARGETS = {"POWER": 1, "SOC": 2, "TEMPS": 3, "SPEEDO": 4}
NAMES = {number: name for name, number in TARGETS.items()}
CHIPS = {1: 9, 2: 9, 3: 9, 4: 18}             # ESP32-S3, ESP32-P4
SLOT_SIZE = {1: 0x330000, 2: 0x330000, 3: 0x330000, 4: 0x400000}
MARKER = re.compile(rb"SEVFW:(POWER|SOC|TEMPS|SPEEDO):(\d{1,3})\.(\d{1,3})\.(\d{1,5})\0")
HEADER = struct.Struct("<4sBBHIII32s32sBB10x")
PREFIX = struct.Struct("<4sBB2xI")
SIGNATURE_SIZE = 64
assert HEADER.size == 96 and PREFIX.size == 12


class BundleError(Exception):
    pass


def identify(image):
    """The image's target and version, after checking it is a plain app image."""
    if len(image) < 1024 or image[0] != 0xE9 or struct.unpack_from("<I", image, 32)[0] != 0xABCD5432:
        raise BundleError("not an app image (use firmware.bin, not firmware.factory.bin)")
    markers = set(MARKER.findall(image))
    if len(markers) != 1:
        raise BundleError(f"expected one SEVFW marker, found {len(markers)}")
    name, *numbers = markers.pop()
    target = TARGETS[name.decode()]
    major, minor, patch = (int(n) for n in numbers)
    if major > 255 or minor > 255 or patch > 65535:
        raise BundleError("version number too large")
    if struct.unpack_from("<H", image, 12)[0] != CHIPS[target]:
        raise BundleError(f"built for the wrong chip for {name.decode()}")
    if len(image) > SLOT_SIZE[target]:
        raise BundleError(f"too big for its slot: {len(image)} bytes")
    return target, (major, minor, patch)


def build(images, key):
    headers, payloads = {}, {}
    for image in images:
        target, (major, minor, patch) = identify(image)
        if target in headers:
            raise BundleError(f"two images for {NAMES[target]}")
        packed = zlib.compress(image, 9)
        headers[target] = HEADER.pack(b"GUIM", target, 1, patch, 0, len(image), len(packed),
                                      hashlib.sha256(image).digest(), hashlib.sha256(packed).digest(),
                                      major, minor)
        payloads[target] = packed
    if not headers:
        raise BundleError("no images")
    order = sorted(headers)
    size = PREFIX.size + HEADER.size * len(order) + SIGNATURE_SIZE + sum(len(p) for p in payloads.values())
    signed = PREFIX.pack(b"SEVB", 1, len(order), size) + b"".join(headers[t] for t in order)
    r, s = decode_dss_signature(key.sign(signed, ec.ECDSA(hashes.SHA256())))
    return signed + r.to_bytes(32, "big") + s.to_bytes(32, "big") + b"".join(payloads[t] for t in order)


def check(bundle, public_key):
    """Raises BundleError unless the speedo and gauges would accept the file.
    Returns [(target, version, size, packed size)]."""
    if len(bundle) < PREFIX.size:
        raise BundleError("too short")
    magic, version, count, size = PREFIX.unpack_from(bundle)
    if magic != b"SEVB" or version != 1:
        raise BundleError("not an update file")
    end = PREFIX.size + HEADER.size * count
    if not 1 <= count <= len(TARGETS) or size != len(bundle) or len(bundle) < end + SIGNATURE_SIZE:
        raise BundleError("damaged: wrong size")
    signature = bundle[end:end + SIGNATURE_SIZE]
    der = encode_dss_signature(int.from_bytes(signature[:32], "big"), int.from_bytes(signature[32:], "big"))
    try:
        public_key.verify(der, bundle[:end], ec.ECDSA(hashes.SHA256()))
    except InvalidSignature:
        raise BundleError("not signed with this key") from None

    result, at = [], end + SIGNATURE_SIZE
    for i in range(count):
        magic, target, _, patch, _, raw_size, packed_size, raw_hash, packed_hash, major, minor = \
            HEADER.unpack_from(bundle, PREFIX.size + HEADER.size * i)
        packed = bundle[at:at + packed_size]
        at += packed_size
        if hashlib.sha256(packed).digest() != packed_hash:
            raise BundleError(f"damaged: {NAMES.get(target, target)}")
        image = zlib.decompress(packed)
        if len(image) != raw_size or hashlib.sha256(image).digest() != raw_hash:
            raise BundleError(f"damaged: {NAMES.get(target, target)}")
        if magic != b"GUIM" or identify(image) != (target, (major, minor, patch)):
            raise BundleError("an image doesn't match its header")
        result.append((target, (major, minor, patch), raw_size, packed_size))
    if at != len(bundle):
        raise BundleError("damaged: extra data")
    return result


def load_key(path):
    if not path.exists():
        raise BundleError(f"no signing key at {path}. Run: make_bundle.py keygen")
    return serialization.load_pem_private_key(path.read_bytes(), password=None)


def public_header(public_key):
    numbers = public_key.public_numbers()
    raw = numbers.x.to_bytes(32, "big") + numbers.y.to_bytes(32, "big")
    rows = "\n".join("    " + " ".join(f"0x{b:02x}," for b in raw[i:i + 8]) for i in range(0, 64, 8))
    return ("// Public half of the update signing key (x then y), written by the gauge\n"
            "// repo's tools/make_bundle.py. Safe to commit. The private half is not.\n"
            "#pragma once\n\n#include <stdint.h>\n\n"
            f"static const uint8_t UPDATE_PUBLIC_KEY[64] = {{\n{rows}\n}};\n")


def keygen(path, header):
    if path.exists():
        raise BundleError(f"{path} already exists. The screens only accept the key they were built with.")
    if any((parent / ".git").exists() for parent in path.resolve().parents):
        raise BundleError(f"{path} is inside a git repo. Keep the private key out of them.")
    if not header.parent.is_dir():
        raise BundleError(f"no folder {header.parent}. Give the speedo's update_key.h with --public")
    key = ec.generate_private_key(ec.SECP256R1())
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "xb") as f:
        f.write(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                  serialization.NoEncryption()))
    path.chmod(0o600)
    header.write_text(public_header(key.public_key()), encoding="utf-8", newline="\n")
    print(f"Private key: {path}\n  Back it up somewhere safe and don't share it. Without it, the speedo\n"
          f"  needs a USB cable to accept a new key.\nPublic key:  {header}\n  Rebuild and flash the speedo.")


def show(rows):
    for target, version, raw, packed in rows:
        print(f"  {NAMES[target]:<7}{'.'.join(map(str, version)):<10}{raw:>9} bytes, {packed} compressed")


def main(argv=None):
    parser = argparse.ArgumentParser(description="Makes the update file for the vehicle screens.")
    parser.add_argument("--key", type=Path, default=DEFAULT_KEY, help="private key (default: %(default)s)")
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("keygen", help="make the signing key, once")
    p.add_argument("--public", type=Path, default=DEFAULT_PUBLIC, help="header to write for the speedo")
    p = commands.add_parser("make", help="make an update file")
    p.add_argument("-o", "--output", type=Path, required=True)
    p.add_argument("images", nargs="*", type=Path)
    p = commands.add_parser("check", help="check an update file")
    p.add_argument("file", type=Path)
    args = parser.parse_args(argv)
    try:
        if args.command == "keygen":
            keygen(args.key, args.public)
            return
        key = load_key(args.key)
        if args.command == "make":
            images = args.images
            if not images:
                images = DEFAULT_IMAGES + [p for p in sorted((SPEEDO / "build").glob("*.bin"))
                                           if MARKER.search(p.read_bytes())]
            contents = []
            for path in images:
                contents.append(path.read_bytes())
                try:
                    identify(contents[-1])
                except BundleError as e:
                    raise BundleError(f"{path}: {e}") from None
            bundle = build(contents, key)
            rows = check(bundle, key.public_key())
            args.output.write_bytes(bundle)
            print(f"{args.output}, {len(bundle)} bytes")
        else:
            rows = check(args.file.read_bytes(), key.public_key())
            print(f"{args.file} is good")
        show(rows)
    except (BundleError, OSError) as e:
        sys.exit(f"error: {e}")


if __name__ == "__main__":
    main()
