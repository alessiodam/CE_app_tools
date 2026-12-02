#ifndef APPINST_H
#define APPINST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APPINST_MAGIC_SIZE 8
#define APPINST_FORMAT 1
#define APPINST_HEADER_SIZE 26
#define APPINST_PART_HEADER 8
#define APPINST_PREFIX_SIZE 8
#define APPINST_NAME_SIZE 8
#define APPINST_BUFFER_SIZE 76800u
#define APPINST_TRAILER 3

enum {
  APPINST_INSTALLED,
  APPINST_SAME,
  APPINST_DAMAGED,
  APPINST_MISSING_PART,
  APPINST_UNSUPPORTED,
  APPINST_NO_ROOM,
  APPINST_WRITE_FAILED,
};

typedef const uint8_t *(*appinst_part_t)(const char *name, size_t *size);

typedef struct {
  const uint8_t *in;
  size_t left;
  appinst_part_t part;
  char prefix[APPINST_PREFIX_SIZE + 1];
  uint8_t parts;
  uint8_t next_part;
  bool missing;
  size_t image_size;
  size_t chunk_size;
  size_t offset;
  size_t code;
} appinst_reader_t;

bool appinst_find(const uint8_t *program, size_t size, const uint8_t **payload, size_t *length);
bool appinst_open(appinst_reader_t *r, const uint8_t *payload, size_t length, appinst_part_t part);
size_t appinst_next(appinst_reader_t *r, uint8_t *out);
bool appinst_done(const appinst_reader_t *r);
void appinst_name(const uint8_t *first_chunk, char name[APPINST_NAME_SIZE + 1]);
bool appinst_relocate(uint8_t *chunk, size_t offset, size_t length, const uint8_t *before, const appinst_reader_t *r,
                      uint32_t base);
size_t appinst_unpack(const uint8_t *packed, size_t packed_size, uint8_t *out, size_t capacity);

uint8_t *appinst_find_app(const char *name);
const uint8_t *appinst_appvar(const char *name, size_t *size);
uint8_t appinst_install(const uint8_t *payload, size_t length, char name[APPINST_NAME_SIZE + 1]);

#endif
