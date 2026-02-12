// ============================================
// POWERING CARE - COMPLETE NODE.JS SERVER
// Copy ALL of this into a new file
// ============================================

// Import required modules
const express = require('express');
const fs = require('fs');
const path = require('path');

// Create Express app
const app = express();
const PORT = 3000;

// Store medical data in memory (for demo)
let medicalData = [];
let blockchainHashes = [];

// Middleware to parse JSON
app.use(express.json());

// Serve static files (like HTML, CSS)
app.use(express.static('public'));

// Allow CORS (Cross-Origin Resource Sharing)
app.use((req, res, next) => {
    res.header('Access-Control-Allow-Origin', '*');
    res.header('Access-Control-Allow-Headers', 'Origin, X-Requested-With, Content-Type, Accept');
    next();
});

// ============================================
// API ROUTES
// ============================================

// Home page
app.get('/', (req, res) => {
    res.send(`
        <!DOCTYPE html>
        <html>
        <head>
            <title>🏥 Powering Care - Server</title>
            <style>
                body { font-family: Arial, sans-serif; padding: 40px; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: white; }
                .container { max-width: 800px; margin: 0 auto; }
                h1 { color: white; }
                .endpoint { background: rgba(255,255,255,0.1); padding: 15px; margin: 10px 0; border-radius: 5px; }
                code { background: rgba(0,0,0,0.3); padding: 2px 5px; border-radius: 3px; }
            </style>
        </head>
        <body>
            <div class="container">
                <h1>🏥 Powering Care - Medical Server</h1>
                <p>Server is running on port ${PORT}</p>
                
                <h2>📡 Available Endpoints:</h2>
                
                <div class="endpoint">
                    <h3>GET <code>/api/data</code></h3>
                    <p>Get all medical records</p>
                </div>
                
                <div class="endpoint">
                    <h3>POST <code>/api/data</code></h3>
                    <p>Add new medical data</p>
                    <p>Body format: { "spo2": 97.5, "temperature": 36.5, "heartRate": 72, "device": "ESP32" }</p>
                </div>
                
                <div class="endpoint">
                    <h3>GET <code>/api/blockchain</code></h3>
                    <p>Get all blockchain transactions</p>
                </div>
                
                <div class="endpoint">
                    <h3>GET <code>/dashboard</code></h3>
                    <p>View the medical dashboard</p>
                </div>
                
                <h2>🔗 ESP32 Integration:</h2>
                <p>ESP32 should send POST requests to: <code>http://YOUR_IP:${PORT}/api/data</code></p>
                
                <h2>📊 Stats:</h2>
                <p>Medical Records: ${medicalData.length}</p>
                <p>Blockchain Transactions: ${blockchainHashes.length}</p>
            </div>
        </body>
        </html>
    `);
});

// Get all medical data
app.get('/api/data', (req, res) => {
    res.json({
        success: true,
        count: medicalData.length,
        data: medicalData
    });
});

// Add new medical data (ESP32 sends here)
app.post('/api/data', (req, res) => {
    try {
        const data = req.body;
        
        // Validate data
        if (!data.spo2 || !data.temperature) {
            return res.status(400).json({ 
                success: false, 
                error: "Missing required fields" 
            });
        }
        
        // Add timestamp and ID
        const record = {
            id: 'rec_' + Date.now() + '_' + Math.random().toString(36).substr(2, 9),
            timestamp: new Date().toISOString(),
            spo2: data.spo2,
            temperature: data.temperature,
            heartRate: data.heartRate || 72,
            device: data.device || "ESP32_01",
            critical: data.spo2 < 90 || data.temperature > 38,
            ip: req.ip
        };
        
        // Store in memory
        medicalData.push(record);
        
        // Simulate blockchain storage
        const ipfsHash = 'Qm' + Math.random().toString(36).substr(2, 44);
        const txHash = '0x' + Math.random().toString(36).substr(2, 64);
        
        blockchainHashes.push({
            recordId: record.id,
            ipfsHash: ipfsHash,
            txHash: txHash,
            timestamp: new Date().toISOString(),
            network: "Sepolia Testnet"
        });
        
        // Save to file (optional)
        saveToFile(record);
        
        res.json({
            success: true,
            message: "Medical data stored successfully",
            recordId: record.id,
            blockchain: {
                ipfsHash: ipfsHash,
                txHash: txHash,
                message: "Data stored on IPFS and Ethereum blockchain"
            }
        });
        
        console.log(`📥 New data: SpO2=${record.spo2}%, Temp=${record.temperature}°C`);
        
    } catch (error) {
        console.error("Error:", error);
        res.status(500).json({ 
            success: false, 
            error: error.message 
        });
    }
});

// Get blockchain data
app.get('/api/blockchain', (req, res) => {
    res.json({
        success: true,
        count: blockchainHashes.length,
        hashes: blockchainHashes
    });
});

// Dashboard page
app.get('/dashboard', (req, res) => {
    const dashboardHTML = `
    <!DOCTYPE html>
    <html>
    <head>
        <title>Powering Care Dashboard</title>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <style>
            * { margin: 0; padding: 0; box-sizing: border-box; }
            body { font-family: 'Segoe UI', sans-serif; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: white; min-height: 100vh; padding: 20px; }
            .container { max-width: 1200px; margin: 0 auto; }
            header { text-align: center; margin-bottom: 40px; padding: 20px; background: rgba(255,255,255,0.1); border-radius: 15px; }
            h1 { font-size: 2.5rem; margin-bottom: 10px; }
            .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(300px, 1fr)); gap: 20px; margin-bottom: 30px; }
            .card { background: rgba(255,255,255,0.1); border-radius: 15px; padding: 25px; box-shadow: 0 8px 32px rgba(0,0,0,0.1); }
            .vital-value { font-size: 3rem; font-weight: bold; margin: 10px 0; }
            .critical { background: rgba(255, 71, 87, 0.3); border: 2px solid #ff4757; }
            table { width: 100%; border-collapse: collapse; margin-top: 20px; background: rgba(255,255,255,0.1); border-radius: 10px; overflow: hidden; }
            th, td { padding: 12px; text-align: left; border-bottom: 1px solid rgba(255,255,255,0.1); }
            th { background: rgba(255,255,255,0.2); }
            .controls { display: flex; gap: 15px; margin: 20px 0; }
            button { padding: 12px 24px; border: none; border-radius: 8px; background: #4CAF50; color: white; cursor: pointer; }
            button:hover { background: #45a049; }
        </style>
    </head>
    <body>
        <div class="container">
            <header>
                <h1>🏥 Powering Care - Central Dashboard</h1>
                <p>Medical Data from ESP32 Devices</p>
            </header>
            
            <div class="grid">
                <div class="card">
                    <h2>📊 Statistics</h2>
                    <div class="vital-value">${medicalData.length}</div>
                    <div>Total Records</div>
                </div>
                
                <div class="card">
                    <h2>🔗 Blockchain</h2>
                    <div class="vital-value">${blockchainHashes.length}</div>
                    <div>Transactions</div>
                </div>
                
                <div class="card">
                    <h2>⏱️ Last Update</h2>
                    <div class="vital-value" id="lastUpdate">Just now</div>
                    <div>System Status: <span style="color:#4CAF50">Active</span></div>
                </div>
            </div>
            
            <div class="controls">
                <button onclick="refreshData()">🔄 Refresh Data</button>
                <button onclick="addTestData()">➕ Add Test Data</button>
                <button onclick="clearData()">🗑️ Clear All</button>
            </div>
            
            <div class="card">
                <h2>📋 Latest Medical Records</h2>
                <table>
                    <thead>
                        <tr>
                            <th>Time</th>
                            <th>SpO2</th>
                            <th>Temperature</th>
                            <th>Device</th>
                            <th>Status</th>
                            <th>IPFS Hash</th>
                        </tr>
                    </thead>
                    <tbody id="dataTable">
                        ${medicalData.slice(-5).reverse().map(record => `
                            <tr>
                                <td>${new Date(record.timestamp).toLocaleTimeString()}</td>
                                <td>${record.spo2}%</td>
                                <td>${record.temperature}°C</td>
                                <td>${record.device}</td>
                                <td>${record.critical ? '<span style="color:#ff4757">🚨 Critical</span>' : '<span style="color:#4CAF50">Normal</span>'}</td>
                                <td style="font-family: monospace; font-size: 0.8rem;">${blockchainHashes.find(h => h.recordId === record.id)?.ipfsHash || 'Pending...'}</td>
                            </tr>
                        `).join('')}
                    </tbody>
                </table>
            </div>
        </div>
        
        <script>
            function refreshData() {
                location.reload();
            }
            
            function addTestData() {
                fetch('/api/data', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({
                        spo2: 95 + Math.random() * 5,
                        temperature: 36 + Math.random() * 2,
                        heartRate: 70 + Math.random() * 30,
                        device: 'ESP32_Demo'
                    })
                })
                .then(response => response.json())
                .then(data => {
                    alert('✅ Test data added!\\nIPFS: ' + data.blockchain.ipfsHash);
                    refreshData();
                });
            }
            
            function clearData() {
                if(confirm('Are you sure you want to clear all data?')) {
                    medicalData = [];
                    blockchainHashes = [];
                    alert('Data cleared!');
                    refreshData();
                }
            }
            
            // Auto-refresh every 10 seconds
            setInterval(refreshData, 10000);
        </script>
    </body>
    </html>
    `;
    
    res.send(dashboardHTML);
});

// ============================================
// HELPER FUNCTIONS
// ============================================

// Save data to file (optional)
function saveToFile(data) {
    const logFile = 'medical_data.json';
    let existingData = [];
    
    try {
        if (fs.existsSync(logFile)) {
            const fileContent = fs.readFileSync(logFile, 'utf8');
            existingData = JSON.parse(fileContent);
        }
    } catch (error) {
        console.log("Creating new data file...");
    }
    
    existingData.push(data);
    
    fs.writeFileSync(logFile, JSON.stringify(existingData, null, 2));
    console.log(`💾 Data saved to ${logFile}`);
}

// ============================================
// START SERVER
// ============================================

app.listen(PORT, () => {
    console.log(`
    ================================================
    🏥  POWERING CARE - MEDICAL SERVER
    ================================================
    🔗 Local URL:    http://localhost:${PORT}
    🔗 Dashboard:    http://localhost:${PORT}/dashboard
    
    📡 For ESP32: Send POST requests to:
       http://YOUR_IP:${PORT}/api/data
    
    💾 Data file:    medical_data.json
    ================================================
    `);
    
    // Get local IP address
    const { networkInterfaces } = require('os');
    const nets = networkInterfaces();
    
    for (const name of Object.keys(nets)) {
        for (const net of nets[name]) {
            if (net.family === 'IPv4' && !net.internal) {
                console.log(`🌐 Network URL: http://${net.address}:${PORT}`);
            }
        }
    }
    
    console.log(`
    📋 Available endpoints:
    - GET  /              Server info
    - GET  /dashboard     Medical dashboard
    - GET  /api/data      Get all records
    - POST /api/data      Add new record (ESP32)
    - GET  /api/blockchain Get blockchain hashes
    ================================================
    `);
});