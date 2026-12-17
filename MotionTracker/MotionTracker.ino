#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <math.h>

// ESP32-C3 Super Mini; GPIO numbers, not physical header positions.
constexpr int TFT_SCK = 4, TFT_MOSI = 6, TFT_CS = 7;
constexpr int TFT_DC = 3, TFT_RST = 10;
constexpr int RADAR_RX = 20, RADAR_TX = 21;
constexpr uint32_t SCAN_MS = 500, DETAIL_TIMEOUT_MS = 2000;
// Local observations: still/empty energy <=23; walking median 157.
// Hysteresis and confirmation suppress background without changing the radar.
constexpr uint8_t MOTION_ON = 40, MOTION_OFF = 25;
constexpr uint32_t MOTION_CONFIRM_MS = 100, MOTION_HOLD_MS = 600;
class MD144Display : public Adafruit_ST7735 {
 public:
  using Adafruit_ST7735::Adafruit_ST7735;
  void usePanelOffset() {
    // Verified on this MD144_SPI_V04 at rotation 0.
    _colstart = _xstart = 0;
    _rowstart = _ystart = 32;
  }
};
MD144Display tft(TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 screen(128, 128);
HardwareSerial radar(1);

uint8_t packet[96];
size_t used = 0;
uint32_t lastByte = 0, lastFrame = 0, lastDetail = 0;
uint32_t lastScan = 0, lastDraw = 0, frameCount = 0;
uint32_t lastOpen = 0;
uint32_t receivedBytes = 0, lastDiagnostic = 0;
uint32_t lastPresence = 0, lastQuery = 0, candidateAt = 0, lastStrong = 0;
bool opened = false, haveDetail = false;
bool motionContact = false, candidate = false, queryMotionNext = false;
int presence = -1, motion = -1;
uint8_t staticEnergy = 0, moveEnergy = 0, staticBin = 0, moveBin = 0;
uint8_t shownStatic = 0, shownMove = 0;

void decodeFrame(size_t payloadLength) {
  const uint8_t control = packet[2], command = packet[3];
  const uint8_t *data = packet + 6;
  lastFrame = millis();
  ++frameCount;
  if (control == 0x80 && payloadLength >= 1) {
    if ((command == 0x01 || command == 0x81) && data[0] <= 1) {
      presence = data[0]; lastPresence = millis();
    }
    if ((command == 0x02 || command == 0x82) && data[0] <= 2) motion = data[0];
  }
  if (control == 0x08 && command == 0x01 && payloadLength >= 5) {
    staticEnergy = data[0]; staticBin = data[1];
    moveEnergy = data[2]; moveBin = data[3];
    lastDetail = millis();
    haveDetail = true;
    bool validRange = moveBin > 0 && moveBin <= 8;
    if (validRange && moveEnergy >= MOTION_ON) {
      if (!candidate) { candidate = true; candidateAt = lastDetail; }
      if (lastDetail - candidateAt >= MOTION_CONFIRM_MS) motionContact = true;
      lastStrong = lastDetail;
    } else {
      candidate = false;
      if (motionContact && validRange && moveEnergy >= MOTION_OFF) lastStrong = lastDetail;
    }
    if (motionContact && lastDetail - lastStrong > MOTION_HOLD_MS) motionContact = false;
    Serial.printf("%lu ms | static=%u range=%.1f m | move=%u range=%.1f m\n",
                  (unsigned long)lastDetail, staticEnergy, staticBin * 0.5f,
                  moveEnergy, moveBin * 0.5f);
  }
}

void queryStatus(uint8_t command) {
  uint8_t request[] = {0x53,0x59,0x80,command,0x00,0x01,0x0F,0,0x54,0x43};
  for (size_t i = 0; i < 7; ++i) request[7] += request[i];
  radar.write(request, sizeof(request));
}

// Length-based framing: payload may itself contain header/footer bytes.
// Invalid frames discard one byte and search again; no blocking reads.
void parseBuffered() {
  while (used >= 2) {
    if (packet[0] != 0x53 || packet[1] != 0x59) {
      memmove(packet, packet + 1, --used);
      continue;
    }
    if (used < 6) return;
    size_t length = (size_t(packet[4]) << 8) | packet[5];
    size_t total = length + 9;
    if (total > sizeof(packet)) {
      memmove(packet, packet + 1, --used);
      continue;
    }
    if (used < total) return;
    uint8_t sum = 0;
    for (size_t i = 0; i < total - 3; ++i) sum += packet[i];
    if (sum == packet[total - 3] && packet[total - 2] == 0x54 &&
        packet[total - 1] == 0x43) {
      decodeFrame(length);
      used -= total;
      memmove(packet, packet + total, used);
    } else {
      memmove(packet, packet + 1, --used);
    }
  }
}

void readRadar() {
  if (used && millis() - lastByte > 100) used = 0;
  while (radar.available()) {
    if (used == sizeof(packet)) { memmove(packet, packet + 1, --used); }
    packet[used++] = uint8_t(radar.read());
    ++receivedBytes;
    lastByte = millis();
    parseBuffered();
  }
}

void enableDetails() {
  // Enable reporting only; leave thresholds, timing and firmware unchanged.
  const uint8_t command[] = {0x53,0x59,0x08,0x00,0x00,0x01,0x01,0xB6,0x54,0x43};
  radar.write(command, sizeof(command));
  lastOpen = millis();
  opened = true;
}

void arc(int radius, uint16_t color) {
  for (int a = 30; a < 150; a += 3) {
    float a1 = a * PI / 180.0f, a2 = (a + 3) * PI / 180.0f;
    screen.drawLine(64 + cosf(a1) * radius, 102 - sinf(a1) * radius,
                    64 + cosf(a2) * radius, 102 - sinf(a2) * radius, color);
  }
}

void drawScreen(uint32_t now) {
  bool fresh = haveDetail && now - lastDetail < DETAIL_TIMEOUT_MS;
  if (now - lastScan >= SCAN_MS) {
    lastScan = now;
    // Separate echoes, NOT two independently identified people.
    shownStatic = fresh && presence == 1 && now - lastPresence < 6000 &&
                  staticEnergy > 0 && staticBin <= 8 ? staticBin : 0;
    shownMove = fresh && motionContact && moveBin <= 8 ? moveBin : 0;
  }
  screen.fillScreen(ST77XX_BLACK);
  screen.setTextWrap(false);
  screen.setTextSize(1);
  screen.setTextColor(ST77XX_GREEN);
  screen.setCursor(0, 0); screen.print("MOTION TRACKER");
  screen.setCursor(0, 12);
  if (!frameCount) screen.print("WAITING FOR RADAR");
  else if (now - lastFrame > 5000) screen.print("RADAR DATA TIMEOUT");
  else if (!fresh) screen.print("NO FRESH RANGE DATA");
  else screen.print(motionContact ? "MOTION DETECTED" : "NO MOTION");
  screen.setCursor(0, 23);
  screen.print("PRESENCE: ");
  if (presence < 0 || now - lastPresence >= 6000) screen.print("?");
  else screen.print(presence ? "YES" : "NO");
  for (int r = 16; r <= 80; r += 16) arc(r, 0x0200);
  screen.drawLine(64, 26, 64, 103, 0x0200);
  int sweep = 1 + ((now - lastScan) * 79 / SCAN_MS);
  arc(min(sweep, 80), ST77XX_GREEN);
  // Dots have a measured radius, but no measured bearing. Keep them on the
  // centre axis; do not invent left/right coordinates or additional targets.
  if (fresh && shownStatic) {
    screen.drawCircle(64, 102 - shownStatic * 8, 3, ST77XX_CYAN);
  }
  if (fresh && shownMove) {
    int y = 102 - shownMove * 8;
    screen.drawCircle(64, y, 7, 0x6300);
    screen.fillCircle(64, y, 4, ST77XX_YELLOW);
    screen.drawPixel(63, y - 1, ST77XX_WHITE);
  }
  screen.setCursor(0, 107); screen.setTextColor(ST77XX_CYAN);
  screen.print("STATIC ");
  if (fresh && shownStatic) { screen.print(shownStatic * 0.5f, 1); screen.print("m"); }
  else screen.print("--");
  screen.setCursor(0, 118); screen.setTextColor(ST77XX_YELLOW);
  screen.print("MOVE   ");
  if (fresh && shownMove) { screen.print(shownMove * 0.5f, 1); screen.print("m"); }
  else screen.print("--");
  tft.drawRGBBitmap(0, 0, screen.getBuffer(), 128, 128);
}

void setup() {
  Serial.begin(115200); // USB CDC enabled in board settings.
  radar.setRxBufferSize(4096);
  radar.begin(115200, SERIAL_8N1, RADAR_RX, RADAR_TX);
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_144GREENTAB);
  tft.setSPISpeed(4000000);
  tft.setRotation(0);
  tft.usePanelOffset();
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 42, 25, ST77XX_RED);
  tft.fillRect(42, 0, 43, 25, ST77XX_GREEN);
  tft.fillRect(85, 0, 43, 25, ST77XX_BLUE);
  tft.setCursor(0, 40); tft.setTextColor(ST77XX_WHITE);
  tft.print("DISPLAY TEST\n128 x 128\nMR24HPC1 / C3");
  delay(1200);
}

void loop() {
  readRadar();
  uint32_t now = millis();
  if (now - lastDiagnostic >= 2000) {
    lastDiagnostic = now;
    Serial.printf("DIAG uptime=%lu bytes=%lu frames=%lu detail=%s age=%lu ms presence=%d state=%d contact=%d\n",
                  (unsigned long)now, (unsigned long)receivedBytes,
                  (unsigned long)frameCount, haveDetail ? "yes" : "no",
                  (unsigned long)(haveDetail ? now - lastDetail : 0), presence, motion,
                  motionContact);
  }
  if (haveDetail && now - lastDetail >= DETAIL_TIMEOUT_MS) {
    motionContact = false; candidate = false;
  }
  if (now > 4000 && now - lastQuery >= 1000) {
    queryStatus(queryMotionNext ? 0x82 : 0x81);
    queryMotionNext = !queryMotionNext;
    lastQuery = now;
  }
  // Wait for radar boot; bounded retries if detailed output is unavailable.
  if ((!opened && now > 3000) ||
      (opened && !haveDetail && now - lastOpen > 10000 && now < 35000)) {
    enableDetails();
  }
  if (now - lastDraw >= 100) {
    lastDraw = now;
    drawScreen(now);
  }
}
