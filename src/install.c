#include <string.h>
#include <ti/vars.h>

#include "appinst.h"

#define BUFFER ((uint8_t *)0xD52C00)
#define APPS_TOP ((uint8_t *)0x3B0000)
#define APP_LIVE 0x81
#define APP_NAME 0x103
#define CHAIN_END 0xFFFFFF
#define ARCHIVED_HEADER 10
#define PAGE(address) ((uint24_t)(address) >> 16)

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

const uint8_t *appinst_appvar(const char *name, size_t *size)
{
  uint8_t *data;
  if (!os_ChkFindSym(OS_TYPE_APPVAR, name, NULL, (void **)&data)) return NULL;
  if (data < os_RamStart) data += ARCHIVED_HEADER + strlen(name);
  *size = *(uint16_t *)data;
  return data + 2;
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

static uint8_t broken(const appinst_reader_t *r) { return r->missing ? APPINST_MISSING_PART : APPINST_DAMAGED; }

static bool same(const uint8_t *payload, size_t length, uint8_t *old)
{
  appinst_reader_t r;
  size_t n;
  if (!appinst_open(&r, payload, length, appinst_appvar)) return false;
  for (size_t at = 0; (n = appinst_next(&r, BUFFER)); at += n)
    if (!appinst_relocate(BUFFER, at, n, old, &r, (uint24_t)old) || memcmp(old + at, BUFFER, n)) return false;
  return appinst_done(&r);
}

static uint8_t write_all(const uint8_t *payload, size_t length, uint8_t *start)
{
  appinst_reader_t r;
  size_t n;
  appinst_open(&r, payload, length, appinst_appvar);
  for (size_t at = 0; (n = appinst_next(&r, BUFFER)); at += n) {
    if (!appinst_relocate(BUFFER, at, n, start, &r, (uint24_t)start)) return APPINST_DAMAGED;
    flash_write(start + at, BUFFER, n);
    if (memcmp(start + at, BUFFER, n)) return APPINST_WRITE_FAILED;
  }
  if (!appinst_done(&r)) return broken(&r);
  uint24_t size = (uint24_t)r.image_size;
  flash_write(start + size, &size, APPINST_TRAILER);
  return memcmp(start + size, &size, APPINST_TRAILER) ? APPINST_WRITE_FAILED : APPINST_INSTALLED;
}

uint8_t appinst_install(const uint8_t *payload, size_t length, char name[APPINST_NAME_SIZE + 1])
{
  appinst_reader_t r;
  if (!appinst_open(&r, payload, length, appinst_appvar) || !appinst_next(&r, BUFFER)) return broken(&r);
  appinst_name(BUFFER, name);
  while (appinst_next(&r, BUFFER));
  if (!appinst_done(&r)) return broken(&r);
  if (port_setup()) return APPINST_UNSUPPORTED;
  uint8_t *old = appinst_find_app(name);
  if (old && same(payload, length, old)) return APPINST_SAME;
  uint8_t *end = last_app(), *start = end - r.image_size - APPINST_TRAILER;
  if (!archive_clear(start)) return APPINST_NO_ROOM;
  for (uint8_t page = PAGE(end) - 1; page >= PAGE(start) - 1; page--) flash_erase(page);
  uint8_t written = write_all(payload, length, start);
  if (written == APPINST_INSTALLED && old) delete_app(old);
  return written;
}
