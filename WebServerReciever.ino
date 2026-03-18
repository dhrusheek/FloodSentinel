#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <math.h>

#define LORA_SCK   18
#define LORA_MISO  19
#define LORA_MOSI  23
#define LORA_CS    5
#define LORA_RST   14
#define LORA_DIO0  26
#define LED_PIN    2

// ---------- WIFI ----------
const char* WIFI_SSID = "POCO F5";
const char* WIFI_PASS = "maheshbabu";

// ---------- SECURITY ----------
#define SECRET_KEY "FLOODKEY2026"

// ---------- SERVER ----------
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// ---------- RANGE MODEL ----------
static const float RSSI_AT_1M_DBM = -50.0f;
static const float PATH_LOSS_N    = 2.7f;
static const float EMA_ALPHA      = 0.25f;

static bool  emaInit = false;
static float rssiEma = -100.0f;

// ---------- LIVE MODE ----------
bool liveMode = false;

// ---------- XOR ----------
String xorEncrypt(String msg)
{
  String key = SECRET_KEY;
  for (int i = 0; i < msg.length(); i++)
    msg[i] ^= key[i % key.length()];
  return msg;
}

// ---------- HELPERS ----------
void blinkOnce(int ms = 120)
{
  digitalWrite(LED_PIN, HIGH);
  delay(ms);
  digitalWrite(LED_PIN, LOW);
}

float clampf(float x, float lo, float hi)
{
  if (x < lo) return lo;
  if (x > hi) return hi;
  return x;
}

float effectiveRssi(int rssiDbm, float snrDb)
{
  float penalty = (snrDb < 0.0f) ? (-snrDb * 0.8f) : 0.0f;
  return (float)rssiDbm - penalty;
}

float estimateDistance(float rssiEff)
{
  float exponent = (RSSI_AT_1M_DBM - rssiEff) / (10.0f * PATH_LOSS_N);
  return clampf(powf(10.0f, exponent), 0.1f, 10000.0f);
}

// ---------- SEND COMMAND TO SENDER ----------
void sendCommand(String cmd)
{
  String encrypted = xorEncrypt(cmd);

  LoRa.beginPacket();
  LoRa.print(encrypted);
  LoRa.endPacket();

  Serial.print("CMD SENT: ");
  Serial.println(cmd);
}

// ---------- PARSE / TOKENIZE MESSAGE ----------
// Break a string into tokens separated by spaces but keep quoted substrings intact
void tokenizeRespectQuotes(const String &s, std::vector<String> &outTokens) {
  outTokens.clear();
  int i = 0;
  int n = s.length();
  while (i < n) {
    // skip spaces
    while (i < n && isspace(s[i])) i++;
    if (i >= n) break;
    int start = i;
    bool inQuote = false;
    if (s[i] == '"') { inQuote = true; i++; start = i; // token content begins after opening quote
      // gather until next quote
      while (i < n && s[i] != '"') i++;
      outTokens.push_back(s.substring(start, i));
      i++; // skip closing quote
      continue;
    } else {
      // normal token - gather until space (but if token contains a quoted part, include it)
      while (i < n) {
        if (s[i] == '"') {
          // include quoted segment inside token
          i++; // skip quote
          while (i < n && s[i] != '"') i++;
          if (i < n) i++; // skip closing quote
        } else if (isspace(s[i])) {
          break;
        } else i++;
      }
      outTokens.push_back(s.substring(start, i));
      continue;
    }
  }
}

// Check if string represents a number (int or float)
bool isNumericString(const String &s) {
  if (s.length() == 0) return false;
  bool seenDecimal = false;
  int start = 0;
  if (s[0] == '+' || s[0] == '-') start = 1;
  for (int i = start; i < s.length(); ++i) {
    char c = s[i];
    if (c == '.') {
      if (seenDecimal) return false;
      seenDecimal = true;
      continue;
    }
    if (!isDigit(c)) return false;
  }
  return (start < s.length());
}

// Escape double quotes & backslashes for JSON strings
String jsonEscape(const String &s) {
  String out = "";
  for (int i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else {
      out += c;
    }
  }
  return out;
}

// Build JSON from a DATA / ALERT / ACK message string
String buildJsonFromMsg(const String &msg, int rssi, float distance) {
  String trimmed = msg;
  trimmed.trim();

  // Tokenize while preserving quoted parts (we want tokens like DATA, raw=123, status="abc def")
  std::vector<String> tokens;
  tokenizeRespectQuotes(trimmed, tokens);

  // Determine base type from first token (DATA/ALERT/ACK/other)
  String baseType = "";
  if (!tokens.empty()) {
    String t0 = tokens[0];
    t0.trim();
    t0.toUpperCase();
    if (t0 == "DATA" || t0 == "ALERT" || t0 == "ACK") baseType = t0;
    else baseType = "RAW";
  } else {
    baseType = "RAW";
  }

  // Prepare JSON
  String json = "{";
  // include type
  if (baseType == "ALERT") json += "\"type\":\"flood_alert\",";
  else if (baseType == "ACK") json += "\"type\":\"ack\",";
  else if (baseType == "DATA") json += "\"type\":\"live_data\",";
  else json += "\"type\":\"raw\",";
  // include link meta
  json += "\"rssi\":" + String(rssi) + ",";
  json += "\"distance\":" + String(distance, 2) + ",";

  // parse tokens into key/value pairs starting from index 1 (if token 0 was DATA/ALERT)
  int startIdx = 0;
  if (baseType == "DATA" || baseType == "ALERT" || baseType == "ACK") startIdx = 1;
  // We'll collect other fields and append them
  bool firstField = true; // we've already added rssi/distance so fields appended after them;
  // To avoid trailing commas, we'll append to a temp String and then concat
  String fields = "";
  for (int i = startIdx; i < (int)tokens.size(); ++i) {
    String tok = tokens[i];
    tok.trim();
    if (tok.length() == 0) continue;

    // If token contains '=' parse key/value
    int eq = tok.indexOf('=');
    if (eq < 0) {
      // no equals - treat as bare token: append as msg fragment
      String val = jsonEscape(tok);
      if (fields.length()) fields += ",";
      fields += "\"flag\":\"" + val + "\"";
      continue;
    }
    String key = tok.substring(0, eq);
    String val = tok.substring(eq + 1);

    // If val is quoted token (the tokenizer may have returned unquoted content for quoted tokens)
    // but we used tokenizer that preserves quoted content as a single token when quoted standalone.
    // For tokens like status="some text" tokenizer returns status="some text" as a single token
    // with the quotes removed only if it was the entire token. To be safe remove encapsulating quotes.
    val.trim();
    if (val.startsWith("\"") && val.endsWith("\"") && val.length() >= 2) {
      val = val.substring(1, val.length()-1);
    }

    // Special-case trailing commas left inside value - remove
    val.trim();

    // Determine numeric or string
    if (isNumericString(val)) {
      if (fields.length()) fields += ",";
      fields += "\"" + key + "\":" + val;
    } else {
      // escape
      String esc = jsonEscape(val);
      if (fields.length()) fields += ",";
      fields += "\"" + key + "\":\"" + esc + "\"";
    }
  }

  // add original message as raw (escaped)
  String escapedRaw = jsonEscape(trimmed);
  if (fields.length()) {
    json += fields + ",";
    json += "\"raw\":\"" + escapedRaw + "\"";
  } else {
    json += "\"raw\":\"" + escapedRaw + "\"";
  }

  json += "}";
  return json;
}

// ---------- WebSocket events ----------
void onWsEvent(AsyncWebSocket *server,
               AsyncWebSocketClient *client,
               AwsEventType type,
               void *arg,
               uint8_t *data,
               size_t len)
{
  if (type == WS_EVT_CONNECT)
  {
    Serial.printf("WS client %u connected\n", client->id());
  }

  if (type == WS_EVT_DATA)
  {
    String msg = "";

    for (size_t i = 0; i < len; i++)
      msg += (char)data[i];

    Serial.print("WS MSG: ");
    Serial.println(msg);

    if (msg == "LIVE_ON")
    {
      liveMode = true;
      sendCommand("LIVE_ON");
    }

    if (msg == "LIVE_OFF")
    {
      liveMode = false;
      sendCommand("LIVE_OFF");
    }
  }

  if (type == WS_EVT_DISCONNECT)
  {
    Serial.printf("WS client %u disconnected\n", client->id());
  }
}

// ---------- SETUP ----------
void setup()
{
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(115200);
  delay(1000);

  Serial.println("Receiver booting...");

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("WebSocket: ws://");
  Serial.print(WiFi.localIP());
  Serial.println("/ws");

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.begin();

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);

  LoRa.setPins(LORA_CS, LORA_RST, LORA_DIO0);

  if (!LoRa.begin(433E6))
  {
    Serial.println("LoRa init failed!");
    while (true)
    {
      blinkOnce(200);
      delay(200);
    }
  }

  LoRa.setSpreadingFactor(7);
  LoRa.setSignalBandwidth(125E3);
  LoRa.enableCrc();

  Serial.println("LoRa RX Ready");
}

// ---------- LOOP ----------
void loop()
{
  int packetSize = LoRa.parsePacket();

  if (!packetSize) return;

  String msg = "";

  while (LoRa.available())
    msg += (char)LoRa.read();

  int rssi = LoRa.packetRssi();
  float snr = LoRa.packetSnr();

  blinkOnce();

  float rssiEff = effectiveRssi(rssi, snr);

  if (!emaInit)
  {
    rssiEma = rssiEff;
    emaInit = true;
  }
  else
  {
    rssiEma = EMA_ALPHA * rssiEff + (1 - EMA_ALPHA) * rssiEma;
  }

  float dist = estimateDistance(rssiEma);

  Serial.println("RX RAW: " + msg);

  // If this is likely an encrypted command (i.e., doesn't look like DATA/ALERT/ACK),
  // attempt to decrypt and print — do not forward decrypted commands to web UI.
  String tmp = msg;
  tmp.trim();
  String upper = tmp;
  upper.toUpperCase();
  if (!(upper.startsWith("DATA") || upper.startsWith("ALERT") || upper.startsWith("ACK"))) {
    // attempt decrypt and see if it's command or ACK in plaintext
    String dec = xorEncrypt(msg); // symmetric: encrypt==decrypt
    String dupper = dec;
    dupper.toUpperCase();
    if (dupper.indexOf("LIVE_ON") >= 0 || dupper.indexOf("LIVE_OFF") >= 0 || dupper.indexOf("ACK") >= 0) {
      Serial.print("Received encrypted payload -> decrypted: ");
      Serial.println(dec);
      // We won't forward decrypted commands to UI, but we will build a JSON with type=cmd_rx for logging
      String json = "{";
      json += "\"type\":\"cmd_rx\",";
      json += "\"cmd\":\"" + jsonEscape(dec) + "\",";
      json += "\"rssi\":" + String(rssi) + ",";
      json += "\"distance\":" + String(dist, 2) + ",";
      json += "\"raw\":\"" + jsonEscape(msg) + "\"";
      json += "}";
      ws.textAll(json);
      ws.cleanupClients();
      return;
    }
    // else fall through and attempt to parse as plain DATA-like text
  }

  // Build JSON from msg and include rssi/distance
  String json = buildJsonFromMsg(msg, rssi, dist);

  // Forward to WebSocket clients
  ws.textAll(json);

  ws.cleanupClients();
}