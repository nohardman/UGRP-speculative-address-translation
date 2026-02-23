#include "RmmWalkerBaseline2.h"
#include <stdexcept>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <cmath> // log2 사용
#include <iostream>

RmmWalkerBaseline::RmmWalkerBaseline()
    : total_page_walks(0), hits(0), misses(0), allocations_processed(0), merges_done(0),
      total_memory_accesses_for_find(0) {} // ★ 카운터 초기화


// --- 로그 파싱 ---
bool RmmWalkerBaseline::parse_access(const std::string& line, uint64_t& vpn_out) {
    const std::string prefix = "[RADIX] RADIX is coming.. with address ";
    size_t pos = line.find(prefix);
    if (pos != std::string::npos) {
        try {
            uint64_t va = std::stoull(line.substr(pos + prefix.length()));
            vpn_out = va >> PAGE_SHIFT;
            return true;
        } catch (...) { return false; }
    }
    return false;
}

bool RmmWalkerBaseline::parse_allocation(const std::string& line, uint64_t& vpn_out, uint64_t& ppn_out) {
    const std::string va_prefix = "Updating page table frames for address: ";
    const std::string ppn_prefix = " with ppn: ";
    size_t va_pos = line.find(va_prefix);
    size_t ppn_pos = line.find(ppn_prefix);
    if (va_pos != std::string::npos && ppn_pos != std::string::npos) {
        try {
            std::string va_str = line.substr(va_pos + va_prefix.length());
            std::string ppn_str = line.substr(ppn_pos + ppn_prefix.length());
            uint64_t va = std::stoull(va_str);
            ppn_out = std::stoull(ppn_str);
            vpn_out = va >> PAGE_SHIFT;
            return true;
        } catch (...) { return false; }
    }
    return false;
}

// --- RMM 로직 (std::map) ---

void RmmWalkerBaseline::handle_allocation(uint64_t vpn, uint64_t ppn) {
    allocations_processed++;

    // 1. "다음" Range 확인 (Key = vpn + 1)
    auto next_it = range_table.find(vpn + 1);
    bool merge_with_next = (next_it != range_table.end() && next_it->second.start_ppn == ppn + 1);

    // 2. "이전" Range 확인 (Key <= vpn - 1, Value 끝이 (vpn, ppn))
    auto prev_it = range_table.upper_bound(vpn);
    bool merge_with_prev = false;
    if (prev_it != range_table.begin()) {
        prev_it--; // 후보 Range
        const uint64_t& prev_start_vpn = prev_it->first;
        const RangeEntry& prev_entry = prev_it->second;
        if ((prev_start_vpn + prev_entry.page_count == vpn) && 
            (prev_entry.start_ppn + prev_entry.page_count == ppn)) {
            merge_with_prev = true;
        }
    }

    // 3. 병합 시나리오
    if (merge_with_prev && merge_with_next) {
        // Case 1: A + new + B
        merges_done++;
        RangeEntry next_entry = next_it->second;
        range_table.erase(next_it);
        prev_it->second.page_count += (1 + next_entry.page_count);
    } else if (merge_with_prev) {
        // Case 2: A + new
        merges_done++;
        prev_it->second.page_count++;
    } else if (merge_with_next) {
        // Case 3: new + B
        merges_done++;
        RangeEntry next_entry = next_it->second;
        range_table.erase(next_it);
        range_table[vpn] = RangeEntry(1 + next_entry.page_count, ppn);
    } else {
        // Case 4: new
        range_table[vpn] = RangeEntry(1, ppn);
    }
}

bool RmmWalkerBaseline::find_ppn(uint64_t vpn, uint64_t& ppn_out) {
    // ★ 메모리 접근 횟수 시뮬레이션: log2(N)
    // 테이블 크기가 1보다 클 때만 log 계산 (0이면 접근 1회 가정)
    int accesses = 1;
    if (range_table.size() > 1) {
        accesses = static_cast<int>(std::ceil(std::log2(range_table.size())));
        if (accesses < 1) accesses = 1; // 최소 1회 접근 보장
    }
    total_memory_accesses_for_find += accesses;
    // ★ 시뮬레이션 끝

    // 실제 탐색 로직 (std::map 사용)
    auto it = range_table.upper_bound(vpn);
    if (it == range_table.begin()) {
        return false;
    }
    it--;

    const uint64_t& start_vpn = it->first;
    const RangeEntry& entry = it->second;

    if (vpn >= start_vpn && vpn < (start_vpn + entry.page_count)) {
        ppn_out = entry.start_ppn + (vpn - start_vpn);
        return true;
    }
    return false;
}

// --- 메인 시뮬레이션 로직 ---

void RmmWalkerBaseline::run_online_simulation(const std::string& radix_log_file) {
    std::ifstream log_file(radix_log_file);
    if (!log_file.is_open()) {
        throw std::runtime_error("Error: Could not open RADIX log file: " + radix_log_file);
    }

    std::string line;
    uint64_t vpn, ppn;

    while (std::getline(log_file, line)) {
        if (parse_access(line, vpn)) {
            total_page_walks++;
            if (find_ppn(vpn, ppn)) {
                hits++;
            } else {
                misses++;
            }
            continue;
        }
        if (parse_allocation(line, vpn, ppn)) {
            handle_allocation(vpn, ppn);
            continue;
        }
    }
    std::cout << "[Sim] Baseline (std::map) simulation complete." << std::endl;
}

void RmmWalkerBaseline::print_stats() const {
    double hit_rate = (total_page_walks == 0) ? 0.0 : (static_cast<double>(hits) / total_page_walks) * 100.0;
    double avg_mem_accesses = (total_page_walks == 0) ? 0.0 : (static_cast<double>(total_memory_accesses_for_find) / total_page_walks);

    std::cout << "\n--- RMM Walker (Baseline std::map) Stats ---" << std::endl;
    std::cout << "Total Page Walks (Accesses):   " << total_page_walks << std::endl;
    std::cout << "RMM Hits:                      " << hits << std::endl;
    std::cout << "RMM Misses (Fallback to Paging): " << misses << std::endl;
    std::cout << "RMM Hit Rate:                  " << std::fixed << std::setprecision(2) << hit_rate << "%" << std::endl;
    std::cout << "--- Table Update Stats ---" << std::endl;
    std::cout << "Total Allocations (4KB pages): " << allocations_processed << std::endl;
    std::cout << "Page Merges Performed:         " << merges_done << std::endl;
    std::cout << "Final Table Size:              " << range_table.size() << " Ranges" << std::endl;
    std::cout << "--- Performance Stats ---" << std::endl; // ★ 섹션 추가
    std::cout << "Total Mem Accesses for Find:   " << total_memory_accesses_for_find << std::endl; // ★ 추가
    std::cout << "Avg Mem Accesses per Walk:     " << std::fixed << std::setprecision(2) << avg_mem_accesses << std::endl; // ★ 추가
    std::cout << "----------------------------------------------" << std::endl;
}

