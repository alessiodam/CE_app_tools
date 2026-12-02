#ifndef APPINST_H
#define APPINST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APPINST_MAGIC "APPINST"
#define APPINST_MAGIC_SIZE 8
#define APPINST_FORMAT 1
#define APPINST_HEADER_SIZE (APPINST_MAGIC_SIZE + 3)
#define APPINST_NAME_SIZE 8
#define APPINST_BUFFER_SIZE 76800u
#define APPINST_TRAILER 3

enum {
  APPINST_INSTALLED,
  APPINST_SAME,
  APPINST_DAMAGED,
  APPINST_UNSUPPORTED,
  APPINST_NO_ROOM,
  APPINST_WRITE_FAILED,
};

typedef struct {
  const uint8_t *data;
  size_t size;
} appinst_packed_t;

bool appinst_find(const uint8_t *program, size_t size, appinst_packed_t *packed);
size_t appinst_unpack(const appinst_packed_t *packed, uint8_t *out, size_t capacity);
size_t appinst_image_size(const uint8_t *image, size_t unpacked);
void appinst_name(const uint8_t *image, char name[APPINST_NAME_SIZE + 1]);
bool appinst_relocate(uint8_t *image, size_t size, uint32_t at);

uint8_t *appinst_find_app(const char *name);
uint8_t appinst_install(const appinst_packed_t *packed, char name[APPINST_NAME_SIZE + 1]);

#endif
