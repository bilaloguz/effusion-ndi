Setup and Installation
1. Prerequisites (Linux)

You must have the following system dependencies installed:
Bash

# Core build tools, CMake, and FFmpeg development headers
sudo apt update
sudo apt install -y build-essential cmake pkg-config libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libswresample-dev
# NDI SDK libraries (assuming you have the SDK tarball: Install_NDI_SDK_v6_Linux.tar.gz)

2. C++ Engine Build

    Extract NDI SDK Components: (This script moves the essential lib and include headers to the vendor/ folder.)
    Bash

cd cpp_engine
chmod +x setup_ndi.sh
./setup_ndi.sh

Compile the Engine:
Bash

    mkdir build
    cd build
    cmake ..
    make

    The executable ndi_engine is created in this build directory.

3. Python Web UI Setup

    Create Virtual Environment:
    Bash

python3 -m venv venv
source venv/bin/activate

Install Dependencies: (Installs FastAPI, Uvicorn, Jinja2, etc.)
Bash

    pip install -r requirements.txt

Usage and Control
1. Launch the Service (Terminal 1)

This runs the compiled C++ daemon and sets the necessary LD_LIBRARY_PATH.
Bash

# From the project root:
./run.sh

The service will start and log: IPC Server listening on port 5555.
2. Control via API (Terminal 2 or Browser)

You can control the engine either through raw JSON commands (for testing) or via the Web UI (for production).
Primary IPC Commands (JSON over TCP)
Command	Action	Payload Example
listSources	Scans the network for NDI sources.	{"command": "listSources"}
start	Starts a new recording session.	{"command": "start", "source": "Cam 1 PGM", "filename": "rec1.mov"}
stop	Stops a specific session.	{"command": "stop", "source": "Cam 1 PGM"}
stop	Stops ALL active sessions.	{"command": "stop", "source": ""}
split	Forces file rotation (splits at next keyframe).	{"command": "split", "source": "Cam 1 PGM"}
status	Returns a list of all active recording sessions.	{"command": "status"}
3. Launch Web UI

To use the visual interface:
Bash

# From the web_ui folder:
cd web_ui
uvicorn main:app --reload

Navigate to http://127.0.0.1:8000/ in your browser to view the Multiviewer dashboard.