#include <stdio.h>
#include <string.h>

#include "appinst.h"

#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) {                                                                                                        \
      printf("%s:%d: %s\n", __FILE__, __LINE__, #x);                                                                   \
      failures++;                                                                                                      \
    }                                                                                                                  \
  } while (0)

#define FILE_MAX 200000
#define IMAGE_MAX 200000
#define CHUNK_MAX 0x8000
#define SIZE_EXTRA 266
#define CODE_OFFSET 0x112
#define RELOC_TABLE 0x12A
#define APP_ADDRESS 0x300000u
#define VAR_DATA 72

static int failures;
static uint8_t one[FILE_MAX], multi[FILE_MAX], part[FILE_MAX];
static size_t one_size, multi_size, part_size;
static bool part_gone;

static size_t load(const char *path, uint8_t *out)
{
  FILE *file = fopen(path, "rb");
  if (!file) return 0;
  size_t n = fread(out, 1, FILE_MAX, file);
  fclose(file);
  return n;
}

static const uint8_t *find_part(const char *name, size_t *size)
{
  if (part_gone || strcmp(name, "ONEAPP0")) return NULL;
  *size = part_size;
  return part;
}

static size_t read_all(const uint8_t *file, size_t size, uint8_t *image, appinst_reader_t *r)
{
  static uint8_t chunk[CHUNK_MAX];
  const uint8_t *payload;
  size_t length, n, at = 0;
  if (!appinst_find(file, size, &payload, &length) || !appinst_open(r, payload, length, find_part)) return 0;
  while ((n = appinst_next(r, chunk))) {
    memcpy(image + at, chunk, n);
    at += n;
  }
  return appinst_done(r) ? at : 0;
}

static void one_file_and_multi_file_unpack_to_the_same_app(void)
{
  static uint8_t a[IMAGE_MAX], b[IMAGE_MAX];
  appinst_reader_t r;
  size_t n = read_all(one, one_size, a, &r);
  char name[APPINST_NAME_SIZE + 1];
  CHECK(n > RELOC_TABLE && r.parts == 0);
  appinst_name(a, name);
  CHECK(!strcmp(name, "OneApp"));
  CHECK(read_all(multi, multi_size, b, &r) == n && r.parts == 1 && !memcmp(a, b, n));
  part_gone = true;
  CHECK(read_all(multi, multi_size, b, &r) == 0 && r.missing);
  part_gone = false;
  part[3] ^= 1;
  CHECK(read_all(multi, multi_size, b, &r) == 0 && !r.missing);
  part[3] ^= 1;
  part_size -= 2;
  CHECK(read_all(multi, multi_size, b, &r) == 0);
  part_size += 2;
}

static void unpack_refuses_broken_streams(void)
{
  static const uint8_t far_offset[] = {0x41, 0xC0, 0x05};
  static const uint8_t truncated[] = {0x41, 0x00};
  uint8_t out[16];
  CHECK(appinst_unpack(far_offset, sizeof(far_offset), out, sizeof(out)) == 0);
  CHECK(appinst_unpack(truncated, sizeof(truncated), out, sizeof(out)) == 0);
}

static void relocation_spans_chunks(void)
{
  static uint8_t image[0x200], whole[0x200];
  appinst_reader_t r = {.image_size = sizeof(image), .code = RELOC_TABLE + 6};
  image[RELOC_TABLE] = 0x0E;
  image[RELOC_TABLE + 3] = 0x10;
  memcpy(whole, image, sizeof(image));
  CHECK(appinst_relocate(whole, 0, sizeof(whole), NULL, &r, APP_ADDRESS));
  size_t split = r.code + 0x0F;
  CHECK(appinst_relocate(image, 0, split, NULL, &r, APP_ADDRESS));
  CHECK(appinst_relocate(image + split, split, sizeof(image) - split, image, &r, APP_ADDRESS));
  CHECK(!memcmp(image, whole, sizeof(image)));
  uint32_t value = whole[r.code + 0x0E] | whole[r.code + 0x0F] << 8 | (uint32_t)whole[r.code + 0x10] << 16;
  CHECK(value == APP_ADDRESS + r.code + 0x10);
  image[RELOC_TABLE + 1] = 0xFF;
  CHECK(!appinst_relocate(image, 0, sizeof(image), NULL, &r, APP_ADDRESS));
}

int main(void)
{
  one_size = load("../../tests/fixtures/ONEAPP.8xp", one);
  multi_size = load("../../tests/fixtures/multi/ONEAPP.8xp", multi);
  part_size = load("../../tests/fixtures/multi/ONEAPP0.8xv", part);
  CHECK(one_size > VAR_DATA && multi_size > VAR_DATA && part_size > VAR_DATA);
  part_size = part[VAR_DATA] | part[VAR_DATA + 1] << 8;
  memmove(part, part + VAR_DATA + 2, part_size);
  one_file_and_multi_file_unpack_to_the_same_app();
  unpack_refuses_broken_streams();
  relocation_spans_chunks();
  puts(failures ? "FAIL" : "PASS");
  return failures != 0;
}
