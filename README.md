# RD03-D 24GHz Radar – ST7789 TFT Vizualizácia

Detekcia osôb pomocou 24GHz radarového modulu **RD03-D (Hi-Link)**  
s vizualizáciou na TFT displeji **ST7789 2.4" (240×320)** cez **ESP32**.

---

## 📋 Použitý hardware

| Komponent | Model |
|---|---|
| Mikrokontrolér | **ESP32 DevKit v1 / WROOM-32** |
| Radar modul | **Hi-Link RD03-D** (24 GHz, UART) |
| Displej | **ST7789 2.4" TFT 240×320** (SPI, bez dotyku) |

---

## 🔌 Zapojenie

### ESP32 → ST7789 TFT

```
ESP32 GPIO 23  →  TFT MOSI
ESP32 GPIO 18  →  TFT SCK
ESP32 GPIO 15  →  TFT CS
ESP32 GPIO  2  →  TFT DC
ESP32 GPIO  4  →  TFT RST
ESP32 GPIO 32  →  TFT BL  (backlight, cez 100Ω)
ESP32 3.3V     →  TFT VCC
ESP32 GND      →  TFT GND
```

### ESP32 → RD03-D Radar

```
ESP32 GPIO 16 (RX2)  →  RD03-D TX
ESP32 GPIO 17 (TX2)  →  RD03-D RX
ESP32 3.3V           →  RD03-D VCC  ⚠️ modul je 3.3V !
ESP32 GND            →  RD03-D GND
```

> ⚠️ **Pozor:** RD03-D pracuje na **3.3 V** logike aj napájanie.  
> Niektoré verzie potrebujú 5 V napájanie ale **3.3 V** logické signály –  
> skontroluj datasheet tvojej verzie modulu.

---

## 📚 Knižnice (Arduino IDE)

Inštaluj cez **Library Manager**:

```
TFT_eSPI   (Bodmer)   >= 2.5.0
```

### Konfigurácia TFT_eSPI

Po inštalácii knižnice **skopíruj** súbor `User_Setup.h` zo sketch priečinka  
**do priečinka knižnice** (napr. `Documents/Arduino/libraries/TFT_eSPI/`).  
Nahraď originálny `User_Setup.h`.

---

## 🖥️ Popis obrazovky

```
┌─────────────────────────┐  ← y=0
│  RD03-D   24GHz RADAR ● │  titulná lišta (● červená=detekcia)
├─────────────────────────┤  ← y=22
│          │              │
│    8m ╌╌─┤─╌╌           │
│    5m ╌╌─┤─╌╌     ●     │  červená bodka = osoba
│    3m ╌╌─┤─╌╌           │  zelená čiarka = sweep
│   ╱       │       ╲     │
│  ╱        │        ╲    │
└──────────────────────────┤  ← y=240  (základňa radara)
│ ◉ DETEKOVANY!           │
│ Pohyb:  3.2 m      3.2m │
│ Stoji:  --              │
└─────────────────────────┘  ← y=320
```

### Prvky vizualizácie

- 🟢 **3 zelené polkruhy** – rozsahové prstence (~3 m, ~5 m, ~8 m)
- 🟢 **Rotujúca zelená čiarka** – radar sweep (otáča sa sprava doľava)
- 🔴 **Červená bodka** – detekovaná osoba (pohybuje sa spolu s osobou)
- 🔴 **Trail** – krátka stopa za bodkou pre vizualizáciu pohybu
- ⚪ **Osvetlenie** – keď sweep čiarka prejde cez bodku, bodka zabliká bielo

---

## ⚙️ Nastavenia v Config.h

```cpp
#define MIN_DIST_M  2.0f   // minimálna zobrazená vzdialenosť
#define MAX_DIST_M  8.0f   // maximálna zobrazená vzdialenosť

// Debug (odkomentuj pre testovanie):
#define DEBUG_RAW_UART     // vypíše surové bajty na Serial Monitor
#define DEBUG_PARSED       // vypíše parsované hodnoty
#define DEMO_MODE          // funguje BEZ senzora (generuje testovné dáta)
```

---

## 🔍 RD03-D UART protokol

Baud: **256000**, 8N1

```
Header:  AA FF 03 00
Dĺžka:   [len_L] [len_H]       (typicky 0x0D 0x00 = 13 bajtov)
Dáta:
  [0]   target_state            0=nič  1=pohyb  2=statický  3=oboje
  [1-2] moving_distance (cm)    LE uint16
  [3]   moving_energy  (0-100)
  [4-5] static_distance (cm)    LE uint16
  [6]   static_energy  (0-100)
  [7-8] detect_distance (cm)    LE uint16
  [9-12] reserved
Footer:  55 CC
```

---

## 📐 Ako funguje pozicovanie bodky

Keďže RD03-D **neposkytuje uhol** (len vzdialenosť), systém simuluje  
laterálny pohyb takto:

1. Pri novej detekcii sa bodke pridelí **náhodný uhol** v poli ±90°
2. Uhol sa **pomaly driftuje** (simuluje pohyb osoby do strany)
3. **Vzdialenosť** z radara sa priamo mapuje na polomerové prstence
4. Po 3.5 s bez detekcie bodka zmizne

---

## 🔧 Troubleshooting

| Problém | Riešenie |
|---|---|
| Displej nefunguje | Skontroluj User_Setup.h v knižnici TFT_eSPI |
| "RAM: sprite OFF" | Málo pamäte – reštartuj, alebo zredukuj iné premenné |
| Žiadne dáta z radaru | Skontroluj zapojenie TX/RX (sú krížené), baud 256000 |
| Bodka nereaguje | Zapni `#define DEBUG_PARSED` a sleduj Serial Monitor |
| Nesprávne vzdialenosti | Niektoré verzie RD03-D majú iný protokol – zakomentuj v DEBUG |
