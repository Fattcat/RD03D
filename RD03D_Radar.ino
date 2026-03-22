// ═══════════════════════════════════════════════════════════════════════════
//  RD03D_Radar.ino
//  24GHz RD03-D detekcia osôb + radar vizualizácia na ST7789 2.4" TFT
//  Doska: ESP32 DevKit (WROOM-32)
//  Autor: generated for ESP32 + RD03-D + ST7789
// ═══════════════════════════════════════════════════════════════════════════

#include "User_Setup.h"   // musí byť PRED TFT_eSPI
#include "Config.h"
#include <TFT_eSPI.h>
#include <SPI.h>
#include <math.h>

// ─── Math konštanty ────────────────────────────────────────────────────────
#ifndef M_PI
  #define M_PI    3.14159265f
#endif
#ifndef M_PI_2
  #define M_PI_2  1.57079632f
#endif

// ─── Farby (RGB565) ────────────────────────────────────────────────────────
#define C_BG       0x0000   // čierne pozadie
#define C_GRID     0x0260   // tmavo zelená (mriežka)
#define C_RING     0x03A0   // zelená (kruhy)
#define C_SWEEP    0x07E0   // jasná zelená (čiarka)
#define C_SWEEP_M  0x0460   // stredná zelená (trail)
#define C_SWEEP_F  0x0200   // slabá zelená (trail fade)
#define C_DOT      0xF800   // červená (cieľ)
#define C_DOT_LIT  0xFFFF   // biela (cieľ osvetlený sweepom)
#define C_TRAIL1   0x9800   // tmavočervená (trail 1)
#define C_TRAIL2   0x4800   // ešte tmavšia (trail 2)
#define C_TEXT     0x07FF   // cyan text
#define C_WHITE    0xFFFF
#define C_GRAY     0x39E7   // šedá
#define C_WARN     0xFD20   // oranžová (alert)
#define C_TITLE_BG 0x0140   // veľmi tmavo zelená (titulná lišta)
#define C_SEP      0x03A0   // separátor

// ─── Geometria radara ──────────────────────────────────────────────────────
// Stred radara je v dolnej časti oblasti (polkruh hore)
#define RCX        120      // stred X
#define RCY        240      // stred Y (základňa polkruhu)
#define RR         112      // maximálny polomer (px)

// 3 kruhy zobrazujú ~3m, ~5.5m, ~8m
static const int   RING_R[3] = { 37,  75, 112 };
static const char* RING_L[3] = {"3m","5m","8m"};

// ─── Ciele (červené bodky) ─────────────────────────────────────────────────
#define MAX_TARGETS  2
#define TRAIL_LEN    6

struct Target {
  bool    on;           // aktívny?
  float   dist;         // aktuálna vzdialenosť (m)
  float   ang;          // uhol (-PI/2 … +PI/2)  0=hore
  float   dang;         // drift rýchlosť uhla
  int16_t x, y;         // pozícia na displeji
  int16_t tx[TRAIL_LEN], ty[TRAIL_LEN];
  uint8_t tn;           // dĺžka trailu
  uint32_t ts;          // timestamp posledného videnia (ms)
};

// ─── Štruktúra parsovaných dát z RD03-D ───────────────────────────────────
struct RDData {
  uint8_t  st;          // stav: 0=nič 1=pohyb 2=statický 3=oboje
  uint16_t md;          // vzd. pohybujúceho sa (cm)
  uint8_t  me;          // energia pohybujúceho sa (0-100)
  uint16_t sd;          // vzd. statického (cm)
  uint8_t  se;          // energia statického (0-100)
  uint16_t dd;          // detekčná vzdialenosť (cm)
  bool     fresh;       // nová frame?
} rd;

// ─── Parser stavový automat ────────────────────────────────────────────────
enum PState {
  PS_H1, PS_H2, PS_H3, PS_H4,
  PS_LEN1, PS_LEN2,
  PS_DATA,
  PS_F1, PS_F2
};
PState   pst = PS_H1;
uint16_t plen = 0, pcnt = 0;
uint8_t  pbuf[24];

// ─── Globálne premenné ─────────────────────────────────────────────────────
TFT_eSPI   tft;
TFT_eSprite S(&tft);
bool        use_sprite = false;

Target  T[MAX_TARGETS];
float   sw = -M_PI_2;           // aktuálny uhol sweep čiarky

// ═══════════════════════════════════════════════════════════════════════════
//  POMOCNÉ FUNKCIE
// ═══════════════════════════════════════════════════════════════════════════

// Vzdialenosť + uhol → súradnice displeja
inline void d2xy(float dm, float ang, int16_t &x, int16_t &y) {
  float ratio = constrain((dm - MIN_DIST_M) / (MAX_DIST_M - MIN_DIST_M), 0.03f, 0.97f);
  float r     = ratio * (float)(RR - 14) + 10.0f;
  x = RCX + (int16_t)(r * sinf(ang));
  y = RCY - (int16_t)(r * cosf(ang));
}

// Kresliť polkruh (horná polovica)
void drawArcUp(int cx, int cy, int r, uint16_t col) {
  float step = 1.5f / (float)r;
  for (float a = -M_PI_2; a <= M_PI_2 + step * 0.5f; a += step) {
    int px = cx + (int)(r * sinf(a));
    int py = cy - (int)(r * cosf(a));
    if (use_sprite) S.drawPixel(px, py, col);
    else            tft.drawPixel(px, py, col);
  }
}

// Push trail
void pushTrail(Target &t) {
  if (t.tn < TRAIL_LEN) t.tn++;
  for (int i = (int)t.tn - 1; i > 0; i--) {
    t.tx[i] = t.tx[i - 1];
    t.ty[i] = t.ty[i - 1];
  }
  t.tx[0] = t.x;
  t.ty[0] = t.y;
}

// ═══════════════════════════════════════════════════════════════════════════
//  SPLASH SCREEN
// ═══════════════════════════════════════════════════════════════════════════
void drawSplash() {
  tft.fillScreen(C_BG);

  // Animované polkruhy
  for (int r = 18; r <= 75; r += 19) {
    drawArcUp(120, 195, r, C_RING);
    delay(120);
  }

  // Sweep čiara
  float sa = 0.55f;
  tft.drawLine(120, 195, 120 + (int)(75 * sinf(sa)), 195 - (int)(75 * cosf(sa)), C_SWEEP);
  tft.fillCircle(120, 195, 4, C_SWEEP);

  // Titulok
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_SWEEP, C_BG);
  tft.drawString("RD03-D RADAR", 120, 80, 4);
  tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("24GHz detekcia osob", 120, 110, 2);
  tft.setTextColor(C_GRAY, C_BG);
  tft.drawString("ESP32 + ST7789 2.4\"", 120, 128, 2);

  // Loading bar
  tft.drawRoundRect(20, 268, 200, 14, 4, C_RING);
  for (int i = 0; i <= 194; i += 2) {
    tft.fillRect(23, 271, i, 8, C_SWEEP);
    delay(10);
  }
  tft.setTextColor(C_WHITE, C_BG);
  tft.drawString("Inicializacia...", 120, 295, 2);

#ifdef DEMO_MODE
  tft.setTextColor(C_WARN, C_BG);
  tft.drawString("[ DEMO MODE ]", 120, 312, 1);
#endif
}

// ═══════════════════════════════════════════════════════════════════════════
//  KRESLIACE FUNKCIE  (kreslia do spritu alebo priamo)
// ═══════════════════════════════════════════════════════════════════════════
// Makrá pre transparentné použitie sprite / priame
#define CANVAS  (use_sprite ? S : tft)

void drawTitleBar() {
  S.fillRect(0, 0, 240, 22, C_TITLE_BG);
  S.setTextDatum(ML_DATUM);
  S.setTextColor(C_SWEEP);
  S.drawString("RD03-D", 6, 11, 2);
  S.setTextColor(C_WHITE);
  S.drawString("24GHz RADAR", 62, 11, 2);
  // LED indikátor
  uint16_t led = (rd.st > 0) ? C_DOT : C_GRAY;
  S.fillCircle(224, 11, 6, led);
  S.drawCircle(224, 11, 7, C_WHITE);
}

void drawGrid() {
  // Horizontálna čiara (základňa)
  S.drawFastHLine(0, RCY, 240, C_GRID);
  // Vertikálna os (stred)
  S.drawFastVLine(RCX, RCY - RR - 4, RR + 4, C_GRID);

  // Uhol čiary: ±30°, ±60°
  static const float ANGLE_LINES[] = { -M_PI / 3.0f, -M_PI / 6.0f,
                                         M_PI / 6.0f,  M_PI / 3.0f };
  for (float a : ANGLE_LINES) {
    int x2 = RCX + (int)((RR + 4) * sinf(a));
    int y2 = RCY - (int)((RR + 4) * cosf(a));
    S.drawLine(RCX, RCY, x2, y2, C_GRID);
  }

  // Rozsahové kruhy + popisky
  for (int i = 0; i < 3; i++) {
    drawArcUp(RCX, RCY, RING_R[i], C_RING);
    S.setTextColor(C_GRID);
    S.setTextDatum(TL_DATUM);
    S.drawString(RING_L[i], RCX + 3, RCY - RING_R[i] - 9, 1);
  }
}

void drawSweep() {
  // 3 vrstvy fádingu za čiarkou
  struct { float off; uint16_t col; } tr[] = {
    { 0.22f, C_SWEEP_F },
    { 0.13f, C_SWEEP_M },
    { 0.06f, C_SWEEP_M },
  };
  for (auto &t : tr) {
    float a = sw - t.off;
    if (a < -M_PI_2) continue;
    int x2 = RCX + (int)(RR * sinf(a));
    int y2 = RCY - (int)(RR * cosf(a));
    S.drawLine(RCX, RCY, x2, y2, t.col);
  }
  // Hlavná čiara (2× pre glow efekt)
  int sx = RCX + (int)(RR * sinf(sw));
  int sy = RCY - (int)(RR * cosf(sw));
  S.drawLine(RCX, RCY, sx, sy, C_SWEEP);
  S.drawLine(RCX, RCY, sx, sy, C_SWEEP);  // glow

  // Stredový bod
  S.fillCircle(RCX, RCY, 5, C_SWEEP);
  S.drawCircle(RCX, RCY, 6, C_WHITE);
}

void drawTargets() {
  for (int i = 0; i < MAX_TARGETS; i++) {
    if (!T[i].on) continue;

    // Trail
    for (int t = (int)T[i].tn - 1; t >= 0; t--) {
      int sz = max(1, 3 - t / 2);
      uint16_t col = (t < 3) ? C_TRAIL1 : C_TRAIL2;
      S.fillCircle(T[i].tx[t], T[i].ty[t], sz, col);
    }

    // Cieľ – biely ak ho práve osvetľuje sweep
    float diff = fabsf(sw - T[i].ang);
    bool  lit  = (diff < 0.18f);
    uint16_t dc = lit ? C_DOT_LIT : C_DOT;

    S.fillCircle(T[i].x, T[i].y, 6, dc);
    S.drawCircle(T[i].x, T[i].y, 8, lit ? C_WHITE : C_TRAIL1);
  }
}

void drawInfo() {
  int y0 = 254;
  S.drawFastHLine(0, y0 - 1, 240, C_SEP);
  S.fillRect(0, y0, 240, 66, C_BG);

  S.setTextDatum(TL_DATUM);

  if (rd.st == 0) {
    S.setTextColor(C_GRAY);
    S.drawString("Ziadna detekcia", 8, y0 + 5, 2);
    S.setTextColor(C_GRID);
    S.drawString("Cakam na osobu (2-8m)...", 8, y0 + 26, 1);
  } else {
    // Blikajúci alert text
    S.setTextColor(C_WARN);
    S.drawString(" DETEKOVANY!", 8, y0 + 4, 2);

    char b[28];
    if (rd.st & 0x01) {   // pohybujúci sa cieľ
      snprintf(b, sizeof(b), "Pohyb:  %.1f m", rd.md / 100.0f);
      S.setTextColor(C_TEXT);
      S.drawString(b, 8, y0 + 25, 2);
    }
    if (rd.st & 0x02) {   // statický cieľ
      snprintf(b, sizeof(b), "Stoji:  %.1f m", rd.sd / 100.0f);
      S.setTextColor(C_GRAY);
      S.drawString(b, 8, y0 + 44, 2);
    }

    // Veľká vzdialenosť vpravo
    snprintf(b, sizeof(b), "%.1fm", rd.dd / 100.0f);
    S.setTextColor(C_WHITE);
    S.setTextDatum(TR_DATUM);
    S.drawString(b, 234, y0 + 22, 4);
    S.setTextDatum(TL_DATUM);
  }
}

// ═══════════════════════════════════════════════════════════════════════════
//  UPDATE TARGETS
// ═══════════════════════════════════════════════════════════════════════════
void updTargets() {
  uint32_t now = millis();

  // Timeout neaktívnych
  for (int i = 0; i < MAX_TARGETS; i++) {
    if (T[i].on && (now - T[i].ts > 3500)) T[i].on = false;
  }

  bool any_active = false;
  for (int i = 0; i < MAX_TARGETS; i++) if (T[i].on) any_active = true;

  // Drift existujúcich cieľov (aj keď nie je nová frame)
  auto driftTarget = [&](int i) {
    T[i].ang += T[i].dang;
    if (fabsf(T[i].ang) > M_PI_2 - 0.14f) T[i].dang *= -1.0f;
    T[i].ang = constrain(T[i].ang, -(M_PI_2 - 0.12f), M_PI_2 - 0.12f);
    int16_t nx, ny;
    d2xy(T[i].dist, T[i].ang, nx, ny);
    pushTrail(T[i]);
    T[i].x = nx;
    T[i].y = ny;
  };

  if (!rd.fresh) {
    for (int i = 0; i < MAX_TARGETS; i++) if (T[i].on) driftTarget(i);
    return;
  }

  rd.fresh = false;

  if (rd.st == 0) {
    // Pomaly zanikajú (timeout sa postará)
    for (int i = 0; i < MAX_TARGETS; i++) if (T[i].on) driftTarget(i);
    return;
  }

  float dm = constrain(rd.dd / 100.0f, MIN_DIST_M, MAX_DIST_M);

  // Nájdi slot (uprednostni existujúci aktívny)
  int idx = -1;
  for (int i = 0; i < MAX_TARGETS; i++) if (T[i].on) { idx = i; break; }
  if (idx < 0) {
    for (int i = 0; i < MAX_TARGETS; i++) {
      if (!T[i].on) {
        idx = i;
        // Inicializuj nový cieľ
        T[idx].on   = true;
        T[idx].ang  = ((float)random(-60, 61)) / 60.0f * (M_PI_2 - 0.15f);
        float spd   = ((float)random(4, 10)) / 2500.0f;
        T[idx].dang = (random(0, 2) ? spd : -spd);
        T[idx].tn   = 0;
        d2xy(dm, T[idx].ang, T[idx].x, T[idx].y);
        break;
      }
    }
  }

  if (idx >= 0) {
    T[idx].dist = dm;
    T[idx].ts   = now;
    driftTarget(idx);
  }
}

// ═══════════════════════════════════════════════════════════════════════════
//  UART PARSER  –  RD03-D stavový automat
// ═══════════════════════════════════════════════════════════════════════════
/*
  Protokol (Hi-Link RD03-D):
  Header:  AA FF 03 00
  Dĺžka:   [len_L][len_H]  (little endian, typicky 0x0D = 13 bajtov)
  Dáta:
    [0]   target_state  (0=nič 1=pohyb 2=statický 3=oboje)
    [1-2] move_dist_cm  (LE)
    [3]   move_energy   (0-100)
    [4-5] stat_dist_cm  (LE)
    [6]   stat_energy   (0-100)
    [7-8] det_dist_cm   (LE)
    [9..] reserved
  Footer:  55 CC
*/
void parseRD() {
#ifdef DEMO_MODE
  static uint32_t last_demo = 0;
  if (millis() - last_demo > 200) {
    last_demo = millis();
    rd.st = (random(0, 10) > 1) ? 1 : 0;   // 80% šanca detekcia
    if (rd.st) {
      static float demo_d = 400;
      demo_d += (float)random(-25, 26);
      demo_d = constrain(demo_d, 200.0f, 800.0f);
      rd.dd = (uint16_t)demo_d;
      rd.md = rd.dd;
      rd.sd = 0;
      rd.me = random(20, 90);
      rd.se = 0;
    }
    rd.fresh = true;
  }
  return;
#endif

  while (Serial2.available()) {
    uint8_t b = (uint8_t)Serial2.read();

#ifdef DEBUG_RAW_UART
    Serial.printf("%02X ", b);
#endif

    switch (pst) {
      case PS_H1: if (b == 0xAA) pst = PS_H2;                     break;
      case PS_H2: pst = (b == 0xFF) ? PS_H3 : PS_H1;              break;
      case PS_H3: pst = (b == 0x03) ? PS_H4 : PS_H1;              break;
      case PS_H4: pst = (b == 0x00) ? PS_LEN1 : PS_H1;            break;
      case PS_LEN1: plen = b;           pst = PS_LEN2;              break;
      case PS_LEN2:
        plen |= ((uint16_t)b << 8);
        pcnt  = 0;
        pst   = (plen >= 9 && plen <= 20) ? PS_DATA : PS_H1;
        break;
      case PS_DATA:
        if (pcnt < sizeof(pbuf)) pbuf[pcnt] = b;
        pcnt++;
        if (pcnt >= plen) pst = PS_F1;
        break;
      case PS_F1: pst = (b == 0x55) ? PS_F2 : PS_H1;              break;
      case PS_F2:
        if (b == 0xCC && plen >= 9) {
          rd.st = pbuf[0];
          rd.md = pbuf[1] | ((uint16_t)pbuf[2] << 8);
          rd.me = pbuf[3];
          rd.sd = pbuf[4] | ((uint16_t)pbuf[5] << 8);
          rd.se = pbuf[6];
          rd.dd = pbuf[7] | ((uint16_t)pbuf[8] << 8);
          rd.fresh = true;
#ifdef DEBUG_PARSED
          Serial.printf("[RD03] st=%d md=%dcm me=%d sd=%dcm se=%d dd=%dcm\n",
                        rd.st, rd.md, rd.me, rd.sd, rd.se, rd.dd);
#endif
        }
        pst = PS_H1;
        break;
    }
  }
}

// ═══════════════════════════════════════════════════════════════════════════
//  SETUP
// ═══════════════════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  Serial2.begin(RD03_BAUD, SERIAL_8N1, RD03_RX, RD03_TX);

  tft.init();
  tft.setRotation(0);      // portrait
  tft.fillScreen(C_BG);

  // Backlight
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  drawSplash();
  delay(2200);

  // Sprite pre celú obrazovku (240*320*2 = ~150KB RAM)
  use_sprite = S.createSprite(240, 320);
  if (!use_sprite) {
    // Fallback – priame kreslenie (môže blikať)
    tft.fillScreen(C_BG);
    tft.setTextColor(C_WARN, C_BG);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("RAM: sprite OFF", 120, 10, 1);
  }

  // Inicializácia cieľov
  for (int i = 0; i < MAX_TARGETS; i++) {
    T[i].on = false;
    T[i].tn = 0;
  }
  memset(&rd, 0, sizeof(rd));
}

// ═══════════════════════════════════════════════════════════════════════════
//  LOOP
// ═══════════════════════════════════════════════════════════════════════════
void loop() {
  parseRD();
  updTargets();

  if (use_sprite) {
    S.fillSprite(C_BG);
    drawTitleBar();
    drawGrid();
    drawSweep();
    drawTargets();
    drawInfo();
    S.pushSprite(0, 0);
  } else {
    // Priame kreslenie bez sprite (fallback)
    tft.fillScreen(C_BG);
    // Zjednodušená verzia
    drawArcUp(RCX, RCY, RR, C_RING);
    int sx = RCX + (int)(RR * sinf(sw));
    int sy = RCY - (int)(RR * cosf(sw));
    tft.drawLine(RCX, RCY, sx, sy, C_SWEEP);
    for (int i = 0; i < MAX_TARGETS; i++) {
      if (T[i].on) tft.fillCircle(T[i].x, T[i].y, 6, C_DOT);
    }
  }

  // Posun sweep čiarky
  sw += 0.030f;
  if (sw > M_PI_2) sw = -M_PI_2;

  delay(25);   // ~40 fps
}
