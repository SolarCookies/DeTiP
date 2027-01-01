"""Unpacks a recording's pack of saves (saves.pack, replaced_saves.pack) into a folder.

Going on from a checkpoint keeps every save there was as replaced_saves.pack in the checkpoint's folder
(docs/native_replay.md). To have them back, unpack that file into a new folder and copy what it holds over the saves
folder while the game is not running:

    python scripts/unpack_saves.py <pack> <new folder>
"""

import argparse
import struct
import zlib
from pathlib import Path

MAGIC_BYTES = 8
SIZE_BYTES = 4


class Reader:
    """A pack's bytes, read in order as replay_stream.h writes them."""

    def __init__(self, data: bytes) -> None:
        self.data = data
        self.at = 0

    def number(self) -> int:
        value = shift = 0
        while True:
            byte = self.data[self.at]
            self.at += 1
            value |= (byte & 0x7F) << shift
            shift += 7
            if byte < 0x80:
                return value

    def raw(self, size: int) -> bytes:
        data = self.data[self.at : self.at + size]
        if len(data) != size:
            raise SystemExit("The pack ends early; it is damaged.")
        self.at += size
        return data


def unpack(pack: Path, folder: Path) -> int:
    packed = pack.read_bytes()
    size = struct.unpack_from("<I", packed, MAGIC_BYTES)[0]
    data = zlib.decompress(packed[MAGIC_BYTES + SIZE_BYTES :])
    if len(data) != size:
        raise SystemExit("This is not a pack of saves, or it is damaged.")
    reader = Reader(data)
    count = reader.number()
    for _ in range(count):
        path = (folder / reader.raw(reader.number()).decode("utf-8")).resolve()
        if not path.is_relative_to(folder.resolve()):
            raise SystemExit(f"{path} is outside the folder; nothing more is unpacked.")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(reader.raw(reader.number()))
    return count


def main() -> None:
    parser = argparse.ArgumentParser(description="Unpacks a recording's pack of saves into a new folder.")
    parser.add_argument("pack", type=Path)
    parser.add_argument("folder", type=Path)
    options = parser.parse_args()
    if options.folder.exists() and any(options.folder.iterdir()):
        raise SystemExit(f"{options.folder} is not empty; name a new folder.")
    print(f"{unpack(options.pack, options.folder)} files unpacked into {options.folder}")


if __name__ == "__main__":
    main()
