const API_BASE = '/api';
const PREVIEW_INTERVAL = 50; // 50ms = 20 FPS
const STATUS_INTERVAL = 1000; // Check status every second
const SNAPSHOT_W = 640;
const SNAPSHOT_H = 360;

let currentSource = '';
let isPreviewRunning = true;

document.addEventListener('DOMContentLoaded', () => {
    // 1. Parse Source Name from URL
    const parts = window.location.pathname.split('/');
    currentSource = decodeURIComponent(parts[parts.length - 1]);
    console.log("Initializing Ingest Controller for:", currentSource);

    // 2. Setup Filename Generator
    const filenameInput = document.getElementById('filename-input');
    const genName = () => {
        const cleanName = currentSource.replace(/[^a-zA-Z0-9]/g, '_').toLowerCase();
        const now = new Date();
        const ts = now.toISOString().replace(/[:.]/g, '-').slice(0, 19); // YYYY-MM-DDTHH-mm-ss
        return `${cleanName}_${ts}.mov`;
    };
    
    // Set initial name
    filenameInput.value = genName();
    
    // Bind generator button
    document.getElementById('btn-generate-name').onclick = () => {
        filenameInput.value = genName();
    };

    // 3. Bind Control Buttons
    document.getElementById('btn-start').onclick = () => sendControl('start');
    document.getElementById('btn-stop').onclick = () => sendControl('stop');
    document.getElementById('btn-split').onclick = () => sendControl('split');

    // 4. Start Loops
    setInterval(updateLivePreview, PREVIEW_INTERVAL);
    setInterval(checkStatus, STATUS_INTERVAL);
    
    // Initial status check
    checkStatus();
});

// --- LIVE PREVIEW LOOP ---
async function updateLivePreview() {
    if (!isPreviewRunning) return;
    
    const img = document.getElementById('live-feed-img');
    
    try {
        const res = await fetch(`${API_BASE}/snapshot/${encodeURIComponent(currentSource)}?width=${SNAPSHOT_W}&height=${SNAPSHOT_H}`);
        
        if (res.ok) {
            const data = await res.json();
            if (data.image) {
                img.src = `data:image/jpeg;base64,${data.image}`;
                
                // Optional: Simple FPS counter update
                // (In a real app, you'd calculate delta time)
            }
        }
    } catch (e) {
        // Silent fail to keep loop fast
    }
}

// --- STATUS CHECK LOOP ---
async function checkStatus() {
    try {
        const res = await fetch(`${API_BASE}/status`);
        if (!res.ok) return;
        
        const data = await res.json();
        // data.sessions is an array of strings: ["Source Name: RECORDING: file.mov"]
        
        // Find if OUR source is in that list
        const sessionString = data.sessions && data.sessions.find(s => s.startsWith(currentSource));
        
        updateUiState(!!sessionString, sessionString);

    } catch (e) {
        console.warn("Status check failed", e);
    }
}

function updateUiState(isRecording, sessionString) {
    const els = {
        status: document.getElementById('recording-status'),
        icon: document.getElementById('status-icon'),
        file: document.getElementById('active-filename'),
        btnStart: document.getElementById('btn-start'),
        btnStop: document.getElementById('btn-stop'),
        btnSplit: document.getElementById('btn-split')
    };

    if (isRecording) {
        // --- RECORDING STATE ---
        // Parse filename from string: "Source: RECORDING: filename.mov"
        const parts = sessionString.split(': ');
        const filename = parts.length >= 3 ? parts[2] : 'Unknown';

        els.status.textContent = "RECORDING";
        els.status.className = "text-3xl font-black text-red-500 tracking-tight animate-pulse";
        
        els.icon.className = "w-8 h-8 rounded-full bg-red-500 text-white flex items-center justify-center shadow-[0_0_15px_rgba(239,68,68,0.6)]";
        els.file.textContent = filename;

        // Disable Start, Enable Stop/Split
        els.btnStart.disabled = true;
        els.btnStart.className = "col-span-2 py-4 bg-gray-800 text-gray-600 font-bold rounded-xl cursor-not-allowed flex items-center justify-center gap-2 border border-gray-700";
        
        els.btnStop.disabled = false;
        els.btnStop.className = "py-4 bg-red-600 hover:bg-red-500 text-white font-bold rounded-xl shadow-lg shadow-red-900/40 transition transform active:scale-[0.98] flex flex-col items-center justify-center gap-1 cursor-pointer";
        
        els.btnSplit.disabled = false;
        els.btnSplit.className = "py-4 bg-yellow-600 hover:bg-yellow-500 text-white font-bold rounded-xl shadow-lg shadow-yellow-900/40 transition transform active:scale-[0.98] flex flex-col items-center justify-center gap-1 cursor-pointer";

    } else {
        // --- IDLE STATE ---
        els.status.textContent = "IDLE";
        els.status.className = "text-3xl font-black text-gray-500 tracking-tight";
        
        els.icon.className = "w-8 h-8 rounded-full border-2 border-gray-600 flex items-center justify-center text-gray-600";
        els.file.textContent = "---";

        // Enable Start, Disable Stop/Split
        els.btnStart.disabled = false;
        els.btnStart.className = "col-span-2 group relative py-4 bg-gradient-to-r from-emerald-600 to-green-600 hover:from-emerald-500 hover:to-green-500 text-white font-bold rounded-xl shadow-lg shadow-green-900/30 transition transform active:scale-[0.98] flex items-center justify-center gap-3 cursor-pointer";
        
        els.btnStop.disabled = true;
        els.btnStop.className = "py-4 bg-gray-800 border border-gray-600 text-gray-500 font-bold rounded-xl cursor-not-allowed flex flex-col items-center justify-center gap-1";
        
        els.btnSplit.disabled = true;
        els.btnSplit.className = "py-4 bg-gray-800 border border-gray-600 text-gray-500 font-bold rounded-xl cursor-not-allowed flex flex-col items-center justify-center gap-1";
    }
}

// --- CONTROL COMMANDS ---
async function sendControl(action) {
    const filename = document.getElementById('filename-input').value;
    const url = `${API_BASE}/record/${action}?source=${encodeURIComponent(currentSource)}&filename=${encodeURIComponent(filename)}`;
    
    try {
        const res = await fetch(url, { method: 'POST' });
        const data = await res.json();
        
        if (data.status !== "ok" && data.status !== "started" && data.status !== "stopped") {
            alert("Error: " + (data.detail || "Command failed"));
        } else {
            // Success: Force immediate status check to update UI
            checkStatus();
        }
    } catch (e) {
        alert("Network Error: " + e);
    }
}