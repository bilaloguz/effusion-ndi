#!/bin/bash

# 1. Move into the build directory
cd cpp_engine/build || { echo "Build folder not found!"; exit 1; }

# 2. Set the Library Path
export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:../vendor/ndi_sdk/lib/x86_64-linux-gnu

# 3. Run the Engine (using 'exec' to replace the shell)
# This ensures Ctrl+C goes directly to the C++ app, not the script.
exec ./ndi_engine "$@"