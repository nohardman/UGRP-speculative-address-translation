#include "RmmWalkerBaseline.h" // Baseline (std::map)
#include "AlexWalker.h"        // Learned Index (AlexMap)
#include <iostream>
#include <fstream>   // 파일 출력을 위해 추가
#include <string>
#include <chrono>    // 시간 측정을 위해
#include <streambuf> // cout 리디렉션을 위해 추가

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <radix_log_file>" << std::endl;
        std::cerr << "  Example: ./RmmSim radix.log" << std::endl;
        return 1;
    }

    std::string radix_log_path = argv[1];
    const std::string baseline_output_file = "baseline_results.txt";
    const std::string alex_output_file = "alex_results.txt";

    // --- Baseline (std::map) 시뮬레이션 ---
    try {
        std::ofstream baseline_ofs(baseline_output_file);
        if (!baseline_ofs) {
            std::cerr << "Error: Could not open file for baseline results: " << baseline_output_file << std::endl;
            return 1;
        }
        std::streambuf* coutbuf_backup = std::cout.rdbuf();
        std::cout.rdbuf(baseline_ofs.rdbuf());

        std::cerr << "[Main] === Starting Baseline (std::map) Simulation (Output to " << baseline_output_file << ") === " << std::endl;

        RmmWalkerBaseline baseline_walker;
        baseline_walker.run_online_simulation(radix_log_path); // 시뮬레이션 실행 (내부에서 find 시간 측정)
        //baseline_walker.print_stats(); // 통계 출력 (측정된 find 시간 포함)

        std::cout.rdbuf(coutbuf_backup);
        baseline_ofs.close();

        // 실행 시간 대신 print_stats에서 출력된 find 시간을 확인합니다.
        std::cerr << "Baseline simulation finished." << std::endl;


    } catch (const std::exception& e) {
        std::cerr << "An error occurred during Baseline simulation: " << e.what() << std::endl;
    }

    std::cerr << "\n" << std::string(60, '=') << "\n" << std::endl;

    // --- ALEX (AlexMap) 시뮬레이션 ---
    try {
        std::ofstream alex_ofs(alex_output_file);
        if (!alex_ofs) {
            std::cerr << "Error: Could not open file for ALEX results: " << alex_output_file << std::endl;
            return 1;
        }
        std::streambuf* coutbuf_backup = std::cout.rdbuf();
        std::cout.rdbuf(alex_ofs.rdbuf());

        std::cerr << "[Main] === Starting ALEX (AlexMap) Simulation (Output to " << alex_output_file << ") === " << std::endl;

        AlexWalker alex_walker;
        alex_walker.run_online_simulation(radix_log_path); // 시뮬레이션 실행 (내부에서 find 시간 측정)
        //alex_walker.print_stats(); // 통계 출력 (측정된 find 시간 포함)

        std::cout.rdbuf(coutbuf_backup);
        alex_ofs.close();

        // 실행 시간 대신 print_stats에서 출력된 find 시간을 확인합니다.
        std::cerr << "AlexMap simulation finished." << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "An error occurred during AlexMap simulation: " << e.what() << std::endl;
        return 1;
    }

    std::cerr << "\n[Main] Simulation complete. Results saved to:" << std::endl;
    std::cerr << "  - " << baseline_output_file << std::endl;
    std::cerr << "  - " << alex_output_file << std::endl;

    return 0;
}


