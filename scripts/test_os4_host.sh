#!/usr/bin/env bash
# Linux-side tests only: the real ARM64 backend is compiled separately by CI.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# Discover every native fixture; only exceptional compile requirements are listed below.
# Restricted hosts can explicitly exercise the synthetic heap instead of process_vm_readv.
case "${LD_LAYOUT_FIXTURE_READ:-0}" in
  0) ;;
  1) echo "NOTE: layout tests use registered synthetic heap reads, not process_vm_readv" ;;
  *) echo "LD_LAYOUT_FIXTURE_READ must be 0 or 1" >&2; exit 2 ;;
esac
shopt -s nullglob
test_files=(os4/tests/*_test.c)
(( ${#test_files[@]} > 0 )) || { echo "No native test fixtures found" >&2; exit 1; }
for source in "${test_files[@]}"; do
  test="${source##*/}"
  test="${test%_test.c}"
  sources=("$source")
  if [[ "$test" == process_gate ]]; then sources+=(os4/native/process_gate.c); fi
  flags=()
  case "$test" in
    frb_layout_isolation|glass_filter_lifetime|prismal_glass|prismal_folder_sampling|icon_sf_return|icon_sf_source|preview_owner|preview_lattice|preview_motion) flags+=(-O2 -pthread) ;;
  esac
  if [[ "${LD_LAYOUT_FIXTURE_READ:-0}" == 1 ]]; then
    case "$test" in
      layout_load|layout_runtime|layout_cold_reflow_checkpoint|frb_layout_isolation) flags+=(-DLD_LAYOUT_FIXTURE_READ) ;;
    esac
  fi
  echo "=== ${test}_test ==="
  "${CC:-cc}" -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Ios4/native \
    "${flags[@]}" "${sources[@]}" -lm -ldl -o "$work/$test"
  "$work/$test"
done
python3 -m unittest discover -s os4/tests -p 'test_*.py' -v
