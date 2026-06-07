/*
 * main.cpp — HTTP Server chính
 * Chạy trên cả Windows và Linux
 * Tạo đề Sudoku cục bộ — không cần API sugoku
 */
#include "solver.h"
#include "httplib.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

std::string readFile(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int main() {
    httplib::Server svr;

    // Phục vụ file HTML
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::string html = readFile("web/index.html");
        if (html.empty())
            res.set_content("<h1>Khong tim thay web/index.html</h1>", "text/html");
        else
            res.set_content(html, "text/html; charset=utf-8");
    });

    /*
     * GET /api/board?difficulty=easy|medium|hard|random
     * Tạo đề Sudoku cục bộ — không cần internet
     * Trả về JSON: {"board": [[...],...]}
     */
    svr.Get("/api/board", [](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");

        std::string diff = "medium";
        size_t pos = req.path.find("difficulty=");
        if (pos != std::string::npos) diff = req.path.substr(pos + 11);

        // Gọi hàm sinh đề cục bộ — không cần internet
        std::string board = generateBoard(diff);
        res.set_content(board, "application/json");
    });

    /*
     * POST /solve
     * Body JSON: { "board": [[...]], "algorithm": "bt"|"fc"|"mrv" }
     */
    svr.Post("/solve", [](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Content-Type", "application/json");
        try {
            Board board = parseBoard(req.body);
            std::string algo = parseAlgorithm(req.body);
            SolveResult result;
            if      (algo == "fc")  result = solveForwardChecking(board);
            else if (algo == "mrv") result = solveMRV(board);
            else                    result = solveBacktracking(board);
            res.set_content(resultToJson(result), "application/json");
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"" + std::string(e.what()) + "\"}", "application/json");
        }
    });

    svr.Options("/solve", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 204;
    });

    std::cout << "======================================\n";
    std::cout << "  Sudoku Solver Server\n";
    std::cout << "  http://localhost:8080\n";
    std::cout << "  Tao de cuc bo — khong can internet\n";
    std::cout << "======================================\n";

    svr.listen("0.0.0.0", 8080);
    return 0;
}
