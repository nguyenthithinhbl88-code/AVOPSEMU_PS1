#!/usr/bin/env bash
# Lệnh CLI tối ưu cho GitHub Codespaces (chỉ build/chạy ps1_lab).
#
#   tools/codespaces.sh build        build nhanh: Ninja + ccache + chỉ target ps1_lab
#   tools/codespaces.sh pgo          build PGO (GENERATE -> chạy mẫu -> USE), nhanh hơn ~5-10%
#   tools/codespaces.sh run  [args]  chạy ps1_lab (ưu tiên bản PGO), ví dụ: run --exe examples/catch_stars.exe --steps 100000000 --stats on
#   tools/codespaces.sh bench        đo MIPS trên các ví dụ có sẵn (lấy lần tốt nhất trong 3 lần)
#   tools/codespaces.sh clean        xoá thư mục build
#
# Biến môi trường: JOBS (số tiến trình build, mặc định nproc), BIN (ép dùng một file ps1_lab có sẵn).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
JOBS="${JOBS:-$(nproc)}"
REL_DIR="build/codespaces"
PGO_DIR="build/pgo"

have() { command -v "$1" >/dev/null 2>&1; }

# Cài công cụ còn thiếu (Ninja, ccache). Bỏ qua nếu không có quyền sudo/apt.
ensure_tools() {
  local missing=()
  have ninja   || missing+=(ninja-build)
  have ccache  || missing+=(ccache)
  have cmake   || missing+=(cmake)
  if ((${#missing[@]})); then
    echo ">> Cài thêm: ${missing[*]}"
    (sudo -n true 2>/dev/null && sudo apt-get update -qq && sudo apt-get install -y -qq "${missing[@]}") \
      || echo ">> Không cài được tự động, sẽ dùng công cụ sẵn có."
  fi
}

# Cờ CMake chung. Ninja và ccache chỉ dùng khi có.
cmake_args() {
  local args=(-DCMAKE_BUILD_TYPE=Release)
  have ninja && args+=(-G Ninja)
  echo "${args[@]}"
}

configure_build() { # $1=thư mục build, $2=dùng ccache (1/0), $3...=cờ thêm
  local dir="$1" use_ccache="$2"; shift 2
  local extra=()
  if [[ "$use_ccache" == 1 ]] && have ccache; then
    extra+=(-DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
    export CCACHE_COMPRESS=1 CCACHE_MAXSIZE="${CCACHE_MAXSIZE:-1G}"
  fi
  # shellcheck disable=SC2046
  cmake -S . -B "$dir" $(cmake_args) "${extra[@]}" "$@"
  cmake --build "$dir" --target ps1_lab -j "$JOBS"
}

find_bin() {
  if [[ -n "${BIN:-}" ]]; then echo "$BIN"; return; fi
  for d in "$PGO_DIR" "$REL_DIR" build/linux-release; do
    [[ -x "$d/ps1_lab" ]] && { echo "$d/ps1_lab"; return; }
  done
  echo "Chưa có ps1_lab. Chạy: tools/codespaces.sh build" >&2; return 1
}

cmd_build() {
  ensure_tools
  configure_build "$REL_DIR" 1
  have ccache && ccache -s | head -n 6 || true
  echo ">> Xong: $REL_DIR/ps1_lab"
}

cmd_pgo() {
  ensure_tools
  rm -rf "$PGO_DIR"
  echo ">> [1/3] Build bản thu profile"
  configure_build "$PGO_DIR" 0 -DAVOPSEMU_PGO=GENERATE
  echo ">> [2/3] Chạy mẫu để thu profile"
  local b="$PGO_DIR/ps1_lab"
  "$b" --exe examples/catch_stars.exe --steps 30000000 >/dev/null 2>&1 || true
  "$b" --exe examples/dma_polygon.exe --steps 30000000 >/dev/null 2>&1 || true
  "$b" --bios examples/boot_test_rom.bin --disc examples/catch_stars.cue --steps 30000000 >/dev/null 2>&1 || true
  echo ">> [3/3] Build lại với profile (cùng thư mục build)"
  configure_build "$PGO_DIR" 0 -DAVOPSEMU_PGO=USE
  echo ">> Xong: $PGO_DIR/ps1_lab"
}

cmd_run() {
  exec "$(find_bin)" "$@"
}

cmd_bench() {
  local b; b="$(find_bin)"
  echo "Binary: $b"
  local names=("catch_stars.exe" "dma_polygon.exe" "bios+disc")
  local argsets=(
    "--exe examples/catch_stars.exe"
    "--exe examples/dma_polygon.exe"
    "--bios examples/boot_test_rom.bin --disc examples/catch_stars.cue"
  )
  local i best m
  for i in "${!names[@]}"; do
    best=0
    for _ in 1 2 3; do
      # shellcheck disable=SC2086
      m="$("$b" ${argsets[$i]} --steps 100000000 --stats on 2>&1 | grep -oP 'MIPS=\K[0-9.]+' | head -n1 || echo 0)"
      best="$(awk -v a="${m:-0}" -v b="$best" 'BEGIN{print (a>b)?a:b}')"
    done
    printf "%-16s %8s MIPS\n" "${names[$i]}" "$best"
  done
}

case "${1:-}" in
  build) cmd_build ;;
  pgo)   cmd_pgo ;;
  run)   shift; cmd_run "$@" ;;
  bench) cmd_bench ;;
  clean) rm -rf "$REL_DIR" "$PGO_DIR"; echo ">> Đã xoá build/codespaces và build/pgo" ;;
  *) sed -n '2,12p' "$0"; exit 1 ;;
esac
