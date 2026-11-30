"""Exercise story cues using the player's own ROM, its event data and 65816 handlers."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from ct_decompress import decompress

# Signatures also identify the instruction after the cue, distinguishing the
# first encounter from alternate events that play the same song in that room.
CASES = [
    (0x0e2, 0x37, "65 80 48 ad 01", 3, 1),
    (0x111, 0x6c, "ea 0b 8b 18 0c", 2, 2),
    (0x0a3, 0x84, "5a 87 66 00 57", 2, 3),
    (0x0ac, 0x89, "ea 28 ad 5a c2", 2, 4),
    (0x127, 0x90, "5a 93 e0 f3 03", 2, 5),
    (0x0f3, 0xab, "5a ae 65 02 ec", 2, 6),
    *((room, 0xc9, "5a cb 87 01 56", 2, 7) for room in (0x1a3, 0x1a4, 0x1a5, 0x1a7)),
]


def main():
    path = os.environ.get("CT_STORY_TEST_ROM") or os.environ.get("CT_ROM")
    if not path:
        print("Set CT_STORY_TEST_ROM to the headerless ROM for this optional test.")
        return 77
    rom = Path(path).read_bytes()
    if hashlib.sha1(rom).hexdigest() not in {
        "de5822f4f2f7a55acb8926d4c0eaa63d5d989312",
        "bb470d42f1a228a18b1d59556dd28c979f61818f",
    }:
        print("Unsupported ROM revision.")
        return 77
    for room, point, pattern, size, film in CASES:
        record = 0x360008 + 14 * room
        event = int.from_bytes(rom[record:record + 2], "little")
        pointer = 0x3cf9f0 + 3 * event
        address = int.from_bytes(rom[pointer:pointer + 3], "little")
        event_data = decompress(rom, address)
        # Skip object/function pointers and search only the script body.
        body = event_data[1 + 32 * event_data[0]:]
        signature = bytes.fromhex(pattern)
        assert body.count(signature) == 1, f"expected one event cue in room {room:03x}"
        offset = body.index(signature)
        opcode = body[offset:offset + size]
        subprocess.run([sys.argv[1], path, f"{room:x}", f"{point:x}",
                        opcode.hex(), f"m{film}_ds.mpg"], check=True)
        print(f"room {room:03x}: original handler produced film {film}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
