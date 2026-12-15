"""Compare both Pretty Writer text exporters with Python's character tables."""

import argparse
import json
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("test_interchange", type=Path)
    args = parser.parse_args()
    report = subprocess.check_output(
        [args.test_interchange.resolve(), "--encoding-report"], timeout=60)
    samples = json.loads(report)
    high = bytes(range(128, 256))
    for fixed in (False, True):
        copies = [sample for sample in samples if sample["fixed"] == fixed]
        encodings = {sample["encoding"] for sample in copies}
        if len(encodings) != 17 or "ISO-8859-2" not in encodings:
            raise AssertionError("Expected the 16 menu choices and one custom encoding")
        for sample in copies:
            name, text = sample["encoding"], sample["text"]
            codec = "mac_roman" if name == "MacRoman" else name
            actual = bytes.fromhex(sample["bytes"])
            if actual != text.encode(codec) or actual.decode(codec) != text:
                raise AssertionError(f"Python and Pretty Writer disagree on {sample!r}")
        mac = {bytes.fromhex(s["bytes"]): s["text"] for s in copies if s["encoding"] == "MacRoman"}
        if mac.get(high) != high.decode("mac_roman") or mac.get(b"A") != "A" or mac.get(b"Caf\x8e") != "Café":
            raise AssertionError("Missing or incorrect MacRoman conversion")
    print("Both text exporters matched Python for all 16 choices, a custom name and all 128 high MacRoman bytes.")


if __name__ == "__main__":
    main()
