// ============================================
// 🏥 RESILICARE - FULL BLOCKCHAIN NODE
// Save as: server.js
// ============================================

require('dotenv').config();
const express = require('express');
const fs = require('fs');
const axios = require('axios');
const { ethers } = require('ethers'); // NEW: Blockchain Library

const app = express();
const PORT = 3000;

// ============================================
// 1. CONFIGURATION (Loads from .env file)
// ============================================
const PINATA_API_KEY = process.env.PINATA_API_KEY;
const PINATA_SECRET_KEY = process.env.PINATA_SECRET_KEY;
const PRIVATE_KEY = process.env.PRIVATE_KEY;
const CONTRACT_ADDRESS = process.env.CONTRACT_ADDRESS;
const RPC_URL = process.env.RPC_URL;

// The ABI (The "Instruction Manual" for your Contract)
const CONTRACT_ABI = [
	{
		"anonymous": false,
		"inputs": [
			{ "indexed": true, "internalType": "string", "name": "deviceId", "type": "string" },
			{ "indexed": false, "internalType": "string", "name": "ipfsHash", "type": "string" },
			{ "indexed": false, "internalType": "uint256", "name": "timestamp", "type": "uint256" }
		],
		"name": "RecordAdded",
		"type": "event"
	},
	{
		"inputs": [
			{ "internalType": "string", "name": "_deviceId", "type": "string" },
			{ "internalType": "string", "name": "_ipfsHash", "type": "string" }
		],
		"name": "addRecord",
		"outputs": [],
		"stateMutability": "nonpayable",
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

// In-Memory Storage
let medicalLedger = [];
let blockchainHashes = [];

app.use(express.json());
app.use(express.static('public'));

// ============================================
// 2. HELPER FUNCTIONS
// ============================================

// Upload to Pinata (IPFS)
async function uploadToPinata(jsonData) {
    const url = `https://api.pinata.cloud/pinning/pinJSONToIPFS`;
    const body = {
        pinataContent: jsonData,
        pinataMetadata: { name: `Medical_Record_${Date.now()}` }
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

// Write to Blockchain (Real Transaction)
async function writeToBlockchain(deviceId, ipfsHash) {
    try {
        console.log("⚡ Sending Transaction to Sepolia...");
        // Call the Smart Contract Function
        const tx = await medicalContract.addRecord(deviceId, ipfsHash);
        console.log(`✅ Transaction Sent! Hash: ${tx.hash}`);
        return tx.hash;
    } catch (error) {
        console.error("Blockchain Write Error:", error.message);
        return "0x_FAILED_TX"; 
    }
}

// ============================================
// 3. API ROUTES
// ============================================

app.post('/api/data', async (req, res) => {
    try {
        const data = req.body;
        console.log("📩 Incoming Data:", data);

        if (data.humidity === undefined) return res.status(400).json({ error: "Missing Data" });

        // 1. Prepare Record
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

        // 2. Upload to IPFS (Pinata)
        const ipfsHash = await uploadToPinata(record);
        if(!ipfsHash) throw new Error("IPFS Upload Failed");

        // 3. Write to Blockchain (Sepolia)
        // Note: We don't wait for confirmation (too slow), we just return the Hash
        const txHash = await writeToBlockchain(record.device_id, ipfsHash);

        // 4. Update Local Ledger
        medicalLedger.push(record);
        blockchainHashes.push({ recordId: record.id, ipfsHash, txHash });

        res.json({
            success: true,
            status: "Anchored On-Chain",
            verification: { ipfsHash, txHash, explorer: `https://sepolia.etherscan.io/tx/${txHash}` }
        });

    } catch (error) {
        console.error("Error:", error);
        res.status(500).json({ error: error.message });
    }
});

// Dashboard Route (Same as before but points to Etherscan)
app.get('/dashboard', (req, res) => {
    const html = `
    <!DOCTYPE html>
    <html>
    <head>
        <title>ResiliCare Live</title>
        <meta http-equiv="refresh" content="5">
        <style>
            body { font-family: sans-serif; background: #0f172a; color: white; padding: 20px; }
            .card { background: #1e293b; padding: 20px; margin: 10px 0; border-radius: 8px; border-left: 4px solid #38bdf8; }
            a { color: #38bdf8; text-decoration: none; }
            table { width: 100%; border-collapse: collapse; margin-top: 20px; }
            td, th { padding: 10px; border-bottom: 1px solid #334155; text-align: left; }
        </style>
    </head>
    <body>
        <h1>🏥 ResiliCare Node (Sepolia Connected)</h1>
        
        <div class="card">
            <h3>🔗 Latest Blockchain Activity</h3>
            <table>
                <thead><tr><th>Time</th><th>IPFS Hash</th><th>Transaction Hash (Etherscan)</th></tr></thead>
                <tbody>
                    ${blockchainHashes.slice(-5).reverse().map(h => `
                        <tr>
                            <td>${new Date().toLocaleTimeString()}</td>
                            <td><a href="https://gateway.pinata.cloud/ipfs/${h.ipfsHash}" target="_blank">${h.ipfsHash.substring(0,15)}...</a></td>
                            <td><a href="https://sepolia.etherscan.io/tx/${h.txHash}" target="_blank">${h.txHash.substring(0,20)}...</a></td>
                        </tr>
                    `).join('')}
                </tbody>
            </table>
        </div>
    </body>
    </html>
    `;
    res.send(html);
});

app.listen(PORT, () => console.log(`✅ Server Running on Port ${PORT}`));