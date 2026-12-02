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
#define SIZE_AT 8
#define CHUNK_AT 11
#define PARTS_AT 14
#define PREFIX_AT 15
#define INLINE_AT 23
#define MAX_PARTS 99
#define DECIMAL 10
#define MAGIC_HEAD "APP"
#define MAGIC_HEAD_SIZE 3
#define MAGIC_TAIL "INST"
#define MAGIC_TAIL_SIZE 4

static const uint8_t part_magic[APPINST_PART_HEADER - 1] = {'A', 'P', 'P', 'P', 'A', 'R', 'T'};

typedef struct {
  appinst_reader_t *r;
  size_t remaining;
  uint8_t mask;
  uint8_t bits;
  bool broken;
} bits_t;

static uint32_t u24(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16; }

static bool magic_at(const uint8_t *p)
{
  return !memcmp(p, MAGIC_HEAD, MAGIC_HEAD_SIZE) && !memcmp(p + MAGIC_HEAD_SIZE, MAGIC_TAIL, MAGIC_TAIL_SIZE) &&
         p[APPINST_MAGIC_SIZE - 1] == APPINST_FORMAT;
}

bool appinst_find(const uint8_t *program, size_t size, const uint8_t **payload, size_t *length)
{
  for (size_t i = 0; i + APPINST_HEADER_SIZE <= size; i++) {
    if (!magic_at(program + i)) continue;
    size_t total = APPINST_HEADER_SIZE + u24(program + i + INLINE_AT);
    if (total > size - i) continue;
    *payload = program + i;
    *length = total;
    return true;
  }
  return false;
}

bool appinst_open(appinst_reader_t *r, const uint8_t *payload, size_t length, appinst_part_t part)
{
  memset(r, 0, sizeof(*r));
  if (length < APPINST_HEADER_SIZE || !magic_at(payload)) return false;
  r->image_size = u24(payload + SIZE_AT);
  r->chunk_size = u24(payload + CHUNK_AT);
  r->parts = payload[PARTS_AT];
  memcpy(r->prefix, payload + PREFIX_AT, APPINST_PREFIX_SIZE);
  r->in = payload + APPINST_HEADER_SIZE;
  r->left = u24(payload + INLINE_AT);
  r->part = part;
  return r->left <= length - APPINST_HEADER_SIZE && r->image_size >= RELOC_TABLE && r->chunk_size >= RELOC_TABLE &&
         r->chunk_size <= APPINST_BUFFER_SIZE && r->parts <= MAX_PARTS && (!r->parts || (r->prefix[0] && part));
}

static bool open_part(appinst_reader_t *r)
{
  char name[APPINST_PREFIX_SIZE + 3];
  size_t n = strlen(r->prefix), size = 0;
  if (r->next_part == r->parts || n > APPINST_PREFIX_SIZE - 2) return false;
  memcpy(name, r->prefix, n);
  if (r->next_part >= DECIMAL) name[n++] = (char)('0' + r->next_part / DECIMAL);
  name[n++] = (char)('0' + r->next_part % DECIMAL);
  name[n] = 0;
  const uint8_t *body = r->part(name, &size);
  if (!body) {
    r->missing = true;
    return false;
  }
  if (size < APPINST_PART_HEADER || memcmp(body, part_magic, sizeof(part_magic)) ||
      body[APPINST_PART_HEADER - 1] != r->next_part)
    return false;
  r->in = body + APPINST_PART_HEADER;
  r->left = size - APPINST_PART_HEADER;
  r->next_part++;
  return true;
}

static bool stream_byte(appinst_reader_t *r, uint8_t *out)
{
  while (!r->left)
    if (!open_part(r)) return false;
  *out = *r->in++;
  r->left--;
  return true;
}

static uint8_t next_byte(bits_t *b)
{
  uint8_t byte = 0;
  if (!b->remaining || !stream_byte(b->r, &byte)) b->broken = true;
  else b->remaining--;
  return byte;
}

static uint8_t next_bit(bits_t *b)
{
  if (!b->mask) {
    b->mask = 0x80;
    b->bits = next_byte(b);
  }
  uint8_t bit = (b->bits & b->mask) != 0;
  b->mask >>= 1;
  return bit;
}

static size_t unpack(bits_t *b, uint8_t *out, size_t capacity)
{
  size_t n = 0;
  if (!capacity) return 0;
  out[n++] = next_byte(b);
  while (!b->broken) {
    if (!next_bit(b)) {
      if (n == capacity) return 0;
      out[n++] = next_byte(b);
      continue;
    }
    uint8_t zeros = 0;
    while (!b->broken && !next_bit(b))
      if (++zeros == GAMMA_LIMIT) return b->broken ? 0 : n;
    size_t length = 1;
    while (zeros--) length = length << 1 | next_bit(b);
    length++;
    size_t offset = next_byte(b);
    if (offset >= LONG_OFFSET) {
      uint8_t high = 0;
      for (uint8_t i = 0; i < 4; i++) high = (uint8_t)(high << 1 | next_bit(b));
      offset = ((offset & (LONG_OFFSET - 1)) | (size_t)high << 7) + LONG_OFFSET;
    }
    offset++;
    if (b->broken || offset > n || length > capacity - n) return 0;
    for (; length; length--, n++) out[n] = out[n - offset];
  }
  return 0;
}

size_t appinst_unpack(const uint8_t *packed, size_t packed_size, uint8_t *out, size_t capacity)
{
  appinst_reader_t r = {.in = packed, .left = packed_size};
  bits_t b = {&r, packed_size, 0, 0, false};
  return unpack(&b, out, capacity);
}

static bool first_chunk_ok(appinst_reader_t *r, const uint8_t *chunk)
{
  if (chunk[0] != HEADER_MAGIC_0 || chunk[1] != HEADER_MAGIC_1 || chunk[MASTER_SIZE]) return false;
  uint32_t master =
      (uint32_t)chunk[MASTER_SIZE + 1] << 16 | (uint32_t)chunk[MASTER_SIZE + 2] << 8 | chunk[MASTER_SIZE + 3];
  r->code = METADATA + u24(chunk + CODE_OFFSET);
  return master + SIZE_EXTRA == r->image_size && r->code >= RELOC_TABLE && r->code <= r->image_size &&
         !((r->code - RELOC_TABLE) % RELOC_ENTRY);
}

size_t appinst_next(appinst_reader_t *r, uint8_t *out)
{
  uint8_t length[3];
  if (r->offset == r->image_size) return 0;
  for (uint8_t i = 0; i < sizeof(length); i++)
    if (!stream_byte(r, &length[i])) return 0;
  size_t want = r->image_size - r->offset < r->chunk_size ? r->image_size - r->offset : r->chunk_size;
  bits_t b = {r, u24(length), 0, 0, false};
  if (unpack(&b, out, want) != want) return 0;
  for (uint8_t skipped; b.remaining; b.remaining--)
    if (!stream_byte(r, &skipped)) return 0;
  if (!r->offset && !first_chunk_ok(r, out)) return 0;
  r->offset += want;
  return want;
}

bool appinst_done(const appinst_reader_t *r)
{ return r->offset == r->image_size && !r->left && r->next_part == r->parts; }

void appinst_name(const uint8_t *first_chunk, char name[APPINST_NAME_SIZE + 1])
{
  memcpy(name, first_chunk + NAME, APPINST_NAME_SIZE);
  name[APPINST_NAME_SIZE] = 0;
}

static uint8_t image_byte(const uint8_t *chunk, size_t offset, const uint8_t *before, size_t at)
{ return at >= offset ? chunk[at - offset] : before[at]; }

bool appinst_relocate(uint8_t *chunk, size_t offset, size_t length, const uint8_t *before, const appinst_reader_t *r,
                      uint32_t base)
{
  size_t code = r->code, end = offset + length;
  if (code >= end) return true;
  for (size_t entry = RELOC_TABLE; entry < code; entry += RELOC_ENTRY) {
    uint8_t raw[RELOC_ENTRY];
    for (uint8_t i = 0; i < RELOC_ENTRY; i++) raw[i] = image_byte(chunk, offset, before, entry + i);
    size_t hole = code + u24(raw);
    if (hole < code || hole + 3 > r->image_size) return false;
    uint32_t value = u24(raw + 3) + base + code;
    for (uint8_t i = 0; i < 3; i++)
      if (hole + i >= offset && hole + i < end) chunk[hole + i - offset] = (uint8_t)(value >> (8 * i));
  }
  return true;
}
