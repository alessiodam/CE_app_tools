import os
import re
import subprocess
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
MAGIC = b"APPINST\x01"
PART_MAGIC = b"APPPART"
CHUNK_SIZE = 0x8000
PART_MAX = 65000
MAX_PARTS = 99
MAX_PREFIX = 6


def u24(value):
    return value.to_bytes(3, "little")


def read_u24(data, at):
    return int.from_bytes(data[at:at + 3], "little")


def add_be32(data, at, delta):
    data[at:at + 4] = (int.from_bytes(data[at:at + 4], "big") + delta).to_bytes(4, "big")


def data_length(map_path):
    with open(map_path) as file:
        found = re.search(r"^\s*0x([0-9a-f]+)\s+___data_len = ", file.read(), re.M)
    if not found:
        sys.exit(f"{map_path} has no ___data_len")
    return int(found.group(1), 16)


def app_image(ek_path, map_path):
    with open(ek_path, "rb") as file:
        ek = file.read()
    size = int.from_bytes(ek[DATA_SIZE_OFFSET:APP_OFFSET], "little")
    app = bytearray(ek[APP_OFFSET:APP_OFFSET + size])
    if len(app) != size or size < DESCRIPTION_OFFSET + 3 or app[:2] != HEADER_MAGIC:
        sys.exit(f"{ek_path} is not an 8ek application")
    description = read_u24(app, DESCRIPTION_OFFSET)
    end = METADATA + description if description != NO_DESCRIPTION else len(app) - SIGNATURE_SIZE
    data = data_length(map_path)
    start = METADATA + read_u24(app, INIT_OFFSET) + data if read_u24(app, INIT_SIZE) else end
    if not METADATA < start <= end <= len(app) or data > read_u24(app, INIT_SIZE) or any(app[start:end]):
        sys.exit(f"{ek_path} has an unexpected layout")
    removed = end - start
    del app[start:end]
    app[INIT_SIZE:INIT_SIZE + 3] = u24(data)
    add_be32(app, MASTER_SIZE_OFFSET, -removed)
    add_be32(app, EXTENDED_SIZE_OFFSET, -removed)
    if description != NO_DESCRIPTION:
        app[DESCRIPTION_OFFSET:DESCRIPTION_OFFSET + 3] = u24(description - removed)
    return bytes(app)


def compress(convbin, out_dir, index, chunk):
    raw = os.path.join(out_dir, f"chunk{index}.bin")
    packed = raw + ".zx7"
    with open(raw, "wb") as file:
        file.write(chunk)
    subprocess.run([convbin, "-l", "1", "-j", "bin", "-i", raw, "-k", "bin", "-c", "zx7", "-o", packed], check=True)
    with open(packed, "rb") as file:
        data = file.read()
    return u24(len(data)) + data


def main():
    if len(sys.argv) != 8:
        sys.exit("usage: pack.py APP.8ek APP.map OUT_DIR PARTS INLINE_MAX CONVBIN PARTS_DIR")
    ek_path, map_path, out_dir, prefix, inline_max, convbin, parts_dir = sys.argv[1:]
    if not 1 <= len(prefix) <= MAX_PREFIX or not prefix.isalnum() or not prefix[0].isalpha() or prefix != prefix.upper():
        sys.exit(f"the part name {prefix} must be 1 to {MAX_PREFIX} upper case letters and digits, starting with a letter")
    image = app_image(ek_path, map_path)
    chunks = [compress(convbin, out_dir, i // CHUNK_SIZE, image[i:i + CHUNK_SIZE]) for i in range(0, len(image), CHUNK_SIZE)]
    inline = b""
    while chunks and len(MAGIC) + 18 + len(inline) + len(chunks[0]) <= int(inline_max):
        inline += chunks.pop(0)
    parts = []
    for chunk in chunks:
        if not parts or len(parts[-1]) + len(chunk) > PART_MAX:
            parts.append(PART_MAGIC + bytes([len(parts)]))
        parts[-1] += chunk
    if len(parts) > MAX_PARTS:
        sys.exit(f"{ek_path} needs {len(parts)} parts, at most {MAX_PARTS} are allowed")
    name = prefix.encode() if parts else b""
    header = MAGIC + u24(len(image)) + u24(CHUNK_SIZE) + bytes([len(parts)]) + name.ljust(8, b"\0") + u24(len(inline))
    with open(os.path.join(out_dir, "payload.bin"), "wb") as file:
        file.write(header + inline)
    os.makedirs(parts_dir, exist_ok=True)
    for old in os.listdir(parts_dir):
        os.remove(os.path.join(parts_dir, old))
    for index, part in enumerate(parts):
        raw = os.path.join(out_dir, f"part{index}.bin")
        with open(raw, "wb") as file:
            file.write(part)
        target = os.path.join(parts_dir, f"{prefix}{index}.8xv")
        subprocess.run([convbin, "-l", "1", "-r", "-j", "bin", "-i", raw, "-k", "8xv", "-n", f"{prefix}{index}", "-o", target], check=True)


main()
