# Sudoku Solver — C++ Backend + HTML Frontend

## Kiến trúc

```
Browser (web/index.html)
    │
    ├── GET  /api/board?difficulty=...  ──► C++ server ──► sugoku.onrender.com
    └── POST /solve { board, algorithm } ──► C++ server (giải 3 thuật toán)
```

## Cấu trúc project

```
sudoku_project/
├── src/
│   ├── main.cpp        ← HTTP server, routes
│   └── solver.cpp      ← 3 thuật toán giải
├── include/
│   ├── solver.h        ← khai báo struct, hàm
│   └── httplib.h       ← HTTP server (POSIX socket)
├── web/
│   └── index.html      ← Giao diện trực quan hoá
├── CMakeLists.txt
└── run.sh
```

## Yêu cầu

- GCC/G++ hỗ trợ C++17
- CMake >= 3.14
- Kết nối internet (để gọi API sugoku)

## Build

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j4
```

## Chạy

```bash
./run.sh
# Hoặc thủ công:
cd build && ./sudoku_server
# Sau đó mở trình duyệt: http://localhost:8080
```

## 3 Thuật toán

| Thuật toán           | Ý tưởng                             | File     |
|----------------------|--------------------------------------|----------|
| Backtracking (BT)    | Thử tuần tự, quay lui khi sai        | solver.cpp phần 2 |
| Forward Checking (FC)| Kiểm tra ô liên quan trước khi sâu   | solver.cpp phần 3 |
| MRV                  | Chọn ô có ít lựa chọn nhất           | solver.cpp phần 4 |

## API Server

| Endpoint              | Method | Mô tả                            |
|-----------------------|--------|----------------------------------|
| `/`                   | GET    | Trả về web/index.html            |
| `/api/board`          | GET    | Proxy lấy đề từ sugoku.onrender.com |
| `/solve`              | POST   | Giải Sudoku, trả về steps + stats |

### POST /solve — Request
```json
{
  "board": [[5,3,0,...], ...],
  "algorithm": "bt" | "fc" | "mrv"
}
```

### POST /solve — Response
```json
{
  "algorithm": "mrv",
  "stats": { "steps": 142, "backtracks": 3, "time_ms": 1 },
  "solution": [[5,3,4,...], ...],
  "steps": [
    { "r": 0, "c": 2, "v": 4, "type": "place" },
    { "r": 1, "c": 0, "v": 6, "type": "place" },
    { "r": 1, "c": 3, "v": 0, "type": "backtrack" },
    ...
  ]
}
```
