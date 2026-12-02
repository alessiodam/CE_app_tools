#include <string.h>
#include <sys/lcd.h>
#include <ti/getcsc.h>
#include <ti/screen.h>

#include "../../src/appinst.h"

#define LCD_BPP_MASK 0x0E
#define LCD_8BPP 0x06
#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240
#define SHOWN_ROWS (SCREEN_HEIGHT / 2)
#define COLORS 256
#define WHITE 0xFF

extern const uint8_t payload[];
extern const uint8_t payload_end[];

static const char *const lines[][2] = {
    [APPINST_INSTALLED] = {"It is installed. Open it", "with the apps key."},
    [APPINST_SAME] = {"It is already installed.", "Open it with the apps key."},
    [APPINST_DAMAGED] = {"This installer is damaged.", "Download it again."},
    [APPINST_MISSING_PART] = {"A part of the app is", "missing. Send all files."},
    [APPINST_UNSUPPORTED] = {"This calculator can't", "install apps this way."},
    [APPINST_NO_ROOM] = {"Not enough free archive.", "Run GarbageCollect first."},
    [APPINST_WRITE_FAILED] = {"Writing to flash failed.", "Run this installer again."},
};

static uint8_t to_rgb332(uint16_t pixel)
{ return (uint8_t)((pixel >> 13) << 5 | ((pixel >> 8) & 7) << 2 | ((pixel >> 3) & 3)); }

static uint16_t to_rgb1555(uint8_t color)
{
  uint16_t r = (color >> 5) * 31 / 7, g = ((color >> 2) & 7) * 31 / 7, b = (color & 3) * 31 / 3;
  return (uint16_t)(r << 10 | g << 5 | b);
}

static uint24_t hide_buffer(void)
{
  uint24_t control = lcd_Control;
  const uint16_t *wide = lcd_Ram;
  uint8_t *narrow = lcd_Ram;
  for (uint24_t i = 0; i < COLORS; i++) lcd_Palette[i] = to_rgb1555((uint8_t)i);
  for (uint24_t i = 0; i < SCREEN_WIDTH * SHOWN_ROWS; i++) narrow[i] = to_rgb332(wide[i]);
  memset(narrow + SCREEN_WIDTH * SHOWN_ROWS, WHITE, SCREEN_WIDTH * (SCREEN_HEIGHT - SHOWN_ROWS));
  lcd_Control = (control & ~LCD_BPP_MASK) | LCD_8BPP;
  return control;
}

int main(void)
{
  char name[APPINST_NAME_SIZE + 1] = "App";
  os_ClrHome();
  os_PutStrFull("Installing...");
  uint24_t control = hide_buffer();
  uint8_t result = appinst_install(payload, (size_t)(payload_end - payload), name);
  lcd_Control = control;
  os_ClrLCDFull();
  os_DrawStatusBar();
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
