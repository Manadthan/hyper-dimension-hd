#!/usr/bin/env bash
# Lance le ROM Analyzer. Exemples : scripts/analyze.sh ; scripts/analyze.sh identify ; scripts/analyze.sh verify
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
PYTHONPATH="$root/tools" exec python3 -m rom_analyzer "$@"
