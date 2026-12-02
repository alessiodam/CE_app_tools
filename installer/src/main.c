#include <ti/getcsc.h>
#include <ti/screen.h>

#include "../../src/appinst.h"

extern const uint8_t payload[];
extern const uint8_t payload_end[];

static const char *const lines[][2] = {
    [APPINST_INSTALLED] = {"It is installed. Open it", "with the apps key."},
    [APPINST_SAME] = {"It is already installed.", "Open it with the apps key."},
    [APPINST_DAMAGED] = {"This installer is damaged.", "Download it again."},
    [APPINST_UNSUPPORTED] = {"This calculator can't", "install apps this way."},
    [APPINST_NO_ROOM] = {"Not enough free archive.", "Run GarbageCollect first."},
    [APPINST_WRITE_FAILED] = {"Writing to flash failed.", "Run this installer again."},
};

int main(void)
{
  char name[APPINST_NAME_SIZE + 1] = "App";
  appinst_packed_t packed;
  uint8_t result = APPINST_DAMAGED;
  os_ClrHome();
  os_PutStrFull("Installing...");
  if (appinst_find(payload, (size_t)(payload_end - payload), &packed)) result = appinst_install(&packed, name);
  os_ClrHome();
  os_PutStrFull(name);
  os_NewLine();
  os_PutStrFull(lines[result][0]);
  os_NewLine();
  os_PutStrFull(lines[result][1]);
  while (os_GetCSC());
  while (!os_GetCSC());
  return result > APPINST_SAME;
}
