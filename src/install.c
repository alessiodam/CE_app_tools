#include <string.h>
#include <ti/vars.h>

#include "appinst.h"

#define BUFFER ((uint8_t *)0xD52C00)
#define APPS_TOP ((uint8_t *)0x3B0000)
#define APP_LIVE 0x81
#define APP_NAME 0x103
#define CHAIN_END 0xFFFFFF
#define PAGE(address) ((uint24_t)(address) >> 16)
#define PAGE_BASE(page) ((uint8_t *)((uint24_t)(page) << 16))

void delete_app(uint8_t *app);
bool port_setup(void);
void flash_erase(uint8_t page);
void flash_write(void *to, const void *from, size_t length);

static uint8_t *next_app(uint8_t *app)
{
  uint24_t trailer = *(uint24_t *)(app - APPINST_TRAILER);
  return trailer == CHAIN_END ? NULL : app - APPINST_TRAILER - trailer;
}

static uint8_t *last_app(void)
{
  uint8_t *app = APPS_TOP, *next;
  while ((next = next_app(app))) app = next;
  return app;
}

uint8_t *appinst_find_app(const char *name)
{
  for (uint8_t *app = next_app(APPS_TOP); app; app = next_app(app))
    if (*app == APP_LIVE && !strncmp((const char *)app + APP_NAME, name, APPINST_NAME_SIZE)) return app;
  return NULL;
}

static bool archive_clear(const uint8_t *start)
{
  uint8_t lowest = PAGE(start) - 1;
  uint24_t type, length;
  char name[APPINST_NAME_SIZE + 1];
  void *data, *entry = os_GetSymTablePtr();
  while ((entry = os_NextSymEntry(entry, &type, &length, name, &data)))
    if ((uint8_t *)data < os_RamStart && PAGE(data) >= lowest) return false;
  return true;
}

static void write_app(uint8_t *start, const uint8_t *from, size_t length)
{
  uint8_t *end = start + length;
  for (uint8_t page = PAGE(end);; page--) {
    uint8_t *low = PAGE_BASE(page) > start ? PAGE_BASE(page) : start;
    uint8_t *high = PAGE_BASE(page + 1) < end ? PAGE_BASE(page + 1) : end;
    if (high > low) flash_write(low, from + (low - start), (size_t)(high - low));
    flash_erase(page - 1);
    if (PAGE_BASE(page) <= start) return;
  }
}

uint8_t appinst_install(const appinst_packed_t *packed, char name[APPINST_NAME_SIZE + 1])
{
  size_t size = appinst_image_size(BUFFER, appinst_unpack(packed, BUFFER, APPINST_BUFFER_SIZE - APPINST_TRAILER));
  if (!size) return APPINST_DAMAGED;
  appinst_name(BUFFER, name);
  if (port_setup()) return APPINST_UNSUPPORTED;
  uint8_t *old = appinst_find_app(name);
  if (old && appinst_relocate(BUFFER, size, (uint24_t)old) && !memcmp(old, BUFFER, size)) return APPINST_SAME;
  uint8_t *start = last_app() - size - APPINST_TRAILER;
  if (!archive_clear(start)) return APPINST_NO_ROOM;
  if (!appinst_relocate(BUFFER, size, (uint24_t)start)) return APPINST_DAMAGED;
  *(uint24_t *)(BUFFER + size) = size;
  write_app(start, BUFFER, size + APPINST_TRAILER);
  if (memcmp(start, BUFFER, size + APPINST_TRAILER)) return APPINST_WRITE_FAILED;
  if (old) delete_app(old);
  return APPINST_INSTALLED;
}
