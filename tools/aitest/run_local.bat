@echo off
rem Runs an aitest experiment in WSL with many games at once: run_local.bat EXPERIMENT.json [JOBS]
rem (paths are relative to the repository, e.g. tools/aitest/experiments/b1.json)
rem The release build is made the first time; to rebuild it after pulling, delete build\linux-x64-release\max-port
wsl.exe -- bash -c "cd /mnt/d/Games/max-dev && tools/aitest/run_local.sh %1 %2"
