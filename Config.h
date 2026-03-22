#pragma once

// ═══════════════════════════════════════════════════════════════════════════
//  Config.h  –  RD03-D 24GHz Radar + ST7789 TFT   (ESP32)
// ═══════════════════════════════════════════════════════════════════════════

// ── TFT ST7789 2.4" 240x320 (SPI) ─────────────────────────────────────────
#define TFT_MOSI  23
#define TFT_SCLK  18
#define TFT_CS    15
#define TFT_DC     2
#define TFT_RST    4
#define TFT_BL    32   // backlight (PWM alebo HIGH)

// ── RD03-D UART ────────────────────────────────────────────────────────────
#define RD03_RX   16   // ESP32 RX2  ← pripoj na TX pinu modulu
#define RD03_TX   17   // ESP32 TX2  ← pripoj na RX pinu modulu
#define RD03_BAUD 256000

// ── Radar vizualizácia ─────────────────────────────────────────────────────
#define MIN_DIST_M  2.0f   // minimálna detekčná vzdialenosť (m)
#define MAX_DIST_M  8.0f   // maximálna detekčná vzdialenosť (m)

// ── Debug výstup (zakomentuj pre produkciu) ────────────────────────────────
// #define DEBUG_RAW_UART    // vypíše surové bajty na Serial
// #define DEBUG_PARSED      // vypíše parsované hodnoty
// #define DEMO_MODE         // generuje falošné dáta bez senzora
