import socket
import json
import base64
from typing import List, Dict, Optional, Union

# --- CONFIGURATION ---
# Must match the C++ Engine's listener settings
NDI_ENGINE_HOST = "127.0.0.1"
NDI_ENGINE_PORT = 5555
TIMEOUT = 3.0  # Seconds to wait for engine response

class IPCClient:
    def _send_command(self, payload: dict) -> dict:
        """
        Internal helper: Opens a socket, sends JSON, and waits for a JSON response.
        """
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
                s.settimeout(TIMEOUT)
                s.connect((NDI_ENGINE_HOST, NDI_ENGINE_PORT))
                
                # Send Command
                msg = json.dumps(payload)
                s.sendall(msg.encode('utf-8'))
                
                # Read Response
                # We loop to ensure we get the full message (critical for large snapshots)
                data = b""
                while True:
                    chunk = s.recv(4096)
                    if not chunk:
                        break
                    data += chunk
                    
                if not data:
                    return {"status": "error", "message": "Empty response from engine"}
                
                return json.loads(data.decode('utf-8'))
                
        except ConnectionRefusedError:
            # This happens if the C++ engine isn't running
            return {"status": "error", "message": "Engine unreachable (Connection Refused)"}
        except socket.timeout:
            return {"status": "error", "message": "Engine timed out"}
        except Exception as e:
            return {"status": "error", "message": f"Socket Error: {str(e)}"}

    # --- Public API Methods ---

    def list_sources(self) -> List[Dict[str, str]]:
        """Asks engine to scan network and return NDI sources."""
        resp = self._send_command({"command": "listSources"})
        if resp.get("status") == "ok":
            return resp.get("sources", [])
        return []

    def get_status(self) -> List[str]:
        """Returns a list of status strings for all active sessions."""
        resp = self._send_command({"command": "status"})
        if resp.get("status") == "ok":
            return resp.get("sessions", []) 
        return []

    def start_recording(self, source: str, filename: str) -> bool:
        """Starts a recording session for a specific source."""
        resp = self._send_command({
            "command": "start",
            "source": source,
            "filename": filename
        })
        return resp.get("status") == "ok"

    def stop_recording(self, source: str) -> bool:
        """Stops the recording session for a specific source."""
        resp = self._send_command({
            "command": "stop",
            "source": source
        })
        return resp.get("status") == "ok"

    def split_recording(self, source: str) -> bool:
        """Triggers a seamless file split/rotation."""
        resp = self._send_command({
            "command": "split",
            "source": source
        })
        return resp.get("status") == "ok"

    def get_snapshot(self, source: str, width: int = 480, height: int = 270) -> Optional[str]:
        """
        Requests a JPEG snapshot. 
        Returns: Base64 string of the image, or None if failed.
        """
        resp = self._send_command({
            "command": "snapshot",
            "source": source,
            "width": width,
            "height": height
        })
        if resp.get("status") == "ok":
            return resp.get("image_base64")
        return None