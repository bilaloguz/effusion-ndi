const API_BASE = '/api';
const SNAPSHOT_W = 320;
const SNAPSHOT_H = 180;

async function fetchSources() {
    try {
        // Add timestamp to prevent browser caching
        const response = await fetch(`${API_BASE}/sources?t=${Date.now()}`);
        if (!response.ok) throw new Error("API not reachable.");
        
        const sources = await response.json();
        
        const statusBadge = document.getElementById('connection-status');
        if (statusBadge) {
            statusBadge.textContent = "ONLINE";
            statusBadge.className = "px-3 py-1 bg-green-600 rounded text-xs font-bold";
        }

        renderGrid(sources);
    } catch (error) {
        console.error("Failed to fetch sources:", error);
    }
}

function renderGrid(sources) {
    const grid = document.getElementById('sources-grid');
    if (!grid) return;
    
    // Check if we are currently showing the "Scanning" placeholder
    const isScanning = grid.firstElementChild && grid.firstElementChild.textContent.includes("Scanning");
    
    // Re-render if:
    // 1. We are still scanning
    // 2. The number of sources has changed
    // 3. The source names have changed (simple check)
    const currentCount = grid.childElementCount;
    const hasChanged = isScanning || currentCount !== sources.length;

    if (hasChanged) {
        grid.innerHTML = ''; 
        
        if (sources.length === 0) {
             grid.innerHTML = `
                <div class="col-span-full h-64 flex flex-col items-center justify-center border-2 border-dashed border-gray-800 rounded-xl text-gray-500 bg-gray-900/50">
                    <svg class="w-10 h-10 mb-3 text-gray-600 animate-spin" fill="none" viewBox="0 0 24 24">
                        <circle class="opacity-25" cx="12" cy="12" r="10" stroke="currentColor" stroke-width="4"></circle>
                        <path class="opacity-75" fill="currentColor" d="M4 12a8 8 0 018-8V0C5.373 0 0 5.373 0 12h4zm2 5.291A7.962 7.962 0 014 12H0c0 3.042 1.135 5.824 3 7.938l3-2.647z"></path>
                    </svg>
                    <span>No NDI sources found. Scanning...</span>
                </div>
             `;
             return;
        }

        sources.forEach(src => {
            const card = document.createElement('div');
            card.className = "source-card bg-gray-800 rounded-lg overflow-hidden shadow-lg border border-gray-700 relative hover:scale-[1.02] transition duration-200 cursor-pointer";
            
            // Navigate to Ingest view on click
            card.onclick = () => window.location.href = `/ingest/${encodeURIComponent(src.name)}`;

            card.innerHTML = `
                <div class="relative aspect-video bg-black">
                    <img id="img-${btoa(src.name)}" src="/static/placeholder.jpg" class="w-full h-full object-cover opacity-80 hover:opacity-100 transition">
                    <div class="absolute top-2 right-2 px-2 py-1 bg-black/70 rounded text-xs text-green-400 font-mono">LIVE</div>
                </div>
                <div class="p-3">
                    <h3 class="font-bold text-sm truncate text-gray-200" title="${src.name}">${src.name}</h3>
                    <p class="text-xs text-gray-500 font-mono mt-1">${src.ip}</p>
                </div>
            `;
            grid.appendChild(card);
        });
    }

    // Always update snapshots
    sources.forEach(src => updateSnapshot(src.name));
}

async function updateSnapshot(sourceName) {
    // Escape base64 to be a valid ID
    const imgId = `img-${btoa(sourceName)}`;
    const imgEl = document.getElementById(imgId);
    if (!imgEl) return;

    try {
        const res = await fetch(`${API_BASE}/snapshot/${encodeURIComponent(sourceName)}?width=${SNAPSHOT_W}&height=${SNAPSHOT_H}`);
        
        if (!res.ok) return;
        
        const data = await res.json();
        if (data.image) {
            imgEl.src = `data:image/jpeg;base64,${data.image}`;
        }
    } catch (e) {
        // console.warn(`Snapshot failed for ${sourceName}`);
    }
}

// --- Init ---
fetchSources();
setInterval(fetchSources, 5000);
setInterval(() => {
    document.querySelectorAll('.source-card h3').forEach(el => updateSnapshot(el.title));
}, 1000);