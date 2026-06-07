#!/bin/bash
# ── Build nếu chưa có binary ──
if [ ! -f "build/sudoku_server" ]; then
  echo "[*] Building..."
  mkdir -p build && cd build
  cmake .. -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > /dev/null
  make -j4
  cd ..
fi

echo "======================================"
echo "  Sudoku Solver Server"
echo "  Mở trình duyệt: http://localhost:8080"
echo "======================================"

cd build && ./sudoku_server
