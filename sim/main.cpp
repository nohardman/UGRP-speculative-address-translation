#include "RmmWalkerBaseline.h" // Baseline (std::map)
#include "AlexWalker.h"        // Learned Index (AlexMap)
#include <iostream>
#include <string>
#include <chrono> // 시간 측정을 위해

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <radix_log_file>" << std::endl;
        std::cerr << "  Example: ./RmmSim radix.log" << std::endl;
        return 1;
    }

    std::string radix_log_path = argv[1];

    // --- Baseline (std::map) 시뮬레이션 ---
    try {
        RmmWalkerBaseline baseline_walker;
        std::cout << "[Main] === Starting Baseline (std::map) Simulation === " << std::endl;

        auto start_time = std::chrono::high_resolution_clock::now();
        baseline_walker.run_online_simulation(radix_log_path);
        auto end_time = std::chrono::high_resolution_clock::now();

        baseline_walker.print_stats();
        std::chrono::duration<double, std::milli> duration_ms = end_time - start_time;
        std::cout << "Baseline Sim Time: " << duration_ms.count() << " ms" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "An error occurred during Baseline simulation: " << e.what() << std::endl;
        // return 1; // Continue to ALEX simulation even if baseline fails
    }

    std::cout << "\n" << std::string(60, '=') << "\n" << std::endl;

    // --- ALEX (AlexMap) 시뮬레이션 ---
    try {
        AlexWalker alex_walker;
        std::cout << "[Main] === Starting ALEX (AlexMap) Simulation === " << std::endl;

        auto start_time = std::chrono::high_resolution_clock::now();
        alex_walker.run_online_simulation(radix_log_path);
        auto end_time = std::chrono::high_resolution_clock::now();

        alex_walker.print_stats();
        std::chrono::duration<double, std::milli> duration_ms = end_time - start_time;
        std::cout << "AlexMap Sim Time: " << duration_ms.count() << " ms" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "An error occurred during AlexMap simulation: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
