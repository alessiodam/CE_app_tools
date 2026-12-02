#include <string.h>

#include "appinst.h"

#define HEADER_MAGIC_0 0x81
#define HEADER_MAGIC_1 0x0F
#define MASTER_SIZE 2
#define SIZE_EXTRA 266u
#define METADATA 0x100
#define NAME (METADATA + 3)
#define CODE_OFFSET (METADATA + 0x12)
#define RELOC_TABLE (METADATA + 0x2A)
#define RELOC_ENTRY 6
#define LONG_OFFSET 128u
#define GAMMA_LIMIT 16

typedef struct {
  const uint8_t *in;
  const uint8_t *end;
  uint8_t mask;
  uint8_t bits;
  bool broken;
} reader_t;

static uint32_t u24(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16; }

static void put24(uint8_t *p, uint32_t value)
{
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
  p[2] = (uint8_t)(value >> 16);
}

bool appinst_find(const uint8_t *program, size_t size, appinst_packed_t *packed)
{
  static const uint8_t magic[APPINST_MAGIC_SIZE] = {'A', 'P', 'P', 'I', 'N', 'S', 'T', APPINST_FORMAT};
  for (size_t i = 0; i + APPINST_HEADER_SIZE <= size; i++) {
    if (program[i] != magic[0] || memcmp(program + i, magic, APPINST_MAGIC_SIZE)) continue;
    size_t length = u24(program + i + APPINST_MAGIC_SIZE);
    if (!length || length > size - i - APPINST_HEADER_SIZE) return false;
    packed->data = program + i + APPINST_HEADER_SIZE;
    packed->size = length;
    return true;
  }
  return false;
}

static uint8_t next_byte(reader_t *r)
{
  if (r->in == r->end) {
    r->broken = true;
    return 0;
  }
  return *r->in++;
}

static uint8_t next_bit(reader_t *r)
{
  if (!r->mask) {
    r->mask = 0x80;
    r->bits = next_byte(r);
  }
  uint8_t bit = (r->bits & r->mask) != 0;
  r->mask >>= 1;
  return bit;
}

size_t appinst_unpack(const appinst_packed_t *packed, uint8_t *out, size_t capacity)
{
  reader_t r = {packed->data, packed->data + packed->size, 0, 0, false};
  size_t n = 0;
  if (!capacity) return 0;
  out[n++] = next_byte(&r);
  while (!r.broken) {
    if (!next_bit(&r)) {
      if (n == capacity) return 0;
      out[n++] = next_byte(&r);
      continue;
    }
    uint8_t zeros = 0;
    while (!r.broken && !next_bit(&r))
      if (++zeros == GAMMA_LIMIT) return r.broken ? 0 : n;
    size_t length = 1;
    while (zeros--) length = length << 1 | next_bit(&r);
    length++;
    size_t offset = next_byte(&r);
    if (offset >= LONG_OFFSET) {
      uint8_t high = 0;
      for (uint8_t i = 0; i < 4; i++) high = (uint8_t)(high << 1 | next_bit(&r));
      offset = ((offset & (LONG_OFFSET - 1)) | (size_t)high << 7) + LONG_OFFSET;
    }
    offset++;
    if (r.broken || offset > n || length > capacity - n) return 0;
    for (; length; length--, n++) out[n] = out[n - offset];
  }
  return 0;
}

size_t appinst_image_size(const uint8_t *image, size_t unpacked)
{
  if (unpacked < RELOC_TABLE || image[0] != HEADER_MAGIC_0 || image[1] != HEADER_MAGIC_1 || image[MASTER_SIZE])
    return 0;
  size_t size = u24(image + MASTER_SIZE + 1);
  size = ((size & 0xFF) << 16 | (size & 0xFF00) | size >> 16) + SIZE_EXTRA;
  return size == unpacked && size + APPINST_TRAILER <= APPINST_BUFFER_SIZE ? size : 0;
}

void appinst_name(const uint8_t *image, char name[APPINST_NAME_SIZE + 1])
{
  memcpy(name, image + NAME, APPINST_NAME_SIZE);
  name[APPINST_NAME_SIZE] = 0;
}

bool appinst_relocate(uint8_t *image, size_t size, uint32_t at)
{
  size_t code = METADATA + u24(image + CODE_OFFSET);
  if (code > size || (code - RELOC_TABLE) % RELOC_ENTRY) return false;
  for (size_t entry = RELOC_TABLE; entry < code; entry += RELOC_ENTRY) {
    size_t hole = code + u24(image + entry);
    if (hole < code || hole + 3 > size) return false;
    put24(image + hole, u24(image + entry + 3) + at + code);
  }
  return true;
}
