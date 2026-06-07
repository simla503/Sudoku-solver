#pragma once
#include <vector>
#include <string>

using Board = std::vector<std::vector<int>>;

struct Step {
    int row, col, value;
    std::string type;   // "place" | "backtrack" | "mrv_select"
    int opts;
};

struct SolveResult {
    Board solution;
    std::vector<Step> steps;
    int totalSteps;
    int backtracks;
    long long timeMs;
    long long timeUs;
    std::string algorithm;
};

// ─── Parse / Serialize ────────────────────────────────────────
Board       parseBoard(const std::string& json);
std::string parseAlgorithm(const std::string& json);
std::string resultToJson(const SolveResult& result);

// ─── Sinh đề Sudoku (thay thế sugoku API) ────────────────────
// difficulty: "easy" | "medium" | "hard" | "random"
// Trả về JSON dạng: {"board": [[...],...]}
std::string generateBoard(const std::string& difficulty);

// ─── 3 thuật toán giải ───────────────────────────────────────
SolveResult solveBacktracking(Board board);
SolveResult solveForwardChecking(Board board);
SolveResult solveMRV(Board board);
