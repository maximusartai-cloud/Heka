#!/bin/sh
# Rebuilds MaxSetup.exe from the project root. Requires NSIS (makensis).
set -e
cd "$(dirname "$0")"
cp installer/max_setup.nsi .
makensis -V2 max_setup.nsi
rm max_setup.nsi
echo "Built MaxSetup.exe"
