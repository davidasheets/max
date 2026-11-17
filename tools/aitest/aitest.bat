@echo off
rem The AI test games from Windows (they run in WSL), see tools\aitest\README.md:
rem   tools\aitest\aitest.bat run tools/aitest/specs/example.json [JOBS]
rem   tools\aitest\aitest.bat report example
rem   tools\aitest\aitest.bat game tools/aitest/specs/plan1/p1_a_noise.json p1_a_noise_green_3_s108_r0
wsl.exe -- bash -c "cd /mnt/d/Games/max-dev && tools/aitest/aitest.sh %1 %2 %3"
