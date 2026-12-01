@echo off
rem Genetic search of AI weights: run_evolve.bat [SPEC] [GENERATIONS] [JOBS] [more evolve.py options, e.g. --stable-by yardstick]
rem SPEC: a spec file with forward slashes (default tools/aitest/specs/evolve/default.json); GENERATIONS: rounds (0 = the spec's);
rem JOBS: games at once (0 = default). Started again with the same spec name a stopped search goes on. See tools/aitest/run_evolve.sh
wsl.exe -- bash -c "cd /mnt/d/Games/max-dev && tools/aitest/run_evolve.sh %1 %2 %3 %4 %5 %6 %7 %8 %9"
