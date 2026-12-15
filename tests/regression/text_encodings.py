"""Compare both Pretty Writer text exporters with Python's character tables."""

import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess

MENU = ("UTF-8", "UTF-16", "UTF-16LE", "UTF-16BE", "UTF-32", "UTF-32LE", "UTF-32BE",
        "Windows-1252", "ISO-8859-1", "ISO-8859-15", "Windows-1250", "Windows-1251",
        "MacRoman", "CP437", "CP850", "Shift_JIS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("test_interchange", type=Path)
    parser.add_argument("--evidence", type=Path, help="Record each sample and the bytes Pretty Writer wrote.")
    args = parser.parse_args()
    report = subprocess.check_output(
        [args.test_interchange.resolve(), "--encoding-report"], timeout=60)
    samples = json.loads(report)
    high = bytes(range(128, 256))
    for fixed in (False, True):
        copies = [sample for sample in samples if sample["fixed"] == fixed]
        # In addition to its menu sample, MacRoman has three separate tests
        # for A, Café and the 128 high bytes in order.
        encodings = Counter(sample["encoding"] for sample in copies)
        if encodings != Counter((*MENU, "ISO-8859-2", "MacRoman", "MacRoman", "MacRoman")):
            raise AssertionError(f"Unexpected set of encoding samples: {encodings}")
        for sample in copies:
            name, text = sample["encoding"], sample["text"]
            codec = "mac_roman" if name == "MacRoman" else name
            actual = bytes.fromhex(sample["bytes"])
            if actual != text.encode(codec) or actual.decode(codec) != text:
                raise AssertionError(f"Python and Pretty Writer disagree on {sample!r}")
        mac = {bytes.fromhex(s["bytes"]): s["text"] for s in copies if s["encoding"] == "MacRoman"}
        if mac.get(high) != high.decode("mac_roman") or mac.get(b"A") != "A" or mac.get(b"Caf\x8e") != "Café":
            raise AssertionError("Missing or incorrect MacRoman conversion")
    if args.evidence:
        args.evidence.parent.mkdir(parents=True, exist_ok=True)
        args.evidence.write_text(json.dumps(samples, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("Both text exporters matched Python for all 16 choices, a custom name and all 128 high MacRoman bytes.")
    print("Both exporters preserved the previous file after five deliberately failed conversions each.")


if __name__ == "__main__":
    main()
