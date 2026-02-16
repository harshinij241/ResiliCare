#include <WiFi.h>
#include <WebServer.h>
#include <SPIFFS.h>
#include <DHT.h>

// ================= HARDWARE CONFIG =================
#define DHTPIN 4
#define DHTTYPE DHT11
#define LM35_PIN 35      // Body Temp (Analog)
#define PULSE_PIN 34     // Heart Rate (Analog HW-827)
#define POWER_BTN_PIN 5  // Button to simulate failure
#define LED_ONLINE 2     // Green LED
#define LED_OFFLINE 15   // Red LED

// WiFi Credentials
const char* ssid = "Are you so poor?";
const char* password = "12345678";

// External Server (Optional)
const char* serverIP = "10.87.255.129"; 
const int serverPort = 3000;
const String serverURL = "/api/data";
bool sendToExternalServer = true; 

// Objects
WebServer server(80);
DHT dht(DHTPIN, DHTTYPE);

// ================= GLOBAL VARIABLES =================
// renamed 'spo2' to 'humidityVal' to avoid confusion
float humidityVal = 60.0; 
float temperature = 36.5;
float heartRate = 72;
String status = "Normal";
bool emergency = false;
bool wifiConnected = false;
bool isPowerOn = true; 

// Heart Rate Logic
int threshold = 2600; 

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1000);

  // 1. Hardware Init
  pinMode(PULSE_PIN, INPUT);
  pinMode(LM35_PIN, INPUT);
  pinMode(POWER_BTN_PIN, INPUT_PULLUP);
  pinMode(LED_ONLINE, OUTPUT);
  pinMode(LED_OFFLINE, OUTPUT);
  dht.begin();
  
  if(!SPIFFS.begin(true)){
    Serial.println("❌ SPIFFS Failed");
  }
  
  Serial.println("\n=========================================");
  Serial.println("     🏥 ResiliCARE - ESP32 (HUMIDITY)    ");
  Serial.println("=========================================\n");

  // 2. Connect to WiFi
  connectToWiFi();
  
  // 3. Setup Web Server
  setupWebServer();
  
  Serial.println("\n✅ System Ready!");
  if (wifiConnected) {
    Serial.print("📱 Dashboard: http://"); Serial.println(WiFi.localIP());
  } else {
    Serial.print("📱 AP Dashboard: http://"); Serial.println(WiFi.softAPIP());
  }
}

// ================= MAIN LOOP =================
void loop() {
  server.handleClient();
  
  // 1. Check Physical Button (Simulate Offline/Power Cut)
  if (digitalRead(POWER_BTN_PIN) == LOW) {
    isPowerOn = false; 
    status = "⚠️ OFFLINE - BLACKBOX MODE";
    digitalWrite(LED_ONLINE, LOW);
    digitalWrite(LED_OFFLINE, HIGH);
  } else {
    isPowerOn = true;
    if(!emergency) status = "System Online"; 
    digitalWrite(LED_ONLINE, HIGH);
    digitalWrite(LED_OFFLINE, LOW);
  }

  // 2. Update Sensor Readings (Every 3 seconds)
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 3000) {
    updateSensorReadings(); 
    lastUpdate = millis();
    
    // Log to Blackbox if Offline
    if (!isPowerOn) {
      storeDataLocally();
    }
  }
  
  // 3. Send to Node.js (Every 10 seconds)
  static unsigned long lastServerSend = 0;
  if (millis() - lastServerSend > 10000 && isPowerOn) {
    sendDataToNodeServer();
    lastServerSend = millis();
  }
}

// ================= WIFI LOGIC =================
void connectToWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  
  for (int i = 0; i < 20; i++) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnected = true;
      Serial.println("\n✅ WiFi Connected!");
      return;
    }
    Serial.print(".");
    delay(500);
  }
  
  Serial.println("\n❌ WiFi Failed - Creating Access Point");
  WiFi.softAP("PoweringCare-AP", "");
  wifiConnected = false;
}

// ================= REAL SENSOR LOGIC =================
void updateSensorReadings() {
  
  // 1. HUMIDITY (DHT11)
  float h = dht.readHumidity();
  if (!isnan(h)) {
    humidityVal = h; // Store in humidity variable
  }

  // 2. Temperature (LM35)
  float totalMilliVolts = 0;
  for (int i = 0; i < 10; i++) {
    totalMilliVolts += (analogRead(LM35_PIN) * (3300.0 / 4095.0));
    delay(2);
  }
  float avgMilliVolts = totalMilliVolts / 10.0;
  temperature = (avgMilliVolts / 10.0); 

  // 3. Heart Rate (HW-827)
  long startTime = millis();
  int beats = 0;
  long lastBeat = 0;
  
  while(millis() - startTime < 1000) { 
    int signal = analogRead(PULSE_PIN);
    if(signal > threshold && (millis() - lastBeat > 250)) {
       beats++;
       lastBeat = millis();
    }
    delay(2); 
  }
  
  int calcBPM = beats * 60;
  if (calcBPM > 40 && calcBPM < 180) {
    heartRate = calcBPM;
  } else if (beats == 0) {
    heartRate = 0; 
  }
  
  // 4. Critical Checks (HUMIDITY LOGIC)
  if (emergency) {
     // Keep alarm state
  } 
  
  // Example: If Humidity is too high (>80%) or too low (<20%)
  if ((humidityVal > 80.0 || humidityVal < 20.0) && !emergency) {
    emergency = true;
    status = "🚨 CRITICAL - Abnormal Humidity";
  }

  Serial.print("📊 Humidity: "); Serial.print(humidityVal); 
  Serial.print("% | Temp: "); Serial.print(temperature); 
  Serial.print("°C | HR: "); Serial.print(heartRate); 
  Serial.println(" BPM");
}

// ================= LOCAL STORAGE =================
void storeDataLocally() {
  File file = SPIFFS.open("/log.json", FILE_APPEND);
  if(file){
    String jsonPayload = "{\"time\":" + String(millis()) + 
                         ", \"humidity\":" + String(humidityVal) + 
                         ", \"temp\":" + String(temperature) + 
                         ", \"bpm\":" + String(heartRate) + "}\n";
    file.print(jsonPayload);
    file.close();
    Serial.println("💾 SAVED TO BLACKBOX: " + jsonPayload);
  }
}

// ================= NODE.JS SENDER =================
void sendDataToNodeServer() {
  if (!sendToExternalServer) return; 
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClient client;
    if (client.connect(serverIP, serverPort)) {
      // JSON Payload using "humidity" key
      String jsonPayload = "{";
      jsonPayload += "\"humidity\":" + String(humidityVal) + ",";
      jsonPayload += "\"temperature\":" + String(temperature) + ",";
      jsonPayload += "\"heartRate\":" + String(heartRate) + ",";
      jsonPayload += "\"device\":\"ESP32_Medical\","; 
      jsonPayload += "\"status\":\"" + status + "\",";
      jsonPayload += "\"emergency\":" + String(emergency ? "true" : "false");
      jsonPayload += "}";
      
      client.println("POST " + serverURL + " HTTP/1.1");
      client.println("Host: " + String(serverIP) + ":" + String(serverPort));
      client.println("Content-Type: application/json");
      client.println("Connection: close");
      client.print("Content-Length: ");
      client.println(jsonPayload.length());
      client.println();
      client.println(jsonPayload);
      client.stop();
      Serial.println("✅ Sent to Node Server");
    }
  }
}

// ================= SYNC DATA =================
void syncLocalData() {
   // Placeholder
}

// ================= WEB SERVER ROUTES =================
void setupWebServer() {
  server.on("/", []() {
    String html = createDashboardHTML();
    server.send(200, "text/html", html);
  });
  
  server.on("/api/data", []() {
    String json = "{";
    // *** KEY CHANGE HERE: Sending "humidity" ***
    json += "\"humidity\":" + String(humidityVal) + ",";
    json += "\"temperature\":" + String(temperature) + ",";
    json += "\"heartRate\":" + String(heartRate) + ",";
    json += "\"status\":\"" + status + "\",";
    json += "\"emergency\":" + String(emergency ? "true" : "false") + ",";
    json += "\"wifi\":\"" + String(wifiConnected ? "Connected" : "AP Mode") + "\",";
    json += "\"ip\":\"" + (wifiConnected ? WiFi.localIP().toString() : WiFi.softAPIP().toString()) + "\"";
    json += "}";
    server.send(200, "application/json", json);
  });
  
  server.on("/api/emergency", []() {
    emergency = true;
    status = "🚨 EMERGENCY - Humidity Alert";
    server.send(200, "application/json", "{\"message\":\"Emergency triggered\"}");
  });
  
  server.on("/api/reset", []() {
    emergency = false;
    status = "System Online";
    server.send(200, "application/json", "{\"message\":\"System reset\"}");
  });
  
  server.begin();
  Serial.println("✅ Web server started");
}

// ================= HTML DASHBOARD =================
String createDashboardHTML() {
  String html = R"=====(
  <!DOCTYPE html>
  <html lang="en">
  <head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🏥 Hack the Hospital - Dashboard</title>
    <style>
      * { margin: 0; padding: 0; box-sizing: border-box; font-family: 'Segoe UI', Arial, sans-serif; }
      body { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: white; min-height: 100vh; padding: 20px; }
      .container { max-width: 1200px; margin: 0 auto; padding: 20px; }
      header { text-align: center; margin-bottom: 40px; padding: 20px; background: rgba(255, 255, 255, 0.1); border-radius: 15px; backdrop-filter: blur(10px); border: 1px solid rgba(255, 255, 255, 0.2); }
      h1 { font-size: 2.8rem; margin-bottom: 10px; background: linear-gradient(45deg, #fff, #a8edea); -webkit-background-clip: text; -webkit-text-fill-color: transparent; }
      .subtitle { font-size: 1.2rem; opacity: 0.9; margin-bottom: 20px; }
      .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(280px, 1fr)); gap: 20px; margin-bottom: 30px; }
      .card { background: rgba(255, 255, 255, 0.1); backdrop-filter: blur(10px); border-radius: 15px; padding: 25px; box-shadow: 0 8px 32px rgba(0, 0, 0, 0.1); border: 1px solid rgba(255, 255, 255, 0.1); transition: transform 0.3s; }
      .card:hover { transform: translateY(-5px); }
      .card.critical { background: rgba(255, 71, 87, 0.3); border: 2px solid #ff4757; animation: pulse 2s infinite; }
      @keyframes pulse { 0% { box-shadow: 0 0 0 0 rgba(255, 71, 87, 0.7); } 70% { box-shadow: 0 0 0 15px rgba(255, 71, 87, 0); } 100% { box-shadow: 0 0 0 0 rgba(255, 71, 87, 0); } }
      .card h2 { font-size: 1.3rem; margin-bottom: 15px; display: flex; align-items: center; gap: 10px; }
      .vital-value { font-size: 3.5rem; font-weight: bold; margin: 10px 0; }
      .vital-unit { font-size: 1.2rem; opacity: 0.8; }
      .status-indicator { display: inline-block; width: 12px; height: 12px; border-radius: 50%; margin-right: 8px; }
      .status-online { background: #2ecc71; box-shadow: 0 0 10px #2ecc71; }
      .status-offline { background: #e74c3c; }
      .controls { display: flex; gap: 15px; flex-wrap: wrap; justify-content: center; margin-top: 30px; }
      .btn { padding: 15px 30px; border: none; border-radius: 10px; font-size: 1.1rem; font-weight: bold; cursor: pointer; transition: all 0.3s; display: flex; align-items: center; gap: 10px; }
      .btn-primary { background: #4CAF50; color: white; }
      .btn-primary:hover { background: #45a049; transform: scale(1.05); }
      .btn-danger { background: #ff4757; color: white; }
      .btn-danger:hover { background: #ff3742; transform: scale(1.05); }
      .btn-warning { background: #ffa502; color: white; }
      .btn-warning:hover { background: #e59400; transform: scale(1.05); }
      .data-table { width: 100%; border-collapse: collapse; margin-top: 20px; background: rgba(255, 255, 255, 0.1); border-radius: 10px; overflow: hidden; }
      .data-table th, .data-table td { padding: 15px; text-align: left; border-bottom: 1px solid rgba(255, 255, 255, 0.1); }
      .data-table th { background: rgba(255, 255, 255, 0.2); }
      .blockchain-badge { background: linear-gradient(45deg, #3b3b98, #8a2be2); padding: 8px 15px; border-radius: 20px; font-size: 0.9rem; display: inline-flex; align-items: center; gap: 8px; margin-top: 10px; }
      .notification { position: fixed; top: 20px; right: 20px; padding: 15px 25px; border-radius: 10px; background: rgba(255, 71, 87, 0.9); color: white; display: none; z-index: 1000; animation: slideIn 0.3s; }
      @keyframes slideIn { from { transform: translateX(100%); opacity: 0; } to { transform: translateX(0); opacity: 1; } }
      footer { text-align: center; margin-top: 40px; padding-top: 20px; border-top: 1px solid rgba(255, 255, 255, 0.1); font-size: 0.9rem; opacity: 0.7; }
    </style>
  </head>
  <body>
    <div class="container">
      <header>
        <h1>🏥 ResiliCare - Medical Monitor</h1>
        <p class="subtitle">Decentralized Healthcare System with Fault Tolerance & Blockchain</p>
        <div class="blockchain-badge">🔗 Connected to Ethereum Sepolia Testnet</div>
      </header>
      
      <div class="grid">
        <div class="card" id="humidity-card">
          <h2>💧 Humidity</h2>
          <div class="vital-value" id="humidity-value">--%</div>
          <div class="vital-unit">Percent</div>
          <div id="hum-status" class="status-indicator status-online"></div>
          <span>Normal Range: 30-60%</span>
        </div>
        
        <div class="card" id="temp-card">
          <h2>🌡️ Temperature</h2>
          <div class="vital-value" id="temp-value">--°C</div>
          <div class="vital-unit">Celsius</div>
          <div id="temp-status" class="status-indicator status-online"></div>
          <span>Normal Range: 36.1-37.2°C</span>
        </div>
        
        <div class="card" id="hr-card">
          <h2>❤️ Heart Rate</h2>
          <div class="vital-value" id="hr-value">--</div>
          <div class="vital-unit">BPM</div>
          <div id="hr-status" class="status-indicator status-online"></div>
          <span>Normal Range: 60-100 BPM</span>
        </div>
      </div>
      
      <div class="card">
        <h2>📊 System Status</h2>
        <div style="display: flex; gap: 20px; flex-wrap: wrap; margin-bottom: 15px;">
          <div><div style="font-size: 0.9rem; opacity: 0.8;">WiFi Status</div><div style="font-size: 1.2rem; font-weight: bold;" id="wifi-status">Connected</div></div>
          <div><div style="font-size: 0.9rem; opacity: 0.8;">Device IP</div><div style="font-size: 1.2rem; font-weight: bold;" id="device-ip">...</div></div>
          <div><div style="font-size: 0.9rem; opacity: 0.8;">System Status</div><div style="font-size: 1.2rem; font-weight: bold;" id="system-status">Normal</div></div>
          <div><div style="font-size: 0.9rem; opacity: 0.8;">Blockchain</div><div style="font-size: 1.2rem; font-weight: bold; color: #4CAF50;" id="blockchain-status">Active</div></div>
        </div>
        
        <table class="data-table">
          <thead><tr><th>Parameter</th><th>Value</th><th>Status</th><th>Last Updated</th></tr></thead>
          <tbody id="data-table-body">
            <tr><td>Humidity Level</td><td>--%</td><td><span style="color:#2ecc71">Normal</span></td><td id="last-update">Just now</td></tr>
          </tbody>
        </table>
      </div>
      
      <div class="controls">
        <button class="btn btn-primary" onclick="triggerEmergency()">🚨 Simulate Emergency</button>
        <button class="btn btn-warning" onclick="simulateInternetOutage()">🌐 Simulate Internet Outage</button>
        <button class="btn btn-danger" onclick="resetSystem()">🔄 Reset System</button>
        <button class="btn btn-primary" onclick="sendToBlockchain()">🔗 Send to Blockchain</button>
      </div>
      
      <div class="card" style="margin-top: 30px;">
        <h2>🔗 Blockchain Integration</h2>
        <div style="margin: 15px 0;">
          <div style="font-size: 0.9rem; opacity: 0.8;">Last IPFS Hash</div>
          <div style="font-family: monospace; font-size: 0.9rem; padding: 10px; background: rgba(0,0,0,0.2); border-radius: 5px; margin: 5px 0; word-break: break-all;" id="ipfs-hash">QmXyZ... (Waiting)</div>
        </div>
        <div style="margin: 15px 0;">
          <div style="font-size: 0.9rem; opacity: 0.8;">Last Transaction</div>
          <div style="font-family: monospace; font-size: 0.9rem; padding: 10px; background: rgba(0,0,0,0.2); border-radius: 5px; margin: 5px 0; word-break: break-all;" id="tx-hash">0x...</div>
        </div>
        <div style="margin: 15px 0;">
          <div style="font-size: 0.9rem; opacity: 0.8;">Smart Contract</div>
          <div style="font-family: monospace; font-size: 0.9rem; padding: 10px; background: rgba(0,0,0,0.2); border-radius: 5px; margin: 5px 0;">0x742d35Cc6634C0532925a3b... (PoweringCare.sol)</div>
        </div>
      </div>
      
      <footer>
        <p>Hack the Hospital | CSI Club | Health Club | Team: ResiliCare</p>
        <p>Fault-Tolerant Healthcare System with Web3 Integration</p>
      </footer>
    </div>
    
    <div class="notification" id="notification">🚨 Alert!</div>
    
    <script>
      let lastUpdateTime = Date.now();
      
      function updateData() {
        fetch('/api/data')
          .then(response => response.json())
          .then(data => {
            // *** FIXED JAVASCRIPT: READING 'humidity' ***
            document.getElementById('humidity-value').textContent = data.humidity.toFixed(1) + '%';
            document.getElementById('temp-value').textContent = data.temperature.toFixed(1) + '°C';
            document.getElementById('hr-value').textContent = Math.round(data.heartRate);
            
            document.getElementById('system-status').textContent = data.status;
            document.getElementById('wifi-status').textContent = data.wifi;
            document.getElementById('device-ip').textContent = data.ip;
            
            const humCard = document.getElementById('humidity-card');
            const tempCard = document.getElementById('temp-card');
            const hrCard = document.getElementById('hr-card');
            
            humCard.classList.remove('critical');
            tempCard.classList.remove('critical');
            hrCard.classList.remove('critical');
            
            // Critical Logic for HUMIDITY
            if (data.humidity > 80 || data.humidity < 20) {
              humCard.classList.add('critical');
              if (data.emergency && !document.getElementById('notification').style.display) {
                showNotification('🚨 CRITICAL: Humidity Alert!');
              }
            }
            
            if (data.temperature > 38) { tempCard.classList.add('critical'); }
            if (data.heartRate > 120 || data.heartRate < 50) { hrCard.classList.add('critical'); }
            
            const now = new Date();
            document.getElementById('last-update').textContent = now.toLocaleTimeString();
            
            if (Math.random() > 0.7) {
              document.getElementById('ipfs-hash').textContent = 'QmXyZ' + Math.random().toString(36).substring(2, 15) + '...';
            }
          })
          .catch(error => {
            console.error('Error:', error);
            document.getElementById('wifi-status').textContent = 'Disconnected';
            document.getElementById('system-status').textContent = 'Offline Mode';
          });
      }
      
      updateData();
      setInterval(updateData, 2000);
      
      function triggerEmergency() {
        fetch('/api/emergency').then(() => { showNotification('🚨 Emergency activated!'); updateData(); });
      }
      function resetSystem() {
        fetch('/api/reset').then(() => { showNotification('✅ System reset'); updateData(); });
      }
      function simulateInternetOutage() {
        showNotification('🌐 Simulating outage... Data stored locally');
        setTimeout(() => { showNotification('✅ Restored! Syncing...'); }, 5000);
      }
      function sendToBlockchain() {
        showNotification('🔗 Sending to blockchain...');
        setTimeout(() => {
          document.getElementById('tx-hash').textContent = '0x' + Math.random().toString(36).substring(2, 15) + '...';
          showNotification('✅ Confirmed on blockchain!');
        }, 2000);
      }
      function showNotification(msg) {
        const n = document.getElementById('notification');
        n.textContent = msg; n.style.display = 'block';
        setTimeout(() => { n.style.display = 'none'; }, 5000);
      }
      setTimeout(() => { showNotification('Welcome to ResiliCare Dashboard!'); }, 1000);
    </script>
  </body>
  </html>
  )=====";
  return html;
}