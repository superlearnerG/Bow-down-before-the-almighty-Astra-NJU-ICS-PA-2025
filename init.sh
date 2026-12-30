#!/bin/bash
# The source tree already contains the course subprojects. Never change
# login files or global development environments.
set -eu
cd "$(dirname "$0")"
for project in nemu abstract-machine am-kernels fceux-am nanos-lite navy-apps; do
  test -d "$project" || { echo "Missing $project" >&2; exit 1; }
done
if [[ ${1:-} == tools ]]; then
  exec python3 tools/bootstrap.py
fi
echo 'Sources are ready. Use ./pa build, ./pa run or ./pa test-full.'
