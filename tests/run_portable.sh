#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
for test in tests/test_*.cpp; do
  flags=()
  case "$test" in
    *_start.cpp) flags+=(-no-pie) ;;
    *test_hooks.cpp) flags+=(-fPIE -pie) ;;
  esac
  echo ">>> $test"
  g++ -std=c++17 -O2 -Wall -Wextra -Werror "${flags[@]}" "$test" -o "$tmp/t"
  if [[ "$test" == *world_contact.cpp ]]; then
    echo '0 0 0 4 0 0 1 4 0' | "$tmp/t"
  else
    "$tmp/t"
  fi
done
