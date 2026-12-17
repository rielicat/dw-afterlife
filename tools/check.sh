#!/bin/sh
# Builds, then plays a scripted session and leaves screenshots in Saved/Demo. Needs UE_ROOT.
cd "$(dirname "$0")/.." || exit 1
cmd //c "tools\\build.bat" | grep -E 'error|Total execution'
rm -rf Saved/Demo
"$UE_ROOT/Engine/Binaries/Win64/UnrealEditor.exe" "$(pwd -W)/DWAfterlife.uproject" -game -windowed -ResX=1600 -ResY=900 -DWDemo -DWSeed=11 -unattended -nosplash -nosound -log=demo.log
grep -E 'DWDEMO|Error:|Fatal|Assert' Saved/Logs/demo.log
ls Saved/Demo
