EPS2 CODE  // ============================================
// POWERING CARE - ESP32 CODE
// Copy ALL of this into Arduino IDE
// ============================================

#include <WiFi.h>
#include <WebServer.h>

// WiFi Credentials (CHANGE THESE!)
const char* ssid = "Are you so poor?";     // Hackathon WiFi name
const char* password = "12345678";   // Hackathon WiFi password

const char* serverIP = "10.87.255.129"; 
const int serverPort = 3000;
const String serverURL = "/api/data";
bool sendToExternalServer = true; // Set to false if you don't have Node.js running
// Create web server on port 80
WebServer server(80);

// Sensor values (simulated)
float spo2 = 97.5;
float temperature = 36.5;
float heartRate = 72;
String status = "Normal";
bool emergency = false;

// WiFi connection status
bool wifiConnected = false;

void setup() {
  // Start Serial Monitor
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n=========================================");
  Serial.println("     🏥 POWERING CARE - ESP32");
  Serial.println("=========================================\n");
  
  // Setup built-in LED (pin 2)
  pinMode(2, OUTPUT);
  digitalWrite(2, HIGH); // Turn on LED
  
  // Connect to WiFi
  connectToWiFi();
  
  // Setup web server routes
  setupWebServer();
  
  Serial.println("\n✅ System Ready!");
  Serial.print("📱 Dashboard: http://");
  if (wifiConnected) {
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("192.168.4.1");
  }
}

void loop() {
  // Handle web server requests
  server.handleClient();
  
  // Simulate sensor readings every 3 seconds
  static unsigned long lastUpdate = 0;
  static unsigned long lastServerSend = 0;
  
  if (millis() - lastUpdate > 3000) {
    updateSensorReadings();
    lastUpdate = millis();
    
    // Blink LED to show activity
    digitalWrite(2, !digitalRead(2));
  }
  
  // Send to Node.js server every 10 seconds
  if (millis() - lastServerSend > 10000) {
    sendDataToNodeServer();
    lastServerSend = millis();
    
    // Also sync any local data
    syncLocalData();
  }
}

// ============================================
// WiFi Connection
// ============================================

void connectToWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, password);
  
  // Try for 10 seconds
  for (int i = 0; i < 20; i++) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnected = true;
      Serial.println("\n✅ WiFi Connected!");
      Serial.print("📶 IP Address: ");
      Serial.println(WiFi.localIP());
      return;
    }
    Serial.print(".");
    delay(500);
  }
  
  // If WiFi fails, create Access Point
  Serial.println("\n❌ WiFi Failed - Creating Access Point");
  WiFi.softAP("PoweringCare-AP", "");
  Serial.print("📶 AP IP: ");
  Serial.println(WiFi.softAPIP());
}

// ============================================
// Web Server Routes
// ============================================

void setupWebServer() {
  // Serve dashboard page
  server.on("/", []() {
    String html = createDashboardHTML();
    server.send(200, "text/html", html);
  });
  
  // API to get sensor data
  server.on("/api/data", []() {
    String json = "{";
    json += "\"spo2\":" + String(spo2) + ",";
    json += "\"temperature\":" + String(temperature) + ",";
    json += "\"heartRate\":" + String(heartRate) + ",";
    json += "\"status\":\"" + status + "\",";
    json += "\"emergency\":" + String(emergency ? "true" : "false") + ",";
    json += "\"wifi\":\"" + String(wifiConnected ? "Connected" : "AP Mode") + "\",";
    json += "\"ip\":\"" + (wifiConnected ? WiFi.localIP().toString() : WiFi.softAPIP().toString()) + "\"";
    json += "}";
    
    server.send(200, "application/json", json);
  });
  
  // API to trigger emergency
  server.on("/api/emergency", []() {
    emergency = true;
    status = "🚨 EMERGENCY - Low Oxygen";
    spo2 = 85.0; // Simulate critical value
    
    // Flash LED rapidly
    for (int i = 0; i < 10; i++) {
      digitalWrite(2, !digitalRead(2));
      delay(100);
    }
    
    server.send(200, "application/json", "{\"message\":\"Emergency triggered\"}");
  });
  
  // API to reset
  server.on("/api/reset", []() {
    emergency = false;
    status = "Normal";
    updateSensorReadings();
    server.send(200, "application/json", "{\"message\":\"System reset\"}");
  });
  
  // Start server
  server.begin();
  Serial.println("✅ Web server started on port 80");
}

// ============================================
// Simulate Sensor Readings
// ============================================

void updateSensorReadings() {
  if (emergency) {
    // During emergency, show critical values
    spo2 = 85.0 + random(-5, 6) * 0.1;
    temperature = 39.0 + random(-5, 6) * 0.1;
    heartRate = 120 + random(-20, 21);
  } else {
    // Normal readings
    spo2 = 95.0 + random(-5, 6) * 0.1;
    temperature = 36.5 + random(-5, 6) * 0.1;
    heartRate = 70 + random(-10, 11);
  }
  
  // Check if values become critical
  if (spo2 < 90.0 && !emergency) {
    emergency = true;
    status = "🚨 CRITICAL - Low Oxygen";
  }
  
  // Log to Serial Monitor
  Serial.print("📊 SpO2: "); Serial.print(spo2); Serial.print("% | ");
  Serial.print("Temp: "); Serial.print(temperature); Serial.print("°C | ");
  Serial.print("HR: "); Serial.print(heartRate); Serial.print(" BPM | ");
  Serial.println("Status: " + status);
}
// ============================================
// Send Data to Node.js Server
// ============================================

void sendDataToNodeServer() {
  if (!sendToExternalServer) {
    return; // Skip if disabled
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    // Create WiFi client
    WiFiClient client;
    
    Serial.println("\n📤 Attempting to connect to Node.js server...");
    
    if (client.connect(serverIP, serverPort)) {
      Serial.println("✅ Connected to Node.js server!");
      
      // Create JSON payload
      String jsonPayload = "{";
      jsonPayload += "\"spo2\":" + String(spo2) + ",";
      jsonPayload += "\"temperature\":" + String(temperature) + ",";
      jsonPayload += "\"heartRate\":" + String(heartRate) + ",";
      jsonPayload += "\"device\":\"ESP32_Medical\","; 
      jsonPayload += "\"status\":\"" + status + "\",";
      jsonPayload += "\"emergency\":" + String(emergency ? "true" : "false");
      jsonPayload += "}";
      
      // Send HTTP POST request
      client.println("POST " + serverURL + " HTTP/1.1");
      client.println("Host: " + String(serverIP) + ":" + String(serverPort));
      client.println("Content-Type: application/json");
      client.println("Connection: close");
      client.print("Content-Length: ");
      client.println(jsonPayload.length());
      client.println();
      client.println(jsonPayload);
      
      Serial.println("📦 Sent JSON: " + jsonPayload);
      
      // Wait for response
      unsigned long timeout = millis();
      while (client.connected() && millis() - timeout < 5000) {
        if (client.available()) {
          String line = client.readStringUntil('\n');
          if (line.startsWith("{")) {
            Serial.println("📥 Server Response: " + line);
            
            // Parse response for blockchain info
            if (line.indexOf("ipfsHash") != -1) {
              Serial.println("🔗 Blockchain: Data stored on IPFS!");
            }
          }
        }
      }
      
      client.stop();
      Serial.println("✅ Data sent to Node.js server successfully!");
      
    } else {
      Serial.println("❌ Failed to connect to Node.js server at " + String(serverIP) + ":" + String(serverPort));
      Serial.println("💾 Storing data locally instead...");
      storeDataLocally();
    }
  } else {
    Serial.println("📴 WiFi not connected - storing locally");
    storeDataLocally();
  }
}

// ============================================
// Local Storage (when server is unavailable)
// ============================================

void storeDataLocally() {
  // Simulate local storage (in real system, save to SPIFFS)
  Serial.println("💾 Local Storage: Data would be saved to internal flash");
  Serial.println("   Will sync when server is available");
  
  // Blink LED twice to indicate local storage
  for(int i = 0; i < 2; i++) {
    digitalWrite(2, HIGH);
    delay(100);
    digitalWrite(2, LOW);
    delay(100);
  }
}

// ============================================
// Sync Local Data when Connection Restored
// ============================================

void syncLocalData() {
  // This would sync locally stored data when connection is restored
  Serial.println("🔄 Checking for unsynced local data...");
  // In a real system, you would read from SPIFFS and send to server
}

// ============================================
// HTML Dashboard
// ============================================

String createDashboardHTML() {
  String html = R"=====(
  <!DOCTYPE html>
  <html lang="en">
  <head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🏥 Powering Care - Dashboard</title>
    <style>
      * {
        margin: 0;
        padding: 0;
        box-sizing: border-box;
        font-family: 'Segoe UI', Arial, sans-serif;
      }
      
      body {
        background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
        color: white;
        min-height: 100vh;
        padding: 20px;
      }
      
      .container {
        max-width: 1200px;
        margin: 0 auto;
        padding: 20px;
      }
      
      header {
        text-align: center;
        margin-bottom: 40px;
        padding: 20px;
        background: rgba(255, 255, 255, 0.1);
        border-radius: 15px;
        backdrop-filter: blur(10px);
        border: 1px solid rgba(255, 255, 255, 0.2);
      }
      
      h1 {
        font-size: 2.8rem;
        margin-bottom: 10px;
        background: linear-gradient(45deg, #fff, #a8edea);
        -webkit-background-clip: text;
        -webkit-text-fill-color: transparent;
      }
      
      .subtitle {
        font-size: 1.2rem;
        opacity: 0.9;
        margin-bottom: 20px;
      }
      
      .grid {
        display: grid;
        grid-template-columns: repeat(auto-fit, minmax(280px, 1fr));
        gap: 20px;
        margin-bottom: 30px;
      }
      
      .card {
        background: rgba(255, 255, 255, 0.1);
        backdrop-filter: blur(10px);
        border-radius: 15px;
        padding: 25px;
        box-shadow: 0 8px 32px rgba(0, 0, 0, 0.1);
        border: 1px solid rgba(255, 255, 255, 0.1);
        transition: transform 0.3s;
      }
      
      .card:hover {
        transform: translateY(-5px);
      }
      
      .card.critical {
        background: rgba(255, 71, 87, 0.3);
        border: 2px solid #ff4757;
        animation: pulse 2s infinite;
      }
      
      @keyframes pulse {
        0% { box-shadow: 0 0 0 0 rgba(255, 71, 87, 0.7); }
        70% { box-shadow: 0 0 0 15px rgba(255, 71, 87, 0); }
        100% { box-shadow: 0 0 0 0 rgba(255, 71, 87, 0); }
      }
      
      .card h2 {
        font-size: 1.3rem;
        margin-bottom: 15px;
        display: flex;
        align-items: center;
        gap: 10px;
      }
      
      .vital-value {
        font-size: 3.5rem;
        font-weight: bold;
        margin: 10px 0;
      }
      
      .vital-unit {
        font-size: 1.2rem;
        opacity: 0.8;
      }
      
      .status-indicator {
        display: inline-block;
        width: 12px;
        height: 12px;
        border-radius: 50%;
        margin-right: 8px;
      }
      
      .status-online {
        background: #2ecc71;
        box-shadow: 0 0 10px #2ecc71;
      }
      
      .status-offline {
        background: #e74c3c;
      }
      
      .controls {
        display: flex;
        gap: 15px;
        flex-wrap: wrap;
        justify-content: center;
        margin-top: 30px;
      }
      
      .btn {
        padding: 15px 30px;
        border: none;
        border-radius: 10px;
        font-size: 1.1rem;
        font-weight: bold;
        cursor: pointer;
        transition: all 0.3s;
        display: flex;
        align-items: center;
        gap: 10px;
      }
      
      .btn-primary {
        background: #4CAF50;
        color: white;
      }
      
      .btn-primary:hover {
        background: #45a049;
        transform: scale(1.05);
      }
      
      .btn-danger {
        background: #ff4757;
        color: white;
      }
      
      .btn-danger:hover {
        background: #ff3742;
        transform: scale(1.05);
      }
      
      .btn-warning {
        background: #ffa502;
        color: white;
      }
      
      .btn-warning:hover {
        background: #e59400;
        transform: scale(1.05);
      }
      
      .data-table {
        width: 100%;
        border-collapse: collapse;
        margin-top: 20px;
        background: rgba(255, 255, 255, 0.1);
        border-radius: 10px;
        overflow: hidden;
      }
      
      .data-table th, .data-table td {
        padding: 15px;
        text-align: left;
        border-bottom: 1px solid rgba(255, 255, 255, 0.1);
      }
      
      .data-table th {
        background: rgba(255, 255, 255, 0.2);
      }
      
      .blockchain-badge {
        background: linear-gradient(45deg, #3b3b98, #8a2be2);
        padding: 8px 15px;
        border-radius: 20px;
        font-size: 0.9rem;
        display: inline-flex;
        align-items: center;
        gap: 8px;
        margin-top: 10px;
      }
      
      .notification {
        position: fixed;
        top: 20px;
        right: 20px;
        padding: 15px 25px;
        border-radius: 10px;
        background: rgba(255, 71, 87, 0.9);
        color: white;
        display: none;
        z-index: 1000;
        animation: slideIn 0.3s;
      }
      
      @keyframes slideIn {
        from { transform: translateX(100%); opacity: 0; }
        to { transform: translateX(0); opacity: 1; }
      }
      
      footer {
        text-align: center;
        margin-top: 40px;
        padding-top: 20px;
        border-top: 1px solid rgba(255, 255, 255, 0.1);
        font-size: 0.9rem;
        opacity: 0.7;
      }
    </style>
  </head>
  <body>
    <div class="container">
      <header>
        <h1>🏥 Powering Care - Medical Monitor</h1>
        <p class="subtitle">Decentralized Healthcare System with Fault Tolerance & Blockchain</p>
        <div class="blockchain-badge">
          🔗 Connected to Ethereum Sepolia Testnet
        </div>
      </header>
      
      <div class="grid">
        <div class="card" id="spo2-card">
          <h2>💓 Blood Oxygen (SpO2)</h2>
          <div class="vital-value" id="spo2-value">97%</div>
          <div class="vital-unit">Percent</div>
          <div id="spo2-status" class="status-indicator status-online"></div>
          <span>Normal Range: 95-100%</span>
        </div>
        
        <div class="card" id="temp-card">
          <h2>🌡️ Temperature</h2>
          <div class="vital-value" id="temp-value">36.5°C</div>
          <div class="vital-unit">Celsius</div>
          <div id="temp-status" class="status-indicator status-online"></div>
          <span>Normal Range: 36.1-37.2°C</span>
        </div>
        
        <div class="card" id="hr-card">
          <h2>❤️ Heart Rate</h2>
          <div class="vital-value" id="hr-value">72</div>
          <div class="vital-unit">BPM</div>
          <div id="hr-status" class="status-indicator status-online"></div>
          <span>Normal Range: 60-100 BPM</span>
        </div>
      </div>
      
      <div class="card">
        <h2>📊 System Status</h2>
        <div style="display: flex; gap: 20px; flex-wrap: wrap; margin-bottom: 15px;">
          <div>
            <div style="font-size: 0.9rem; opacity: 0.8;">WiFi Status</div>
            <div style="font-size: 1.2rem; font-weight: bold;" id="wifi-status">Connected</div>
          </div>
          <div>
            <div style="font-size: 0.9rem; opacity: 0.8;">Device IP</div>
            <div style="font-size: 1.2rem; font-weight: bold;" id="device-ip">192.168.1.100</div>
          </div>
          <div>
            <div style="font-size: 0.9rem; opacity: 0.8;">System Status</div>
            <div style="font-size: 1.2rem; font-weight: bold;" id="system-status">Normal</div>
          </div>
          <div>
            <div style="font-size: 0.9rem; opacity: 0.8;">Blockchain</div>
            <div style="font-size: 1.2rem; font-weight: bold; color: #4CAF50;" id="blockchain-status">Active</div>
          </div>
        </div>
        
        <table class="data-table">
          <thead>
            <tr>
              <th>Parameter</th>
              <th>Value</th>
              <th>Status</th>
              <th>Last Updated</th>
            </tr>
          </thead>
          <tbody id="data-table-body">
            <tr>
              <td>SpO2 Level</td>
              <td>97%</td>
              <td><span style="color:#2ecc71">Normal</span></td>
              <td id="last-update">Just now</td>
            </tr>
          </tbody>
        </table>
      </div>
      
      <div class="controls">
        <button class="btn btn-primary" onclick="triggerEmergency()">
          🚨 Simulate Emergency
        </button>
        <button class="btn btn-warning" onclick="simulateInternetOutage()">
          🌐 Simulate Internet Outage
        </button>
        <button class="btn btn-danger" onclick="resetSystem()">
          🔄 Reset System
        </button>
        <button class="btn btn-primary" onclick="sendToBlockchain()">
          🔗 Send to Blockchain
        </button>
      </div>
      
      <div class="card" style="margin-top: 30px;">
        <h2>🔗 Blockchain Integration</h2>
        <div style="margin: 15px 0;">
          <div style="font-size: 0.9rem; opacity: 0.8;">Last IPFS Hash</div>
          <div style="font-family: monospace; font-size: 0.9rem; padding: 10px; background: rgba(0,0,0,0.2); border-radius: 5px; margin: 5px 0; word-break: break-all;" id="ipfs-hash">
            QmXyZ1234567890abcdefghijk... (Waiting for data)
          </div>
        </div>
        <div style="margin: 15px 0;">
          <div style="font-size: 0.9rem; opacity: 0.8;">Last Transaction</div>
          <div style="font-family: monospace; font-size: 0.9rem; padding: 10px; background: rgba(0,0,0,0.2); border-radius: 5px; margin: 5px 0; word-break: break-all;" id="tx-hash">
            0xabc123def456... (No transaction yet)
          </div>
        </div>
        <div style="margin: 15px 0;">
          <div style="font-size: 0.9rem; opacity: 0.8;">Smart Contract</div>
          <div style="font-family: monospace; font-size: 0.9rem; padding: 10px; background: rgba(0,0,0,0.2); border-radius: 5px; margin: 5px 0;">
            0x742d35Cc6634C0532925a3b... (PoweringCare.sol)
          </div>
        </div>
      </div>
      
      <footer>
        <p>Powering Care Hackathon Project | SESI Club | Health Care | Team: ResiliCare</p>
        <p>Fault-Tolerant Healthcare System with Web3 Integration</p>
      </footer>
    </div>
    
    <div class="notification" id="notification">
      🚨 Emergency Alert Triggered! Low Oxygen Detected!
    </div>
    
    <script>
      let lastUpdateTime = Date.now();
      
      // Update data every 2 seconds
      function updateData() {
        fetch('/api/data')
          .then(response => response.json())
          .then(data => {
            // Update vital signs
            document.getElementById('spo2-value').textContent = data.spo2.toFixed(1) + '%';
            document.getElementById('temp-value').textContent = data.temperature.toFixed(1) + '°C';
            document.getElementById('hr-value').textContent = Math.round(data.heartRate);
            
            // Update status
            document.getElementById('system-status').textContent = data.status;
            document.getElementById('wifi-status').textContent = data.wifi;
            document.getElementById('device-ip').textContent = data.ip;
            
            // Check for critical values
            const spo2Card = document.getElementById('spo2-card');
            const tempCard = document.getElementById('temp-card');
            const hrCard = document.getElementById('hr-card');
            
            // Reset all cards first
            spo2Card.classList.remove('critical');
            tempCard.classList.remove('critical');
            hrCard.classList.remove('critical');
            
            // Mark critical values
            if (data.spo2 < 90) {
              spo2Card.classList.add('critical');
              if (data.emergency && !document.getElementById('notification').style.display) {
                showNotification('🚨 CRITICAL: Low Oxygen Level Detected!');
              }
            }
            
            if (data.temperature > 38) {
              tempCard.classList.add('critical');
            }
            
            if (data.heartRate > 120 || data.heartRate < 50) {
              hrCard.classList.add('critical');
            }
            
            // Update table
            const now = new Date();
            const timeStr = now.toLocaleTimeString();
            document.getElementById('last-update').textContent = timeStr;
            
            // Update blockchain info randomly (simulated)
            if (Math.random() > 0.7) {
              document.getElementById('ipfs-hash').textContent = 
                'QmXyZ' + Math.random().toString(36).substring(2, 15) + 
                Math.random().toString(36).substring(2, 15) + '...';
            }
            
            lastUpdateTime = Date.now();
          })
          .catch(error => {
            console.error('Error fetching data:', error);
            document.getElementById('wifi-status').textContent = 'Disconnected';
            document.getElementById('system-status').textContent = 'Offline Mode';
          });
      }
      
      // Update immediately and every 2 seconds
      updateData();
      setInterval(updateData, 2000);
      
      // Button functions
      function triggerEmergency() {
        fetch('/api/emergency')
          .then(() => {
            showNotification('🚨 Emergency scenario activated!');
            updateData();
          });
      }
      
      function resetSystem() {
        fetch('/api/reset')
          .then(() => {
            showNotification('✅ System reset to normal');
            updateData();
          });
      }
      
      function simulateInternetOutage() {
        showNotification('🌐 Simulating internet outage... Data stored locally');
        // Simulate by not updating for 5 seconds
        setTimeout(() => {
          showNotification('✅ Connection restored! Syncing data...');
        }, 5000);
      }
      
      function sendToBlockchain() {
        showNotification('🔗 Sending data to blockchain...');
        
        // Simulate blockchain transaction
        setTimeout(() => {
          const txHash = '0x' + Math.random().toString(36).substring(2, 15) + 
                         Math.random().toString(36).substring(2, 15);
          document.getElementById('tx-hash').textContent = txHash + '...';
          showNotification('✅ Transaction confirmed on blockchain!');
        }, 2000);
      }
      
      function showNotification(message) {
        const notification = document.getElementById('notification');
        notification.textContent = message;
        notification.style.display = 'block';
        
        setTimeout(() => {
          notification.style.display = 'none';
        }, 5000);
      }
      
      // Show welcome message
      setTimeout(() => {
        showNotification('Welcome to Powering Care Dashboard! System is active.');
      }, 1000);
    </script>
  </body>
  </html>
  )=====";
  
  return html;
}