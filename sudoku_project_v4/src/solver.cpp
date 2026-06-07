/*
 * ============================================================
 * solver.cpp — Triển khai 3 thuật toán giải Sudoku
 *              + Hàm tạo đề Sudoku (không cần API ngoài)
 * ============================================================
 */

#include "solver.h"
#include <chrono>
#include <sstream>
#include <stdexcept>
#include <climits>
#include <random>
#include <algorithm>

// ════════════════════════════════════════════════════════════
//  PHẦN 1 — HÀM TIỆN ÍCH CHUNG
// ════════════════════════════════════════════════════════════

// Kiểm tra số num có hợp lệ tại (r, c) không
static bool isValid(const Board& b, int r, int c, int num) {
    for (int i = 0; i < 9; i++)
        if (b[r][i] == num) return false;
    for (int i = 0; i < 9; i++)
        if (b[i][c] == num) return false;
    int br = (r / 3) * 3, bc = (c / 3) * 3;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (b[br + i][bc + j] == num) return false;
    return true;
}

// Đếm số lựa chọn hợp lệ tại ô (r, c)
static int countOptions(const Board& b, int r, int c) {
    int cnt = 0;
    for (int n = 1; n <= 9; n++)
        if (isValid(b, r, c, n)) cnt++;
    return cnt;
}

// ─── Parse JSON đơn giản ─────────────────────────────────────
Board parseBoard(const std::string& json) {
    Board board(9, std::vector<int>(9, 0));
    int row = 0, col = 0;
    bool inBoard = false;
    for (size_t i = 0; i < json.size(); i++) {
        char ch = json[i];
        if (!inBoard && json.substr(i, 7) == "\"board\"") inBoard = true;
        if (!inBoard) continue;
        if (ch >= '0' && ch <= '9') {
            if (row < 9 && col < 9) {
                board[row][col] = ch - '0';
                col++;
                if (col == 9) { col = 0; row++; }
            }
        }
    }
    if (row < 9) throw std::runtime_error("Board khong hop le");
    return board;
}

std::string parseAlgorithm(const std::string& json) {
    auto pos = json.find("\"algorithm\"");
    if (pos == std::string::npos) return "bt";
    auto q1 = json.find('"', pos + 12);
    auto q2 = json.find('"', q1 + 1);
    if (q1 == std::string::npos || q2 == std::string::npos) return "bt";
    return json.substr(q1 + 1, q2 - q1 - 1);
}

// ─── Chuyển kết quả sang JSON ────────────────────────────────
std::string resultToJson(const SolveResult& r) {
    std::ostringstream out;
    out << "{";
    out << "\"algorithm\":\"" << r.algorithm << "\",";
    out << "\"stats\":{";
    out << "\"steps\":"      << r.totalSteps  << ",";
    out << "\"backtracks\":" << r.backtracks  << ",";
    out << "\"time_ms\":"    << r.timeMs      << ",";
    out << "\"time_us\":"    << r.timeUs;
    out << "},";

    out << "\"solution\":[";
    for (int i = 0; i < 9; i++) {
        out << "[";
        for (int j = 0; j < 9; j++) {
            out << r.solution[i][j];
            if (j < 8) out << ",";
        }
        out << "]";
        if (i < 8) out << ",";
    }
    out << "],";

    out << "\"steps\":[";
    for (size_t i = 0; i < r.steps.size(); i++) {
        const auto& s = r.steps[i];
        out << "{";
        out << "\"r\":"    << s.row   << ",";
        out << "\"c\":"    << s.col   << ",";
        out << "\"v\":"    << s.value << ",";
        out << "\"type\":\"" << s.type << "\"";
        if (s.type == "mrv_select") out << ",\"opts\":" << s.opts;
        out << "}";
        if (i < r.steps.size() - 1) out << ",";
    }
    out << "]}";
    return out.str();
}

// ════════════════════════════════════════════════════════════
//  PHẦN 2 — SINH ĐỀ SUDOKU (thay thế sugoku API)
// ════════════════════════════════════════════════════════════
/*
 * Cách hoạt động gồm 2 giai đoạn:
 *
 * Giai đoạn 1 — Tạo bảng hoàn chỉnh (fillBoard):
 *   Dùng Backtracking với thứ tự số ngẫu nhiên để tạo
 *   một bảng Sudoku 9×9 hợp lệ, đã điền đủ 81 ô.
 *
 * Giai đoạn 2 — Khoét lỗ tạo đề (digHoles):
 *   Lần lượt xóa các ô theo thứ tự ngẫu nhiên.
 *   Sau mỗi lần xóa, kiểm tra bảng vẫn có đúng 1 lời giải.
 *   Nếu có nhiều hơn 1 lời giải → không xóa ô đó.
 *   Dừng khi đã xóa đủ số ô theo độ khó:
 *     Easy:   ~35 ô trống (46 ô cho sẵn)
 *     Medium: ~45 ô trống (36 ô cho sẵn)
 *     Hard:   ~55 ô trống (26 ô cho sẵn)
 */

// Đếm số lời giải của bảng (dừng sớm khi > 1)
static int countSolutions(Board b, int limit = 2) {
    // Tìm ô trống đầu tiên
    int row = -1, col = -1;
    for (int r = 0; r < 9 && row == -1; r++)
        for (int c = 0; c < 9 && row == -1; c++)
            if (b[r][c] == 0) { row = r; col = c; }

    if (row == -1) return 1; // Không còn ô trống → 1 lời giải

    int count = 0;
    for (int num = 1; num <= 9; num++) {
        if (!isValid(b, row, col, num)) continue;
        b[row][col] = num;
        count += countSolutions(b, limit);
        if (count >= limit) return count; // Dừng sớm khi đủ
        b[row][col] = 0;
    }
    return count;
}

// Giai đoạn 1: Tạo bảng hoàn chỉnh bằng Backtracking ngẫu nhiên
static bool fillBoard(Board& b, std::mt19937& rng) {
    int row = -1, col = -1;
    for (int r = 0; r < 9 && row == -1; r++)
        for (int c = 0; c < 9 && row == -1; c++)
            if (b[r][c] == 0) { row = r; col = c; }

    if (row == -1) return true; // Bảng đã đầy

    // Tạo danh sách số 1–9 theo thứ tự NGẪU NHIÊN
    // → Mỗi lần gọi tạo ra bảng khác nhau
    std::vector<int> nums = {1,2,3,4,5,6,7,8,9};
    std::shuffle(nums.begin(), nums.end(), rng);

    for (int num : nums) {
        if (!isValid(b, row, col, num)) continue;
        b[row][col] = num;
        if (fillBoard(b, rng)) return true;
        b[row][col] = 0;
    }
    return false;
}

// Giai đoạn 2: Khoét lỗ tạo đề theo độ khó
static void digHoles(Board& b, int holes, std::mt19937& rng) {
    // Tạo danh sách tất cả 81 vị trí, xáo trộn ngẫu nhiên
    std::vector<std::pair<int,int>> cells;
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 9; c++)
            cells.push_back({r, c});
    std::shuffle(cells.begin(), cells.end(), rng);

    int removed = 0;
    for (auto& [r, c] : cells) {
        if (removed >= holes) break;

        int backup = b[r][c];
        b[r][c] = 0; // Thử xóa ô này

        // Kiểm tra bảng sau khi xóa vẫn có đúng 1 lời giải
        if (countSolutions(b) == 1) {
            removed++; // Xóa được → giữ nguyên ô trống
        } else {
            b[r][c] = backup; // Xóa làm mất tính duy nhất → khôi phục
        }
    }
}

// Hàm chính: tạo đề Sudoku theo độ khó
// Trả về JSON dạng: {"board": [[...],...]}
std::string generateBoard(const std::string& difficulty) {
    // Seed ngẫu nhiên theo thời gian → mỗi lần khác nhau
    std::mt19937 rng(
        std::chrono::high_resolution_clock::now()
            .time_since_epoch().count()
    );

    // Xác định số lỗ cần khoét theo độ khó
    int holes;
    if      (difficulty == "easy")   holes = 35;
    else if (difficulty == "hard")   holes = 55;
    else if (difficulty == "random") holes = 30 + (rng() % 26); // 30–55
    else                             holes = 45; // medium

    // Giai đoạn 1: Tạo bảng hoàn chỉnh
    Board b(9, std::vector<int>(9, 0));
    fillBoard(b, rng);

    // Giai đoạn 2: Khoét lỗ
    digHoles(b, holes, rng);

    // Chuyển board sang JSON
    std::ostringstream out;
    out << "{\"board\":[";
    for (int r = 0; r < 9; r++) {
        out << "[";
        for (int c = 0; c < 9; c++) {
            out << b[r][c];
            if (c < 8) out << ",";
        }
        out << "]";
        if (r < 8) out << ",";
    }
    out << "]}";
    return out.str();
}

// ════════════════════════════════════════════════════════════
//  PHẦN 3 — THUẬT TOÁN 1: BACKTRACKING THUẦN TÚY
// ════════════════════════════════════════════════════════════
/*
 * Ý tưởng:
 *   - Tìm ô trống đầu tiên theo thứ tự từ trái sang phải, trên xuống dưới
 *   - Thử lần lượt các số từ 1 đến 9
 *   - Nếu hợp lệ: đặt vào và đệ quy tiếp
 *   - Nếu không có số nào hợp lệ: trả về false (backtrack)
 *
 * Độ phức tạp: O(9^m) với m là số ô trống
 */

static bool btSolve(Board& b, std::vector<Step>& steps, int& backtracks) {
    int row = -1, col = -1;
    for (int r = 0; r < 9 && row == -1; r++)
        for (int c = 0; c < 9 && row == -1; c++)
            if (b[r][c] == 0) { row = r; col = c; }

    if (row == -1) return true;

    for (int num = 1; num <= 9; num++) {
        if (isValid(b, row, col, num)) {
            b[row][col] = num;
            steps.push_back({row, col, num, "place", 0});

            if (btSolve(b, steps, backtracks)) return true;

            b[row][col] = 0;
            backtracks++;
            steps.push_back({row, col, 0, "backtrack", 0});
        }
    }
    return false;
}

SolveResult solveBacktracking(Board board) {
    SolveResult result;
    result.algorithm  = "bt";
    result.solution   = board;
    result.backtracks = 0;

    auto t0 = std::chrono::high_resolution_clock::now();
    btSolve(result.solution, result.steps, result.backtracks);
    auto t1 = std::chrono::high_resolution_clock::now();

    result.totalSteps = (int)result.steps.size();
    result.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    result.timeUs = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    return result;
}

// ════════════════════════════════════════════════════════════
//  PHẦN 4 — THUẬT TOÁN 2: BACKTRACKING + FORWARD CHECKING
// ════════════════════════════════════════════════════════════
/*
 * Ý tưởng:
 *   - Sau khi đặt số vào ô (r, c), kiểm tra tất cả ô liên quan
 *   - Nếu có ô không còn giá trị hợp lệ → backtrack ngay
 */

static bool fcHasOptions(const Board& b, int r, int c) {
    for (int n = 1; n <= 9; n++)
        if (isValid(b, r, c, n)) return true;
    return false;
}

static bool fcCheckConsistency(const Board& b, int row, int col) {
    for (int c = 0; c < 9; c++)
        if (b[row][c] == 0 && !fcHasOptions(b, row, c)) return false;
    for (int r = 0; r < 9; r++)
        if (b[r][col] == 0 && !fcHasOptions(b, r, col)) return false;
    int br = (row / 3) * 3, bc = (col / 3) * 3;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (b[br+i][bc+j] == 0 && !fcHasOptions(b, br+i, bc+j)) return false;
    return true;
}

static bool fcSolve(Board& b, std::vector<Step>& steps, int& backtracks) {
    int row = -1, col = -1;
    for (int r = 0; r < 9 && row == -1; r++)
        for (int c = 0; c < 9 && row == -1; c++)
            if (b[r][c] == 0) { row = r; col = c; }

    if (row == -1) return true;

    for (int num = 1; num <= 9; num++) {
        if (!isValid(b, row, col, num)) continue;

        b[row][col] = num;
        steps.push_back({row, col, num, "place", 0});

        if (fcCheckConsistency(b, row, col)) {
            if (fcSolve(b, steps, backtracks)) return true;
        }

        b[row][col] = 0;
        backtracks++;
        steps.push_back({row, col, 0, "backtrack", 0});
    }
    return false;
}

SolveResult solveForwardChecking(Board board) {
    SolveResult result;
    result.algorithm  = "fc";
    result.solution   = board;
    result.backtracks = 0;

    auto t0 = std::chrono::high_resolution_clock::now();
    fcSolve(result.solution, result.steps, result.backtracks);
    auto t1 = std::chrono::high_resolution_clock::now();

    result.totalSteps = (int)result.steps.size();
    result.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    result.timeUs = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    return result;
}

// ════════════════════════════════════════════════════════════
//  PHẦN 5 — THUẬT TOÁN 3: BACKTRACKING + MRV
// ════════════════════════════════════════════════════════════
/*
 * Ý tưởng:
 *   - Luôn chọn ô có ít lựa chọn hợp lệ nhất để điền trước
 *   - Ô còn 0 lựa chọn → phát hiện bế tắc ngay lập tức
 */

static bool mrvSolve(Board& b, std::vector<Step>& steps, int& backtracks) {
    int bestRow = -1, bestCol = -1, minOpts = INT_MAX;

    for (int r = 0; r < 9; r++) {
        for (int c = 0; c < 9; c++) {
            if (b[r][c] != 0) continue;
            int opts = countOptions(b, r, c);
            if (opts == 0) return false; // Bế tắc ngay
            if (opts < minOpts) {
                minOpts = opts;
                bestRow = r;
                bestCol = c;
            }
        }
    }

    if (bestRow == -1) return true; // Không còn ô trống

    steps.push_back({bestRow, bestCol, 0, "mrv_select", minOpts});

    for (int num = 1; num <= 9; num++) {
        if (!isValid(b, bestRow, bestCol, num)) continue;

        b[bestRow][bestCol] = num;
        steps.push_back({bestRow, bestCol, num, "place", 0});

        if (mrvSolve(b, steps, backtracks)) return true;

        b[bestRow][bestCol] = 0;
        backtracks++;
        steps.push_back({bestRow, bestCol, 0, "backtrack", 0});
    }
    return false;
}

SolveResult solveMRV(Board board) {
    SolveResult result;
    result.algorithm  = "mrv";
    result.solution   = board;
    result.backtracks = 0;

    auto t0 = std::chrono::high_resolution_clock::now();
    mrvSolve(result.solution, result.steps, result.backtracks);
    auto t1 = std::chrono::high_resolution_clock::now();

    result.totalSteps = (int)result.steps.size();
    result.timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    result.timeUs = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    return result;
}
