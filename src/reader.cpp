#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <LCD-I2C.h>
#include <BearSSLHelpers.h>

// WiFi Access Point credentials
const char* ap_ssid = "SmartLock-Reader";
const char* ap_password = "12345678";
// Webpage accessible at: http://192.168.4.1/

Adafruit_PN532 nfc(-1, -1);
LCD_I2C lcd(0x27, 16, 2);

ESP8266WebServer server(80);

String lastUIDHash = "No card detected";
String uidHistory[20];
int historyCount = 0;
unsigned long lastCardTime = 0;
bool clearScreenFlag = false;

String calculateSHA256(String input);
void handleRoot();
void handleUID();
void handleHistory();

// ══════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n\n=== STARTUP ===");

  // 1. I2C
  Wire.begin(D2, D1);
  Serial.println("[1] Wire OK");

  // 2. LCD
  lcd.begin(&Wire);
  lcd.display();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Starting...");
  Serial.println("[2] LCD OK");

  // 3. WiFi AP
  WiFi.softAP(ap_ssid, ap_password);
  Serial.print("[3] AP IP: ");
  Serial.println(WiFi.softAPIP());

  // 4. PN532
  nfc.begin();
  delay(100);
  uint32_t versiondata = nfc.getFirmwareVersion();

  if (!versiondata) {
    Serial.println("[4] ERROR: PN532 not found!");
    lastUIDHash = "ERROR: PN532 not found!";
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("PN532 Error!");
    lcd.setCursor(0, 1);
    lcd.print("Check wiring");
  } else {
    nfc.SAMConfig();
    Serial.println("[4] PN532 OK");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Ready to scan");
    lcd.setCursor(0, 1);
    lcd.print("Scan your card");
  }

  // 5. Web server
  server.on("/", handleRoot);
  server.on("/uid", handleUID);
  server.on("/history", handleHistory);
  server.begin();
  Serial.println("[5] Web server OK");
  Serial.println("=== SETUP COMPLETE ===");
}

// ══════════════════════════════════════════════════════════
void loop() {
  server.handleClient();

  if (lastUIDHash.startsWith("ERROR"))
    return;

  uint8_t uid[7];
  uint8_t uidLength;

  boolean success = nfc.readPassiveTargetID(
      PN532_MIFARE_ISO14443A, uid, &uidLength, 100);

  if (success) {
    String uidRaw = "";
    for (uint8_t i = 0; i < uidLength; i++) {
      if (i > 0) uidRaw += ":";
      if (uid[i] < 0x10) uidRaw += "0";
      uidRaw += String(uid[i], HEX);
    }
    uidRaw.toUpperCase();

    String hash = calculateSHA256(uidRaw);

    bool known = false;
    for (int i = 0; i < historyCount; i++) {
      if (uidHistory[i] == hash) {
        known = true;
        break;
      }
    }

    lcd.clear();
    if (known) {
      Serial.println("Known card: " + hash);
      lcd.setCursor(0, 0);
      lcd.print("Card already");
      lcd.setCursor(0, 1);
      lcd.print("registered");
    } else {
      lastUIDHash = hash;

      if (historyCount >= 20) {
        for (int i = 0; i < 19; i++)
          uidHistory[i] = uidHistory[i + 1];
        historyCount = 19;
      }
      uidHistory[historyCount++] = hash;

      Serial.println("New card: " + hash);
      lcd.setCursor(0, 0);
      lcd.print("New card!");
      lcd.setCursor(0, 1);
      lcd.print(hash.substring(0, 16));
    }

    lastCardTime = millis();
    clearScreenFlag = true;
    delay(800);
  }

  if (clearScreenFlag && (millis() - lastCardTime > 5000)) {
    lastUIDHash = "No card detected";
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Ready to scan");
    lcd.setCursor(0, 1);
    lcd.print("Scan your card");
    clearScreenFlag = false;
  }
}

// ══════════════════════════════════════════════════════════
String calculateSHA256(String input) {
  br_sha256_context ctx;
  br_sha256_init(&ctx);
  br_sha256_update(&ctx, input.c_str(), input.length());
  uint8_t hash[32];
  br_sha256_out(&ctx, hash);

  String result = "";
  for (int i = 0; i < 32; i++) {
    if (hash[i] < 0x10) result += "0";
    result += String(hash[i], HEX);
  }
  result.toUpperCase();
  return result;
}

// ══════════════════════════════════════════════════════════
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <title>SmartLock NFC Reader</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta charset="UTF-8">
  <style>
    * {
      margin: 0;
      padding: 0;
      box-sizing: border-box;
    }
    body {
      font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
      background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
      min-height: 100vh;
      padding: 20px;
    }
    .container {
      max-width: 600px;
      margin: 0 auto;
    }
    .header {
      text-align: center;
      color: white;
      margin-bottom: 30px;
    }
    .header h1 {
      font-size: 32px;
      margin-bottom: 5px;
    }
    .header p {
      font-size: 14px;
      opacity: 0.9;
    }
    .card {
      background: white;
      border-radius: 15px;
      padding: 30px;
      box-shadow: 0 10px 30px rgba(0,0,0,0.2);
      margin-bottom: 20px;
    }
    .current-scan {
      text-align: center;
    }
    .current-scan h2 {
      color: #333;
      font-size: 18px;
      margin-bottom: 15px;
    }
    #uid {
      font-family: 'Courier New', monospace;
      font-size: 14px;
      font-weight: bold;
      color: #667eea;
      padding: 20px;
      background: #f0f4ff;
      border-radius: 10px;
      margin: 15px 0;
      word-break: break-all;
      min-height: 70px;
      display: flex;
      align-items: center;
      justify-content: center;
    }
    .copy-btn {
      background: #667eea;
      color: white;
      border: none;
      padding: 12px 30px;
      font-size: 16px;
      border-radius: 8px;
      cursor: pointer;
      transition: background 0.3s;
    }
    .copy-btn:hover {
      background: #5568d3;
    }
    .copy-btn.copied {
      background: #28a745;
    }
    .status {
      color: #28a745;
      margin-top: 15px;
      font-size: 14px;
      min-height: 20px;
    }
    .history-section h2 {
      color: #333;
      font-size: 18px;
      margin-bottom: 15px;
    }
    .history-list {
      max-height: 400px;
      overflow-y: auto;
    }
    .history-item {
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 15px;
      background: #f8f9fa;
      border-radius: 8px;
      margin-bottom: 10px;
      gap: 15px;
    }
    .history-uid {
      font-family: 'Courier New', monospace;
      font-size: 13px;
      color: #495057;
      font-weight: 600;
      flex: 1;
      word-break: break-all;
    }
    .history-copy-btn {
      background: #667eea;
      color: white;
      border: none;
      padding: 8px 16px;
      font-size: 14px;
      border-radius: 6px;
      cursor: pointer;
      transition: background 0.3s;
      white-space: nowrap;
      flex-shrink: 0;
    }
    .history-copy-btn:hover {
      background: #5568d3;
    }
    .history-copy-btn.copied {
      background: #28a745;
    }
    .empty-history {
      text-align: center;
      color: #999;
      padding: 30px;
      font-style: italic;
    }
    .history-list::-webkit-scrollbar {
      width: 8px;
    }
    .history-list::-webkit-scrollbar-track {
      background: #f1f1f1;
      border-radius: 10px;
    }
    .history-list::-webkit-scrollbar-thumb {
      background: #667eea;
      border-radius: 10px;
    }
  </style>
</head>
<body>
  <div class="container">
    <div class="header">
      <h1>SmartLock NFC Reader</h1>
      <p>SHA-256 protected</p>
    </div>

    <div class="card current-scan">
      <h2>Current Card (SHA-256)</h2>
      <div id="uid">No card detected</div>
      <button class="copy-btn" id="mainCopyBtn" onclick="copyCurrentUID()">Copy Hash</button>
      <div class="status" id="status"></div>
    </div>

    <div class="card history-section">
      <h2>Scan History</h2>
      <div class="history-list" id="history">
        <div class="empty-history">No cards scanned yet</div>
      </div>
    </div>
  </div>

  <script>
    let lastHistoryData = [];

    function updateUID() {
      fetch('/uid')
        .then(response => response.text())
        .then(data => {
          document.getElementById('uid').textContent = data;
        });
    }

    function updateHistory() {
      fetch('/history')
        .then(response => response.json())
        .then(data => {
          if (JSON.stringify(data) !== JSON.stringify(lastHistoryData)) {
            lastHistoryData = data;
            const historyDiv = document.getElementById('history');
            if (data.length === 0) {
              historyDiv.innerHTML = '<div class="empty-history">No cards scanned yet</div>';
            } else {
              historyDiv.innerHTML = '';
              for (let i = data.length - 1; i >= 0; i--) {
                const item = document.createElement('div');
                item.className = 'history-item';
                item.innerHTML = `
                  <span class="history-uid">${data[i]}</span>
                  <button class="history-copy-btn" onclick="copyHistoryUID('${data[i]}', this)">Copy</button>
                `;
                historyDiv.appendChild(item);
              }
            }
          }
        });
    }

    function copyCurrentUID() {
      const uid = document.getElementById('uid').textContent;
      const btn = document.getElementById('mainCopyBtn');

      if (uid !== 'No card detected' && !uid.startsWith('ERROR')) {
        copyToClipboard(uid, btn);
      }
    }

    function copyHistoryUID(uid, button) {
      copyToClipboard(uid, button);
    }

    function copyToClipboard(text, button) {
      const textArea = document.createElement('textarea');
      textArea.value = text;
      textArea.style.position = 'fixed';
      textArea.style.left = '-999999px';
      document.body.appendChild(textArea);
      textArea.select();

      try {
        document.execCommand('copy');

        const originalText = button.textContent;
        button.classList.add('copied');
        button.textContent = 'Copied!';
        document.getElementById('status').textContent = 'Hash copied to clipboard!';

        setTimeout(() => {
          button.classList.remove('copied');
          button.textContent = originalText;
          document.getElementById('status').textContent = '';
        }, 1500);

      } catch (err) {
        console.error('Copy failed:', err);
      }

      document.body.removeChild(textArea);
    }

    setInterval(() => {
      updateUID();
      updateHistory();
    }, 500);

    updateUID();
    updateHistory();
  </script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

void handleUID() {
  server.send(200, "text/plain", lastUIDHash);
}

void handleHistory() {
  String json = "[";
  for (int i = 0; i < historyCount; i++) {
    json += "\"" + uidHistory[i] + "\"";
    if (i < historyCount - 1) json += ",";
  }
  json += "]";
  server.send(200, "application/json", json);
}
