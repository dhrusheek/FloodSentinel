#include <Arduino.h>
#include <ArduTFLite.h>
#include <SPI.h>
#include <LoRa.h>
#include "model.h"

// ---------- LORA PINS ----------
#define LORA_SCK 18
#define LORA_MISO 19
#define LORA_MOSI 23
#define LORA_CS 5
#define LORA_RST 14
#define LORA_DIO0 26

// ---------- SENSOR ----------
#define SENSOR_PIN 34

// ---------- LED ----------
#define LED_PIN 2

// ---------- LORA ----------
#define LORA_FREQ 433E6

// ---------- ADC ----------
#define ADC_MIN 0
#define ADC_MAX 3000

// ---------- SCALER ----------
#define SCALER_MEAN 1462.115
#define SCALER_STD  1024.048

// ---------- CLASSES ----------
#define N_CLASSES   3
#define FLASH_CLASS 0
#define RAIN_CLASS  1
#define DRY_CLASS   2

const char* LABELS[N_CLASSES] = {
  "flash_flood",
  "rain_rising",
  "normal_dry"
};

// ---------- ARENA ----------
static const int TENSOR_ARENA_SIZE = 10 * 1024;
static byte tensorArena[TENSOR_ARENA_SIZE];

// ---------- STATE ----------
int      lastPrediction = -1;
int      lastRaw        = 0;
uint32_t lastSend       = 0;

#define ALERT_SEND_INTERVAL 5000UL
#define LIVE_SEND_INTERVAL  2000UL

// ---------- LIVE FEED / COMMANDS ----------
bool liveFeed = false;
#define SECRET_KEY "FLOODKEY2026"

// ============================================================
//  CONTACT & TREND DETECTION — TIGHTENED CONSTANTS
// ============================================================

#define CONTACT_THRESHOLD     1500   // value above which we consider sensor wet
#define CONTACT_CONFIRM_COUNT 3      // consecutive samples needed to confirm contact
#define SUBMERGED_THRESHOLD   2000   // value above which sensor is "submerged"

// NEW: how many samples above CONTACT_THRESHOLD must be seen
//      before ANY flash-flood alert is allowed.
//      At 500 ms/sample this is 8 × 500 ms = 4 seconds of sustained contact.
//      This completely kills the "contact jump → instant alert" problem.
#define CONTACT_SETTLE_SAMPLES 8

// Trend window: 6 samples = 3 seconds of history
#define TREND_WINDOW 6

// Minimum per-sample rise to count as "rising"
#define TREND_DELTA  5

// NEW: how many of the TREND_WINDOW consecutive pairs must show a TREND_DELTA
//      rise.  Old value was 2 (too loose).  Now set to TREND_WINDOW-1 = 5,
//      meaning virtually every step in the window must be rising.
#define TREND_RISE_REQUIRED (TREND_WINDOW - 1)

// NEW: how many consecutive loop() cycles the ML model must predict flash_flood
//      with sufficient confidence before we act on it.
//      4 × 500 ms = 2 seconds of sustained ML agreement.
#define ML_CONFIRM_CYCLES 4

// Minimum model confidence required for ML flash_flood
#define FLASH_CONF_THRESHOLD 0.80f

// NEW: rapid-rise threshold — raw jump in one sample.
//      Kept as a last-resort failsafe but ALSO gated by CONTACT_SETTLE_SAMPLES.
#define RAPID_RISE_DELTA 150

// ============================================================
//  RUNTIME STATE — contact settling & ML confirmation
// ============================================================
int rawHistory[TREND_WINDOW];
int rawHistoryIdx   = 0;
int rawHistoryCount = 0;

// How many consecutive samples the sensor has been above CONTACT_THRESHOLD
int contactSampleCount = 0;

// How many consecutive cycles ML has returned flash_flood with high confidence
int mlFlashConsecutive = 0;

// ---------- TINYML ----------
float normalizeSensor(int raw)
{
  return (raw - SCALER_MEAN) / SCALER_STD;
}

void blinkLED(int ms)
{
  digitalWrite(LED_PIN, HIGH);
  delay(ms);
  digitalWrite(LED_PIN, LOW);
}

int runInference(float input, float &score)
{
  if (!modelSetInput(input, 0)) {
    Serial.println("Input error");
    return -1;
  }
  if (!modelRunInference()) {
    Serial.println("Inference error");
    return -1;
  }

  int best = 0;
  score = modelGetOutput(0);
  for (int i = 1; i < N_CLASSES; i++) {
    float s = modelGetOutput(i);
    if (s > score) { score = s; best = i; }
  }
  return best;
}

// ---------- XOR encryption (symmetric) ----------
String xorEncrypt(const String &msg)
{
  String out = msg;
  const char *key = SECRET_KEY;
  size_t klen = strlen(key);
  for (size_t i = 0; i < out.length(); ++i)
    out[i] = out[i] ^ key[i % klen];
  return out;
}
String xorDecrypt(const String &msg) { return xorEncrypt(msg); }

// ---------- Utility ----------
int rawToPercent(int raw)
{
  long p = map(raw, ADC_MIN, ADC_MAX, 0, 100);
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  return (int)p;
}

// ---------- History helpers ----------
void pushRawHistory(int raw)
{
  rawHistory[rawHistoryIdx] = raw;
  rawHistoryIdx = (rawHistoryIdx + 1) % TREND_WINDOW;
  if (rawHistoryCount < TREND_WINDOW) rawHistoryCount++;
}

// Update contactSampleCount each loop cycle
void updateContactState(int raw)
{
  if (raw >= CONTACT_THRESHOLD)
    contactSampleCount++;
  else
    contactSampleCount = 0;   // reset fully on dry reading
}

// Is the sensor past its initial-contact settling window?
bool contactSettled()
{
  return contactSampleCount >= CONTACT_SETTLE_SAMPLES;
}

bool confirmWaterContact()
{
  if (rawHistoryCount < CONTACT_CONFIRM_COUNT) return false;
  int cnt = 0;
  int idx = rawHistoryIdx;
  for (int i = 0; i < CONTACT_CONFIRM_COUNT; ++i) {
    idx = (idx - 1 + TREND_WINDOW) % TREND_WINDOW;
    if (rawHistory[idx] >= CONTACT_THRESHOLD) cnt++;
  }
  return (cnt >= CONTACT_CONFIRM_COUNT);
}

// TIGHTENED trend detection:
//   • Every sample in the window must be >= SUBMERGED_THRESHOLD
//   • At least TREND_RISE_REQUIRED consecutive pairs must rise by TREND_DELTA
//   • Contact must be settled (no initial-jump false triggers)
bool detectRisingTrendNearSubmerged()
{
  if (rawHistoryCount < TREND_WINDOW) return false;
  if (!contactSettled())              return false;   // ← key gate

  // All samples in window must be above SUBMERGED_THRESHOLD
  for (int i = 0; i < TREND_WINDOW; ++i) {
    if (rawHistory[i] < SUBMERGED_THRESHOLD) return false;
  }

  // Count consecutive rising pairs (oldest → newest)
  int rises = 0;
  for (int i = 1; i < TREND_WINDOW; ++i) {
    int aIdx = (rawHistoryIdx - 1 - i       + TREND_WINDOW) % TREND_WINDOW;
    int bIdx = (rawHistoryIdx - 1 - (i - 1) + TREND_WINDOW) % TREND_WINDOW;
    int a = rawHistory[aIdx];
    int b = rawHistory[bIdx];
    if (b - a >= TREND_DELTA) rises++;
  }
  return (rises >= TREND_RISE_REQUIRED);
}

// ---------- Human-readable status ----------
void interpretStatus(int pred, float score, bool waterContact,
                     bool trendFlash, bool rapidRise, int raw,
                     char *out, size_t outLen)
{
  if (waterContact && raw >= SUBMERGED_THRESHOLD) {
    snprintf(out, outLen, "Sensor submerged");
    return;
  }
  if (rapidRise) {
    if (score >= FLASH_CONF_THRESHOLD && pred == FLASH_CLASS)
      snprintf(out, outLen, "Flood - model + rapid rise");
    else
      snprintf(out, outLen, "Flood likely - rapid rise");
    return;
  }
  if (trendFlash) {
    snprintf(out, outLen, "Rising - possible flood");
    return;
  }
  if (pred == FLASH_CLASS) {
    if (score >= FLASH_CONF_THRESHOLD)
      snprintf(out, outLen, "Flood - model high confidence");
    else
      snprintf(out, outLen, "Possible flood - low confidence");
    return;
  }
  if (pred == RAIN_CLASS) {
    snprintf(out, outLen, waterContact ? "Wet - rain accumulating" : "Wet - light rain");
    return;
  }
  if (!waterContact && raw < CONTACT_THRESHOLD)
    snprintf(out, outLen, "Dry");
  else
    snprintf(out, outLen, "Uncertain");
}

// ---------- LoRa send ----------
void sendFlashFlood(float score, int raw, bool waterContact, const char *status)
{
  uint32_t now = millis();
  if (now - lastSend < ALERT_SEND_INTERVAL) return;
  lastSend = now;

  char msg[200];
  int pct = rawToPercent(raw);
  snprintf(msg, sizeof(msg),
           "ALERT flash_flood raw=%d pct=%d score=%.2f water_contact=%d status=\"%s\" t=%lu",
           raw, pct, score, waterContact ? 1 : 0, status, (unsigned long)now);

  Serial.println(msg);
  LoRa.beginPacket();
  LoRa.print(msg);
  LoRa.endPacket();
  blinkLED(150);
}

void sendLiveData(int raw, const char *classification,
                  float score, bool waterContact, const char *status)
{
  static uint32_t lastLiveSend = 0;
  uint32_t now = millis();
  if (now - lastLiveSend < LIVE_SEND_INTERVAL) return;
  lastLiveSend = now;

  int pct = rawToPercent(raw);
  char msg[260];
  snprintf(msg, sizeof(msg),
           "DATA raw=%d pct=%d class=%s score=%.2f contact=%d status=\"%s\" t=%lu",
           raw, pct, classification, score, waterContact ? 1 : 0,
           status, (unsigned long)now);

  Serial.print("Live: ");
  Serial.println(msg);
  LoRa.beginPacket();
  LoRa.print(msg);
  LoRa.endPacket();
}

// ---------- LoRa receive ----------
void checkCommands()
{
  int packetSize = LoRa.parsePacket();
  if (!packetSize) return;

  String incoming = "";
  while (LoRa.available())
    incoming += (char)LoRa.read();

  Serial.print("Raw RX (len="); Serial.print(incoming.length()); Serial.print("): ");
  Serial.println(incoming);

  Serial.print("Raw RX hex: ");
  for (size_t i = 0; i < incoming.length(); ++i) {
    uint8_t b = (uint8_t)incoming[i];
    if (b < 16) Serial.print('0');
    Serial.print(b, HEX);
    Serial.print(' ');
  }
  Serial.println();

  String plain = incoming; plain.trim();
  String dec   = xorDecrypt(plain); dec.trim();
  String upPlain = plain; upPlain.toUpperCase();
  String upDec   = dec;   upDec.toUpperCase();

  Serial.print("Cmd RX plain: '"); Serial.print(plain); Serial.println("'");
  Serial.print("Cmd RX dec  : '"); Serial.print(dec);   Serial.println("'");

  if (upPlain.indexOf("LIVE_ON") >= 0 || upDec.indexOf("LIVE_ON") >= 0) {
    liveFeed = true;
    Serial.println("LIVE MODE ENABLED (by remote)");
    LoRa.beginPacket(); LoRa.print("ACK LIVE_ON"); LoRa.endPacket();
    return;
  }
  if (upPlain.indexOf("LIVE_OFF") >= 0 || upDec.indexOf("LIVE_OFF") >= 0) {
    liveFeed = false;
    Serial.println("LIVE MODE DISABLED (by remote)");
    LoRa.beginPacket(); LoRa.print("ACK LIVE_OFF"); LoRa.endPacket();
    return;
  }
  Serial.println("Unknown or unsupported command received");
}

// ---------- SETUP ----------
void setup()
{
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  analogReadResolution(12);
  pinMode(SENSOR_PIN, INPUT);

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);
  LoRa.setPins(LORA_CS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println("LoRa init failed");
    while (true) yield();
  }
  LoRa.enableCrc();
  Serial.println("LoRa Ready");

  if (!modelInit(model, tensorArena, TENSOR_ARENA_SIZE)) {
    Serial.println("Model init failed");
    while (1) yield();
  }
  Serial.println("TinyML Model Ready");

  rawHistoryIdx   = 0;
  rawHistoryCount = 0;
  for (int i = 0; i < TREND_WINDOW; ++i) rawHistory[i] = 0;

  contactSampleCount   = 0;
  mlFlashConsecutive   = 0;
  lastSend             = 0;
}

// ---------- LOOP ----------
void loop()
{
  checkCommands();

  // 1. Read sensor
  int raw = analogRead(SENSOR_PIN);
  pushRawHistory(raw);

  // 2. Update contact settling counter BEFORE any decision
  updateContactState(raw);

  // 3. Normalize + inference
  float scaled = normalizeSensor(raw);
  float score  = 0.0f;
  int   pred   = runInference(scaled, score);

  if (pred < 0) {
    delay(200);
    return;
  }

  // Log class changes
  if (pred != lastPrediction) {
    Serial.print("RAW="); Serial.print(raw);
    Serial.print(" | class="); Serial.print(LABELS[pred]);
    Serial.print(" | score="); Serial.println(score, 4);
  }

  // 4. Confirm water contact
  bool waterContact = confirmWaterContact();

  // ── ML FLASH: requires sustained consecutive agreement AND settled contact ──
  // The counter resets the moment confidence drops or contact isn't settled.
  if (pred == FLASH_CLASS && score >= FLASH_CONF_THRESHOLD && contactSettled())
    mlFlashConsecutive++;
  else
    mlFlashConsecutive = 0;

  bool mlFlash = (mlFlashConsecutive >= ML_CONFIRM_CYCLES);
  if (mlFlash)
    Serial.println("ML flash_flood confirmed (sustained high-confidence + settled contact)");

  // ── TREND FLASH: already gated inside detectRisingTrendNearSubmerged() ──
  bool trendFlash = detectRisingTrendNearSubmerged();
  if (trendFlash)
    Serial.println("Trend-based flash_flood confirmed (all-submerged window + rising + settled)");

  // ── RAPID RISE FAILSAFE: gated by settled contact ──
  // Prevents the initial jump (dry → wet) from firing this.
  bool rapidRise = false;
  if (contactSettled() && raw > lastRaw + RAPID_RISE_DELTA) {
    rapidRise = true;
    Serial.println("RAPID WATER RISE FAILSAFE");
  }

  // 5. Build human-readable status
  char statusBuf[64];
  interpretStatus(pred, score, waterContact, trendFlash, rapidRise,
                  raw, statusBuf, sizeof(statusBuf));

  // 6. Fire alert only when at least one confirmed trigger is active
  if (mlFlash || trendFlash || rapidRise) {
    sendFlashFlood(score, raw, waterContact, statusBuf);
  }

  // 7. Live feed
  if (liveFeed)
    sendLiveData(raw, LABELS[pred], score, waterContact, statusBuf);

  lastPrediction = pred;
  lastRaw        = raw;

  delay(500);
}