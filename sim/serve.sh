#!/usr/bin/env bash
# Serve the built simulator at http://localhost:8000
cd "$(dirname "$0")/out" && exec python3 -m http.server "${PORT:-8000}"
