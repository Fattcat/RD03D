// ═══════════════════════════════════════════════════════════════════════════
//  User_Setup.h  –  TFT_eSPI knižnica  –  ST7789 240x320  (ESP32)
//  Skopíruj tento súbor DO priečinka TFT_eSPI knižnice (nahraď originál),
//  ALEBO vlož do priečinka sketch-u a pridaj #include "User_Setup.h"
//  pred #include <TFT_eSPI.h>
// ═══════════════════════════════════════════════════════════════════════════

#define USER_SETUP_INFO "RD03D_Radar_Setup"

// ── Driver ─────────────────────────────────────────────────────────────────
#define ST7789_DRIVER
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// ── Piny ───────────────────────────────────────────────────────────────────
#define TFT_MISO  -1    // nepoužíva sa
#define TFT_MOSI  23
#define TFT_SCLK  18
#define TFT_CS    15
#define TFT_DC     2
#define TFT_RST    4
#define TFT_BL    32

// ── Fonty ──────────────────────────────────────────────────────────────────
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT

// ── SPI ────────────────────────────────────────────────────────────────────
#define SPI_FREQUENCY       40000000
#define SPI_READ_FREQUENCY   6000000
