@echo off
rem Runs every spec of a test plan folder in WSL: run_plan.bat tools/aitest/specs/plan1 [JOBS] [FILTER] [TIMEOUT]
rem JOBS 0 = default, FILTER all = every spec, TIMEOUT = seconds per game for every game (e.g. 1600)
rem See tools/aitest/run_plan.sh and docs/plans/ai-test-plan-1.md
wsl.exe -- bash -c "cd /mnt/d/Games/max-dev && tools/aitest/run_plan.sh %1 %2 %3 %4"
