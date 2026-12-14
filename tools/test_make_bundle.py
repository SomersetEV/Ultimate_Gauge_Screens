"""Run with: python -m unittest discover tools   (needs `cryptography`)"""

import struct
import tempfile
import unittest
from pathlib import Path

import make_bundle as mb
from cryptography.hazmat.primitives.asymmetric import ec


def image(name="POWER", version="1.2.3", chip=9, size=5000):
    data = bytearray(bytes(range(256)) * (size // 256 + 1))[:size]
    data[0] = 0xE9
    struct.pack_into("<H", data, 12, chip)
    struct.pack_into("<I", data, 32, 0xABCD5432)
    data[2000:2006] = b"SEVFW:"                   # the bare prefix is in every real image
    marker = f"SEVFW:{name}:{version}".encode() + b"\0"
    data[3000:3000 + len(marker)] = marker
    return bytes(data)


class BundleTest(unittest.TestCase):
    key = ec.generate_private_key(ec.SECP256R1())

    def good(self):
        return mb.build([image("TEMPS", "0.1.65535"), image(), image("SPEEDO", "3.0.0", 18)], self.key)

    def refused(self, bundle, key=None):
        with self.assertRaises(mb.BundleError) as e:
            mb.check(bytes(bundle), (key or self.key).public_key())
        return str(e.exception)

    def test_good_file(self):
        rows = mb.check(self.good(), self.key.public_key())
        self.assertEqual([(t, v) for t, v, _, _ in rows], [(1, (1, 2, 3)), (3, (0, 1, 65535)), (4, (3, 0, 0))])

    def test_every_changed_byte_is_refused(self):
        bundle = self.good()
        step = max(1, len(bundle) // 700)
        for at in list(range(400)) + list(range(400, len(bundle), step)):
            changed = bytearray(bundle)
            changed[at] ^= 1
            self.refused(changed)

    def test_other_key_and_wrong_length(self):
        self.assertIn("signed", self.refused(self.good(), ec.generate_private_key(ec.SECP256R1())))
        self.refused(self.good()[:-1])
        self.refused(self.good() + b"x")
        self.refused(b"")

    def test_bad_images(self):
        for bad in (image(chip=18), image("SPEEDO", chip=9), image(version="256.0.0"), image(version="1.2"),
                    b"\xe9" + bytes(5000), image() + image("SOC"), bytes(10)):
            with self.assertRaises(mb.BundleError):
                mb.build([bad], self.key)
        with self.assertRaises(mb.BundleError):
            mb.build([image(), image(version="9.9.9")], self.key)
        with self.assertRaises(mb.BundleError):
            mb.build([], self.key)

    def test_keygen(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            mb.keygen(folder / "k" / "key.pem", folder / "update_key.h")
            self.assertEqual((folder / "update_key.h").read_text().count("0x"), 64)
            with self.assertRaises(mb.BundleError):       # never overwrites
                mb.keygen(folder / "k" / "key.pem", folder / "update_key.h")
            (folder / ".git").mkdir()
            with self.assertRaises(mb.BundleError):
                mb.keygen(folder / "other.pem", folder / "update_key.h")


if __name__ == "__main__":
    unittest.main()
