#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <Adafruit_PN532.h>

// WiFi Access Point credentials
const char* ap_ssid = "SmartLock-Reader";
const char* ap_password = "12345678";
// Webpage accessible at: http://192.168.4.1/

#define PN532_IRQ   (2)
#define PN532_RESET (3)

Adafruit_PN532 nfc(PN532_IRQ, PN532_RESET);
ESP8266WebServer server(80);

String lastUID = "No card detected";
String uidHistory[20]; // Store last 20 UIDs
int historyCount = 0;
unsigned long lastCardTime = 0;

void setup() {
  Serial.begin(115200);
  
  // Start Access Point
  WiFi.softAP(ap_ssid, ap_password);
  Serial.println("Access Point Started");
  Serial.print("IP Address: ");
  Serial.println(WiFi.softAPIP());
  
  // Initialize NFC
  Wire.begin(D2, D1);
  nfc.begin();
  
  uint32_t versiondata = nfc.getFirmwareVersion();
  if (!versiondata) {
    Serial.println("PN532 not found!");
    lastUID = "ERROR: PN532 not found!";
  } else {
    nfc.SAMConfig();
    Serial.println("PN532 Ready");
  }
  
  // Web server routes
  server.on("/", handleRoot);
  server.on("/uid", handleUID);
  server.on("/history", handleHistory);
  server.begin();
  Serial.println("Web server started");
}

void loop() {
  server.handleClient();
  
  uint8_t uid[7];
  uint8_t uidLength;
  
  boolean success = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 100);
  
  if (success) {
    String uidStr = "";
    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) uidStr += "0";
      uidStr += String(uid[i], HEX);
    }
    uidStr.toUpperCase();
    
    // Check if UID is different from last one
    if (lastUID != uidStr) {
      lastUID = uidStr;
      lastCardTime = millis();
      
      // Check if UID already exists in history
      bool alreadyExists = false;
      for (int i = 0; i < historyCount; i++) {
        if (uidHistory[i] == uidStr) {
          alreadyExists = true;
          break;
        }
      }
      
      // Only add if not already in history
      if (!alreadyExists) {
        // Shift history if full
        if (historyCount >= 20) {
          for (int i = 0; i < 19; i++) {
            uidHistory[i] = uidHistory[i + 1];
          }
          historyCount = 19;
        }
        uidHistory[historyCount++] = uidStr;
      }
      
      Serial.println("Card detected: " + uidStr);
    }
    delay(1000);
  }
  
  // Clear current UID after 5 seconds of no detection
  if (millis() - lastCardTime > 5000 && lastUID != "No card detected" && !lastUID.startsWith("ERROR")) {
    lastUID = "No card detected";
  }
}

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
      font-size: 24px;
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
      font-size: 16px;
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
      <p>Place your NFC card near the reader</p>
    </div>
    
    <div class="card current-scan">
      <h2>Current Scan</h2>
      <div id="uid">No card detected</div>
      <button class="copy-btn" id="mainCopyBtn" onclick="copyCurrentUID()">Copy UID</button>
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
          // Only update if history changed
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
        document.getElementById('status').textContent = 'UID copied to clipboard!';
        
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
    
    // Auto-refresh every 500ms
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
  server.send(200, "text/plain", lastUID);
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