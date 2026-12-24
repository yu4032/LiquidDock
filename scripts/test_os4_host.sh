#!/usr/bin/env bash
# Linux-side tests only: the real ARM64 backend is compiled separately by CI.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tests=(
  process_gate elf_named_symbol maml_elf_symbol executable_range hook_page_pin sha256
  grid_conf folder_size_policy glass_light_sample hm_transition
  screen_rotation_cal screen_rotation_math layout_memory layout_changes layout_recovery_checkpoint
  layout_load layout_runtime layout_cold_reflow_checkpoint frb_layout_isolation
  glass_filter_lifetime prismal_glass prismal_folder_sampling icon_sf_render_policy icon_sf_return icon_sf_source icon_sf_probe preview_diag_policy preview_owner preview_lattice preview_source preview_style preview_scene_tree preview_motion preview_motion_ui preview_mini icon_exterior_clip icon_shadow_diag
)
for test in "${tests[@]}"; do
  sources=("os4/tests/${test}_test.c")
  if [[ "$test" == process_gate ]]; then sources+=(os4/native/process_gate.c); fi
  flags=()
  case "$test" in
    frb_layout_isolation|glass_filter_lifetime|prismal_glass|prismal_folder_sampling|icon_sf_return|icon_sf_source|preview_owner|preview_lattice|preview_motion) flags+=(-O2 -pthread) ;;
  esac
  echo "=== ${test}_test ==="
  "${CC:-cc}" -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Ios4/native \
    "${flags[@]}" "${sources[@]}" -lm -ldl -o "$work/$test"
  "$work/$test"
done
python3 -m unittest discover -s os4/tests -p 'test_*.py' -v
