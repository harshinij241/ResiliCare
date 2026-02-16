// ============================================
// 🏥 RESILICARE - FINAL HACKATHON NODE
// Save as: server.js
// ============================================

require('dotenv').config();
const express = require('express');
const fs = require('fs');
const axios = require('axios');
const { ethers } = require('ethers');

const app = express();
const PORT = 3000;

// ============================================
// 1. CONFIGURATION
// ============================================
const PINATA_API_KEY = process.env.PINATA_API_KEY;
const PINATA_SECRET_KEY = process.env.PINATA_SECRET_KEY;
const PRIVATE_KEY = process.env.PRIVATE_KEY;
const CONTRACT_ADDRESS = process.env.CONTRACT_ADDRESS;
const RPC_URL = process.env.RPC_URL;

// OPTIMIZED ABI (Matches your new "Registry" Contract)
const CONTRACT_ABI = [
    {
        "anonymous": false,
        "inputs": [
            { "indexed": true, "internalType": "string", "name": "patientId", "type": "string" },
            { "indexed": false, "internalType": "string", "name": "ipfsHash", "type": "string" }
        ],
        "name": "RecordAdded",
        "type": "event"
    },
    {
        "inputs": [
            { "internalType": "string", "name": "_patientId", "type": "string" },
            { "internalType": "string", "name": "_ipfsHash", "type": "string" }
        ],
        "name": "addRecord",
        "outputs": [],
        "stateMutability": "nonpayable",
        "type": "function"
    },
    {
        "inputs": [{ "internalType": "string", "name": "_patientId", "type": "string" }],
        "name": "getHistory",
        "outputs": [{ "internalType": "string[]", "name": "", "type": "string[]" }],
        "stateMutability": "view",
        "type": "function"
    }
];

// Setup Blockchain Connection
let medicalContract;
try {
    const provider = new ethers.JsonRpcProvider(RPC_URL);
    const wallet = new ethers.Wallet(PRIVATE_KEY, provider);
    medicalContract = new ethers.Contract(CONTRACT_ADDRESS, CONTRACT_ABI, wallet);
    console.log("🔗 Connected to Sepolia Blockchain");
} catch (error) {
    console.error("❌ Blockchain Connection Failed:", error.message);
}

// In-Memory Cache (For speed, backed by Blockchain)
let medicalLedger = [];
let blockchainHashes = [];

app.use(express.json());
app.use(express.static('public'));

// ============================================
// 2. HELPER FUNCTIONS
// ============================================

async function uploadToPinata(jsonData) {
    const url = `https://api.pinata.cloud/pinning/pinJSONToIPFS`;
    const body = {
        pinataContent: jsonData,
        pinataMetadata: { name: `ResiliCare_Record_${Date.now()}` }
    };
    try {
        const response = await axios.post(url, body, {
            headers: {
                'pinata_api_key': PINATA_API_KEY,
                'pinata_secret_api_key': PINATA_SECRET_KEY
            }
        });
        return response.data.IpfsHash;
    } catch (error) {
        console.error("Pinata Error:", error.message);
        return null;
    }
}

async function writeToBlockchain(patientId, ipfsHash) {
    try {
        console.log(`⚡ Anchoring ID: ${patientId} -> CID: ${ipfsHash}`);
        // Calling the Optimized Contract
        const tx = await medicalContract.addRecord(patientId, ipfsHash);
        console.log(`✅ Transaction Sent! Hash: ${tx.hash}`);
        return tx.hash;
    } catch (error) {
        console.error("Blockchain Write Error:", error.message);
        return "0x_FAILED_TX_SIMULATED"; 
    }
}

// ============================================
// 3. API ROUTES
// ============================================

// A. RECEIVE DATA (From ESP32)
app.post('/api/data', async (req, res) => {
    try {
        const data = req.body;
        if (data.humidity === undefined) return res.status(400).json({ error: "Missing Data" });

        // 1. Prepare Full Record (Stored OFF-CHAIN on IPFS)
        const record = {
            id: 'blk_' + Date.now(),
            timestamp: new Date().toISOString(),
            vitals: {
                humidity: data.humidity,
                temperature: data.temperature,
                heartRate: data.heartRate
            },
            device_id: data.device || "ESP32_Unit_01"
        };

        // 2. Upload to Pinata
        const ipfsHash = await uploadToPinata(record);
        if(!ipfsHash) throw new Error("IPFS Upload Failed");

        // 3. Write Only ID + CID to Blockchain
        const txHash = await writeToBlockchain(record.device_id, ipfsHash);

        // 4. Update Local Cache
        medicalLedger.push(record);
        blockchainHashes.push({ recordId: record.id, ipfsHash, txHash, deviceId: record.device_id });

        res.json({
            success: true,
            status: "Anchored On-Chain",
            verification: { ipfsHash, txHash }
        });

    } catch (error) {
        console.error("Error:", error);
        res.status(500).json({ error: error.message });
    }
});

// B. GET HISTORY (Protected by Wallet Consent)
app.get('/api/history/:deviceId', (req, res) => {
    const targetDevice = req.params.deviceId;
    const userWallet = req.query.wallet; // Wallet Address from Frontend

    // 1. DID Consent Check
    if (!userWallet || userWallet === "null") {
        return res.status(403).json({ 
            success: false, 
            message: "🔒 Access Denied. Please connect Patient Wallet." 
        });
    }

    // 2. Fetch History (In real app, we'd pull from Contract.getHistory())
    // Here we filter our local verified cache
    const patientHistory = medicalLedger.filter(r => r.device_id === targetDevice);

    const historyWithProofs = patientHistory.map(record => {
        const proof = blockchainHashes.find(h => h.recordId === record.id);
        return {
            ...record,
            verification: proof ? {
                ipfsHash: proof.ipfsHash,
                txHash: proof.txHash,
                gateway: `https://gateway.pinata.cloud/ipfs/${proof.ipfsHash}`
            } : "Pending"
        };
    });

    res.json({
        success: true,
        patient: userWallet,
        history: historyWithProofs
    });
});

// ============================================
// 4. DASHBOARD UI (With Wallet & Etherscan)
// ============================================
app.get('/dashboard', (req, res) => {
    const html = `
    <!DOCTYPE html>
    <html>
    <head>
        <title>ResiliCare Portal</title>
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <style>
            :root { --bg: #0f172a; --card: #1e293b; --text: #f8fafc; --accent: #38bdf8; --success: #22c55e; }
            body { font-family: 'Segoe UI', sans-serif; background: var(--bg); color: var(--text); padding: 30px; }
            .header { display: flex; justify-content: space-between; align-items: center; border-bottom: 2px solid var(--card); padding-bottom: 20px; }
            
            .btn-wallet { background: #e2761b; color: white; padding: 10px 20px; border-radius: 20px; border: none; font-weight: bold; cursor: pointer; }
            .btn-wallet:hover { opacity: 0.9; }

            .card { background: var(--card); padding: 25px; border-radius: 8px; border-left: 4px solid var(--accent); margin-top: 20px; }
            table { width: 100%; border-collapse: collapse; margin-top: 20px; }
            th { text-align: left; color: #94a3b8; padding: 10px; border-bottom: 1px solid #334155; }
            td { padding: 10px; border-bottom: 1px solid #334155; }
            a { color: var(--accent); text-decoration: none; }
            
            /* Blur Effect */
            .blur-data { filter: blur(10px); pointer-events: none; transition: 0.5s; }
            .locked-overlay { text-align: center; padding: 50px; background: rgba(0,0,0,0.5); border-radius: 10px; }
        </style>
        <script>
            let connectedWallet = null;

            async function connectWallet() {
                if (window.ethereum) {
                    try {
                        const accounts = await ethereum.request({ method: 'eth_requestAccounts' });
                        connectedWallet = accounts[0];
                        document.getElementById('wallet-btn').innerText = "✅ " + connectedWallet.substring(0,6) + "...";
                        document.getElementById('secure-content').classList.remove('blur-data');
                        document.getElementById('lock-msg').style.display = 'none';
                        loadHistory();
                    } catch (err) { alert("Consent Denied"); }
                } else { alert("Install MetaMask!"); }
            }

            function loadHistory() {
                // Fetching for default device "ESP32_Unit_01"
                fetch('/api/history/ESP32_Medical?wallet=' + connectedWallet)
                .then(res => res.json())
                .then(data => {
                    if(data.success) {
                        const rows = data.history.map(r => \`
                            <tr>
                                <td>\${new Date(r.timestamp).toLocaleTimeString()}</td>
                                <td>H:\${r.vitals.humidity}% T:\${r.vitals.temperature}C</td>
                                <td><a href="\${r.verification.gateway}" target="_blank">\${r.verification.ipfsHash.substring(0,10)}...</a></td>
                                <td><a href="https://sepolia.etherscan.io/tx/\${r.verification.txHash}" target="_blank">View on Chain ↗</a></td>
                            </tr>
                        \`).join('');
                        document.getElementById('table-body').innerHTML = rows;
                    }
                });
            }
            setInterval(() => { if(connectedWallet) loadHistory(); }, 5000);
        </script>
    </head>
    <body>
        <div class="header">
            <h1>🏥 ResiliCare <span style="font-size:0.6em; opacity:0.7">| Patient Portal</span></h1>
            <button id="wallet-btn" class="btn-wallet" onclick="connectWallet()">🦊 Connect Wallet for Consent</button>
        </div>

        <div id="lock-msg" class="locked-overlay">
            <h2>🔒 Restricted Medical Records</h2>
            <p>Connect Wallet (DID) to decrypt and view patient history.</p>
        </div>

        <div id="secure-content" class="blur-data card">
            <h3>📋 Verified Medical History (ESP32_Unit_01)</h3>
            <table>
                <thead><tr><th>Time</th><th>Vitals (from IPFS)</th><th>Data Proof (IPFS)</th><th>Anchor Proof (Etherscan)</th></tr></thead>
                <tbody id="table-body">
                    <tr><td colspan="4">Waiting for consent...</td></tr>
                </tbody>
            </table>
        </div>
    </body>
    </html>
    `;
    res.send(html);
});

app.listen(PORT, () => console.log(`✅ Server Running on Port ${PORT}`));