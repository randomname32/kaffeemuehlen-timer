# Pinbelegung Hauptplatine v2b auf 5 × 7

Gilt nur für die v2b-5×7-Platine. Regeln: Taster (ext0-Wecken) nur auf RTC-GPIO, Akkumessung nur auf ADC1 – beides
D0–D5/D8–D10; Gate und Hintergrundlicht nicht auf D6 (GPIO43 = UART0 TX, zappelt beim Booten). SPI läuft über die
GPIO-Matrix, jeder Pin geht. Display wieder wie v1 (keine Drehung).

Display an J1 (JST-XH 8, Pin 1 hinten): SDA, CS, BLK, DC, RES, VCC, SCL, GND.

Hinweis KY_VCC auf D6 (GPIO43 = UART0 TX): Beim Booten sendet der ROM-Bootloader dort ein paar Millisekunden Text.

| XIAO | GPIO | Signal | v1 |
|---|---|---|---|
| D0 | 1 | SW | D1 |
| D1 | 2 | GATE | D9 |
| D2 | 3 | CLK | D2 |
| D3 | 4 | DT | D3 |
| D4 | 5 | SCL | D8 |
| D5 | 6 | VSENSE | D0 |
| D6 | 43 | KY_VCC | D6 |
| D7 | 44 | DC | D4 |
| D8 | 7 | BLK | D7 |
| D9 | 8 | CS | D5 |
| D10 | 9 | SDA | D10 |

Für `fernbedienung.ino` (XIAO-Zweig):

```cpp
  const int PIN_BAT       = 6;   // D5: VSENSE
  const int PIN_BTN       = 1;   // D0: SW
  const int PIN_DISP_PWR  = 2;   // D1: GATE
  const int PIN_ENC_A     = 3;   // D2: CLK
  const int PIN_ENC_B     = 4;   // D3: DT
  const int PIN_ENC_PWR   = 43;   // D6: KY_VCC
  const int PIN_TFT_BL    = 7;   // D8: BLK
  const int PIN_TFT_CS    = 8;   // D9: CS
  const int PIN_TFT_DC    = 44;   // D7: DC
  const int PIN_TFT_MOSI  = 9;   // D10: SDA
  const int PIN_TFT_SCLK  = 5;   // D4: SCL
```
