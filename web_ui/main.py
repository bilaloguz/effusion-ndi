import uvicorn
import os
from fastapi import FastAPI
from fastapi.staticfiles import StaticFiles
from fastapi.templating import Jinja2Templates
from starlette.requests import Request

# Import the API Router
from routers import api 

app = FastAPI(title="effusion NDI Manager")

# 1. Mount Static Files (CSS, JS, Images)
# This allows the browser to access files in /static like: http://localhost:8000/static/js/multiviewer.js
app.mount("/static", StaticFiles(directory="static"), name="static")

# 2. Setup Templates (HTML)
# This configures Jinja2 to look for HTML files in the 'templates' folder
templates = Jinja2Templates(directory="templates")

# 3. Include API Router
# This activates all the endpoints defined in routers/api.py (e.g. /api/sources)
app.include_router(api.router)

# --- WEB PAGE ROUTES ---

@app.get("/")
async def index(request: Request):
    """The Main Dashboard / Multiviewer"""
    # Renders web_ui/templates/multiviewer.html
    return templates.TemplateResponse("multiviewer.html", {"request": request})

@app.get("/ingest/{source_name}")
async def ingest_view(request: Request, source_name: str):
    """The Operator View for a specific camera."""
    # Renders web_ui/templates/ingest.html
    # We pass the source_name to the template so it knows which camera to control
    return templates.TemplateResponse("ingest.html", {
        "request": request,
        "source_name": source_name
    })

if __name__ == "__main__":
    # Ensure folders exist to prevent startup errors
    os.makedirs("static/css", exist_ok=True)
    os.makedirs("static/js", exist_ok=True)
    os.makedirs("templates", exist_ok=True)
    
    print("--- Effusion Web UI Starting on Port 8000 ---")
    # Listen on all interfaces (0.0.0.0) so you can access it from other machines
    uvicorn.run(app, host="0.0.0.0", port=8000)