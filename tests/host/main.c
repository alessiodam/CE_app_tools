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

#define SAMPLE_MAX 100000
#define IMAGE_SIZE 0x200
#define SIZE_EXTRA 266
#define CODE_OFFSET 0x112
#define RELOC_TABLE 0x12A
#define RELOC_ENTRIES 2
#define CODE (RELOC_TABLE + 6 * RELOC_ENTRIES)
#define APP_ADDRESS 0x300000u

static int failures;

static size_t load(const char *path, uint8_t *out)
{
  FILE *file = fopen(path, "rb");
  if (!file) return 0;
  size_t n = fread(out, 1, SAMPLE_MAX, file);
  fclose(file);
  return n;
}

static void unpack_matches_the_original_and_refuses_broken_input(void)
{
  static uint8_t original[SAMPLE_MAX], packed[SAMPLE_MAX], out[SAMPLE_MAX];
  size_t original_size = load("sample.bin", original), packed_size = load("sample.zx7", packed);
  CHECK(original_size && packed_size);
  appinst_packed_t p = {packed, packed_size};
  CHECK(appinst_unpack(&p, out, sizeof(out)) == original_size && !memcmp(out, original, original_size));
  CHECK(appinst_unpack(&p, out, original_size - 1) == 0);
  p.size = packed_size / 2;
  CHECK(appinst_unpack(&p, out, sizeof(out)) == 0);
  static const uint8_t far_offset[] = {0x41, 0xC0, 0x05};
  appinst_packed_t bad = {far_offset, sizeof(far_offset)};
  CHECK(appinst_unpack(&bad, out, sizeof(out)) == 0);
}

static void find_checks_the_magic_and_the_length(void)
{
  uint8_t program[32] = {0, 'A', 'P', 'P', 'I', 'N', 'S', 'T', APPINST_FORMAT, 5, 0, 0, 1, 2, 3, 4, 5};
  appinst_packed_t p;
  CHECK(appinst_find(program, 17, &p) && p.data == program + 12 && p.size == 5);
  CHECK(!appinst_find(program, 16, &p));
  program[8] = APPINST_FORMAT + 1;
  CHECK(!appinst_find(program, 17, &p));
}

static void relocate_adds_the_code_address_and_refuses_holes_outside(void)
{
  uint8_t image[IMAGE_SIZE] = {0x81, 0x0F, 0, 0, (IMAGE_SIZE - SIZE_EXTRA) >> 8, (IMAGE_SIZE - SIZE_EXTRA) & 0xFF};
  image[CODE_OFFSET] = CODE - 0x100;
  image[RELOC_TABLE] = 4;
  image[RELOC_TABLE + 3] = 0x10;
  image[RELOC_TABLE + 6] = 0x20;
  image[RELOC_TABLE + 9] = 0x30;
  CHECK(appinst_image_size(image, IMAGE_SIZE) == IMAGE_SIZE);
  CHECK(appinst_image_size(image, IMAGE_SIZE - 1) == 0);
  CHECK(appinst_relocate(image, IMAGE_SIZE, APP_ADDRESS));
  uint32_t value = image[CODE + 4] | image[CODE + 5] << 8 | (uint32_t)image[CODE + 6] << 16;
  CHECK(value == APP_ADDRESS + CODE + 0x10);
  image[RELOC_TABLE + 6] = 0xFF;
  image[RELOC_TABLE + 7] = 0xFF;
  CHECK(!appinst_relocate(image, IMAGE_SIZE, APP_ADDRESS));
}

int main(void)
{
  unpack_matches_the_original_and_refuses_broken_input();
  find_checks_the_magic_and_the_length();
  relocate_adds_the_code_address_and_refuses_holes_outside();
  puts(failures ? "FAIL" : "PASS");
  return failures != 0;
}
