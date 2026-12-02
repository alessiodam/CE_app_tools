import re
import sys

DATA_SIZE_OFFSET = 0x4A
APP_OFFSET = 0x4E
HEADER_MAGIC = b"\x81\x0F"
MASTER_SIZE_OFFSET = 2
EXTENDED_SIZE_OFFSET = 0xFC
METADATA = 0x100
INIT_OFFSET = METADATA + 0x15
INIT_SIZE = METADATA + 0x18
DESCRIPTION_OFFSET = METADATA + 0x24
NO_DESCRIPTION = 3
SIGNATURE_SIZE = 4 + 0x100
MAX_SIZE = 76800 - 3


def u24(data, at):
    return int.from_bytes(data[at:at + 3], "little")


def add_be32(data, at, delta):
    data[at:at + 4] = (int.from_bytes(data[at:at + 4], "big") + delta).to_bytes(4, "big")


def data_length(map_path):
    with open(map_path) as file:
        found = re.search(r"^\s*0x([0-9a-f]+)\s+___data_len = ", file.read(), re.M)
    if not found:
        sys.exit(f"{map_path} has no ___data_len")
    return int(found.group(1), 16)


def main():
    if len(sys.argv) != 4:
        sys.exit("usage: pack.py APP.8ek APP.map OUT.bin")
    with open(sys.argv[1], "rb") as file:
        ek = file.read()
    size = int.from_bytes(ek[DATA_SIZE_OFFSET:APP_OFFSET], "little")
    app = bytearray(ek[APP_OFFSET:APP_OFFSET + size])
    if len(app) != size or size < DESCRIPTION_OFFSET + 3 or app[:2] != HEADER_MAGIC:
        sys.exit(f"{sys.argv[1]} is not an 8ek application")
    description = u24(app, DESCRIPTION_OFFSET)
    end = METADATA + description if description != NO_DESCRIPTION else len(app) - SIGNATURE_SIZE
    data = data_length(sys.argv[2])
    start = METADATA + u24(app, INIT_OFFSET) + data
    if not METADATA < start <= end <= len(app) or data > u24(app, INIT_SIZE) or any(app[start:end]):
        sys.exit(f"{sys.argv[1]} has an unexpected layout")
    removed = end - start
    del app[start:end]
    app[INIT_SIZE:INIT_SIZE + 3] = data.to_bytes(3, "little")
    add_be32(app, MASTER_SIZE_OFFSET, -removed)
    add_be32(app, EXTENDED_SIZE_OFFSET, -removed)
    if description != NO_DESCRIPTION:
        app[DESCRIPTION_OFFSET:DESCRIPTION_OFFSET + 3] = (description - removed).to_bytes(3, "little")
    if len(app) > MAX_SIZE:
        sys.exit(f"{sys.argv[1]} is {len(app)} bytes as an app, and the installer can hold at most {MAX_SIZE}")
    with open(sys.argv[3], "wb") as file:
        file.write(app)


main()
