#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// Same wires as MotionTracker. Software SPI removes hardware SPI/bulk-transfer
// behavior from this diagnostic and uses deliberately slow GPIO transitions.
class MD144Display : public Adafruit_ST7735 {
 public:
  using Adafruit_ST7735::Adafruit_ST7735;
  void usePanelOffset() {
    // Diagnostic for 128x128 glass using rows 32..159 of controller RAM.
    _colstart = _xstart = 0;
    _rowstart = _ystart = 32;
  }
};
MD144Display display(7, 3, 6, 4, 10); // CS, DC, MOSI, SCK, RESET
uint32_t lastLog = 0;

void setup() {
  Serial.begin(115200);
  delay(500);
  display.initR(INITR_144GREENTAB);
  display.setRotation(0);
  display.usePanelOffset();
  display.fillScreen(ST77XX_BLACK);
  display.drawRect(0, 0, 128, 128, ST77XX_WHITE);
  display.fillRect(4, 4, 38, 24, ST77XX_RED);
  display.fillRect(45, 4, 38, 24, ST77XX_GREEN);
  display.fillRect(86, 4, 38, 24, ST77XX_BLUE);
  display.setTextColor(ST77XX_WHITE);
  display.setTextSize(1);
  display.setCursor(5, 36); display.print("MD144 TEST / SLOW");
  display.setCursor(5, 50); display.print("OFFSET 0 / 32");
  display.setCursor(5, 64); display.print("RED GREEN BLUE");
  display.setCursor(5, 78); display.print("CS7 DC3 RST10");
  display.setCursor(5, 92); display.print("SCK4 MOSI6");
  display.drawLine(4, 110, 123, 110, ST77XX_YELLOW);
  display.drawLine(64, 105, 64, 123, ST77XX_CYAN);
}

void loop() {
  if (millis() - lastLog >= 2000) {
    lastLog = millis();
    Serial.printf("DisplayTest alive %lu ms; static software SPI test\n",
                  (unsigned long)millis());
  }
  delay(10);
}
