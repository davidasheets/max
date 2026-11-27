@echo off
rem A new run of the random AI search in its own results folder: run_random_ai.bat [SHARE] [SEED] [JOBS] [GAMES]
rem SHARE: percent chance a team changes each AI value (default 30); SEED: new (default) or a number to repeat or
rem continue a run; JOBS 0 = default; GAMES default 1000. See tools/aitest/run_random_ai.sh
wsl.exe -- bash -c "cd /mnt/d/Games/max-dev && tools/aitest/run_random_ai.sh %1 %2 %3 %4"
