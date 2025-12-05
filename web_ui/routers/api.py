from fastapi import APIRouter, HTTPException
from typing import List, Optional
# Import the client from the parent directory
from ipc_client import IPCClient 

router = APIRouter(prefix="/api", tags=["API"])
ipc = IPCClient()

@router.get("/health")
def health_check():
    """Simple check to see if C++ engine is reachable."""
    try:
        # Attempt a lightweight command to verify connection
        ipc.get_status() 
        return {"status": "online", "engine": "Reachable"}
    except:
        return {"status": "offline", "detail": "C++ Engine unreachable"}

# --- 1. MONITORING ENDPOINTS ---

@router.get("/sources")
def get_sources():
    """Used by Multiviewer to populate the grid."""
    return ipc.list_sources()

@router.get("/snapshot/{source_name}")
def get_snapshot(source_name: str, width: int = 320, height: int = 180):
    """
    Returns a JSON object with a Base64 image.
    Multiviewer calls this @ 1 FPS. Operator calls this @ 20 FPS.
    """
    # Note: source_name is passed in the URL, so it must be URL-encoded by the frontend
    b64_data = ipc.get_snapshot(source_name, width, height)
    
    if not b64_data:
        raise HTTPException(status_code=404, detail="Source not found or silent.")
    
    return {"image": b64_data}

# --- 2. CONTROL ENDPOINTS ---

@router.post("/record/start")
def start_record(source: str, filename: str):
    """Start recording a specific source."""
    if not filename.endswith(".mov"):
        filename += ".mov"
    
    success = ipc.start_recording(source, filename)
    if not success:
        raise HTTPException(status_code=500, detail="Failed to start recording.")
    return {"status": "started", "source": source, "file": filename}

@router.post("/record/stop")
def stop_record(source: str):
    """Stop recording a specific source."""
    success = ipc.stop_recording(source)
    if not success:
        raise HTTPException(status_code=500, detail="Failed to stop recording.")
    return {"status": "stopped", "source": source}

@router.post("/record/split")
def split_record(source: str):
    """Seamlessly rotate file for a specific source."""
    success = ipc.split_recording(source)
    if not success:
        raise HTTPException(status_code=500, detail="Failed to split file.")
    return {"status": "split_requested", "source": source}

@router.get("/status")
def get_recording_status():
    """Returns list of active sessions for the dashboard."""
    return ipc.get_status()