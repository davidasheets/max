#!/bin/bash
# runs the experiments b1 to b5 one after the other (each can be restarted, finished games are skipped)
cd "$(dirname "$0")"
for e in ${@:-b1 b2 b3 b5 b4}; do
  python3 run.py experiments/$e.json --jobs 2 --sec-per-turn 6
  python3 aggregate.py results/$e --csv results/$e.csv --md results/$e.md
done
