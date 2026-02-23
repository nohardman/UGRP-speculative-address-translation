#include "AlexWalker2.h"
#include <stdexcept>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <iostream>
#include <limits> // std::numeric_limits

// ALEX 탐색 시 가정하는 평균 메모리 접근 횟수 (모델 예측 + 데이터 노드 접근)
const int ALEX_AVG_ACCESSES = 2;

// 생성자: 모든 멤버 변수 초기화 (total_memory_accesses_for_find 포함)
AlexWalker::AlexWalker()
    : total_page_walks(0), hits(0), misses(0), allocations_processed(0), merges_done(0),
      total_memory_accesses_for_find(0) {}

// --- 로그 파싱 ---

bool AlexWalker::parse_access(const std::string& line, uint64_t& vpn_out) {
    const std::string prefix = "[RADIX] RADIX is coming.. with address ";
    size_t pos = line.find(prefix);
    if (pos != std::string::npos) {
        try {
            // VA 문자열의 끝(" ---- at time")을 찾습니다.
            size_t end_pos = line.find(" ---- at time", pos + prefix.length());
            if (end_pos == std::string::npos) return false; // 잘못된 라인 형식

            std::string va_str = line.substr(pos + prefix.length(), end_pos - (pos + prefix.length()));
            uint64_t va = std::stoull(va_str);
            vpn_out = va >> PAGE_SHIFT;
            return true;
        } catch (...) { return false; }
    }
    return false;
}

bool AlexWalker::parse_allocation(const std::string& line, uint64_t& vpn_out, uint64_t& ppn_out) {
    const std::string va_prefix = "Updating page table frames for address: ";
    const std::string ppn_prefix = " with ppn: ";
    
    // ppn_prefix가 va_prefix보다 뒤에 오는지 확인
    size_t ppn_pos = line.find(ppn_prefix);
    size_t va_pos = line.find(va_prefix);


    if (va_pos != std::string::npos && ppn_pos != std::string::npos && ppn_pos > va_pos) {
        try {
             // VA 문자열 추출 (va_prefix와 ppn_prefix 사이)
            std::string va_str = line.substr(va_pos + va_prefix.length(), ppn_pos - (va_pos + va_prefix.length()));
            
            // PPN 문자열 추출 (ppn_prefix 뒤, " and page size:" 앞)
            std::string ppn_part = line.substr(ppn_pos + ppn_prefix.length());
            size_t page_size_pos = ppn_part.find(" and page size:");
            std::string ppn_str = (page_size_pos != std::string::npos) ? ppn_part.substr(0, page_size_pos) : ppn_part;

            uint64_t va = std::stoull(va_str);
            ppn_out = std::stoull(ppn_str);
            vpn_out = va >> PAGE_SHIFT;
            return true;
        } catch (...) { return false; }
    }
    return false;
}


// --- RMM 로직 (AlexMap - ★ lower_bound 사용하여 이전 iterator 찾기) ---

/**
 * @brief AlexMap의 Forward Iterator 한계를 극복하기 위한 헬퍼 함수.
 * 'it' 바로 이전의 iterator를 찾아 반환합니다.
 * 'it'가 begin()이거나 찾지 못하면 end()를 반환합니다.
 */
AlexMapIterator find_previous_iterator(alex::AlexMap<uint64_t, RangeEntry>& table, AlexMapIterator it) {
    if (it == table.begin()) {
        return table.end(); // 이전 요소 없음
    }

    // begin()부터 순회하여 'it' 직전의 iterator를 찾습니다.
    AlexMapIterator prev_it = table.begin();
    AlexMapIterator current_it = table.begin();

    // current_it가 end()가 아니고, 'it'와 다를 동안 루프
    while (current_it != table.end() && current_it != it) {
        prev_it = current_it;
        ++current_it;
    }

    // current_it가 'it'와 같다면, prev_it는 'it' 직전의 iterator입니다.
    if (current_it == it) {
        return prev_it;
    } else {
        // 'it'를 찾지 못하고 끝에 도달함 (일반적으로 발생하지 않음)
        return table.end();
    }
}


void AlexWalker::handle_allocation(uint64_t vpn, uint64_t ppn) {
    allocations_processed++;

    // --- 1. 병합 가능성 탐색 ---

    // "다음" Range 확인
    auto next_it = range_table.find(vpn + 1);
    bool merge_with_next = (next_it != range_table.end() && next_it.payload().start_ppn == ppn + 1);
    // ★ 미리 정보 복사 (iterator 무효화 대비)
    uint64_t next_key = 0;
    RangeEntry next_value;
    if (merge_with_next) {
        next_key = next_it.key();
        next_value = next_it.payload();
    }

    // "이전" Range 확인 (★ lower_bound와 헬퍼 함수 사용)
    // vpn보다 크거나 같은 첫 번째 iterator를 찾음
    auto current_or_next_it = range_table.lower_bound(vpn);
    bool merge_with_prev = false;
    uint64_t prev_key = 0;
    RangeEntry prev_value;

    // 'current_or_next_it' 직전의 iterator를 찾음
    auto prev_it = find_previous_iterator(range_table, current_or_next_it);

    if (prev_it != range_table.end()) { // 이전 요소가 존재하는지 확인
        const uint64_t& current_prev_key = prev_it.key();
        const RangeEntry& current_prev_value = prev_it.payload();
        // 물리적/가상적 연속성 확인
        if ((current_prev_key + current_prev_value.page_count == vpn) &&
            (current_prev_value.start_ppn + current_prev_value.page_count == ppn)) {
            merge_with_prev = true;
            prev_key = current_prev_key;
            prev_value = current_prev_value; // ★ 미리 정보 복사
        }
    }


    // --- 2. 병합 실행 (erase 후 insert) ---
    // (탐색에서 미리 복사해둔 안전한 값을 사용)

    if (merge_with_prev && merge_with_next) {
        // Case 1: A + new + B
        merges_done++;
        range_table.erase(next_key);         // B 삭제
        range_table.erase(prev_key);         // A 삭제
        range_table.insert(prev_key,         // A+new+B 삽입
                           RangeEntry(prev_value.page_count + 1 + next_value.page_count,
                                      prev_value.start_ppn));

    } else if (merge_with_prev) {
        // Case 2: A + new
        merges_done++;
        range_table.erase(prev_key);         // A 삭제
        range_table.insert(prev_key,         // A+new 삽입
                           RangeEntry(prev_value.page_count + 1, prev_value.start_ppn));

    } else if (merge_with_next) {
        // Case 3: new + B
        merges_done++;
        range_table.erase(next_key);         // B 삭제
        range_table.insert(vpn,              // new+B 삽입
                           RangeEntry(1 + next_value.page_count, ppn));

    } else {
        // Case 4: new
        range_table.insert(vpn, RangeEntry(1, ppn)); // 새 Range 삽입
    }
}


/**
 * @brief RMM 탐색 로직 (AlexMap - ★ lower_bound 사용하여 이전 iterator 찾기)
 */
bool AlexWalker::find_ppn(uint64_t vpn, uint64_t& ppn_out) {
    // ★ 메모리 접근 횟수 시뮬레이션: 상수 값 (ALEX)
    total_memory_accesses_for_find += ALEX_AVG_ACCESSES;

    // vpn보다 크거나 같은 첫 번째 iterator를 찾음
    auto it = range_table.lower_bound(vpn);

    AlexMapIterator candidate_it = range_table.end(); // 후보 iterator 초기화

    if (it != range_table.end() && it.key() == vpn) {
         // Case 1: vpn과 정확히 일치하는 Range를 찾음
         candidate_it = it;
    } else {
         // Case 2: vpn보다 큰 Range를 찾았거나(it.key() > vpn),
         //         vpn이 모든 Range보다 큼(it == end()).
         //         따라서 'it' 직전의 Range가 후보가 됨.
         auto prev_it = find_previous_iterator(range_table, it);
         if (prev_it != range_table.end()) {
             candidate_it = prev_it;
         }
    }

    if (candidate_it == range_table.end()) { // 후보를 찾지 못함
         return false;
    }

    // 후보 Range 내에 vpn이 포함되는지 확인
    const uint64_t& start_vpn = candidate_it.key();
    const RangeEntry& entry = candidate_it.payload();

    if (vpn >= start_vpn && vpn < (start_vpn + entry.page_count)) {
        // HIT
        ppn_out = entry.start_ppn + (vpn - start_vpn);
        return true;
    }
    
    // MISS
    return false;
}

// --- 메인 시뮬레이션 로직 ---
void AlexWalker::run_online_simulation(const std::string& radix_log_file) {
    std::ifstream log_file(radix_log_file);
    if (!log_file.is_open()) {
        throw std::runtime_error("Error: Could not open RADIX log file: " + radix_log_file);
    }
    std::cout << "[Sim] ALEX (AlexMap) simulation starting..." << std::endl;

    std::string line;
    uint64_t vpn=0, ppn=0; // 변수 재사용
    long long line_num = 0; 

    while (std::getline(log_file, line)) {
        line_num++;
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
    std::cout << "[Sim] ALEX (AlexMap) simulation complete. Processed lines: " << line_num << std::endl;
}


// --- 통계 출력 ---
void AlexWalker::print_stats() const {
    double hit_rate = (total_page_walks == 0) ? 0.0 : (static_cast<double>(hits) / total_page_walks) * 100.0;
    double avg_mem_accesses = (total_page_walks == 0) ? 0.0 : (static_cast<double>(total_memory_accesses_for_find) / total_page_walks);

    std::cout << "\n--- RMM Walker (AlexMap Learned Index) Stats ---" << std::endl;
    std::cout << "Total Page Walks (Accesses):   " << total_page_walks << std::endl;
    std::cout << "RMM Hits:                      " << hits << std::endl;
    std::cout << "RMM Misses (Fallback to Paging): " << misses << std::endl;
    std::cout << "RMM Hit Rate:                  " << std::fixed << std::setprecision(2) << hit_rate << "%" << std::endl;
    std::cout << "--- Table Update Stats ---" << std::endl;
    std::cout << "Total Allocations (4KB pages): " << allocations_processed << std::endl;
    std::cout << "Page Merges Performed:         " << merges_done << std::endl;
    std::cout << "Final Table Size:              " << range_table.size() << " Ranges" << std::endl;
    std::cout << "--- Performance Stats ---" << std::endl;
    std::cout << "Total Mem Accesses for Find:   " << total_memory_accesses_for_find << std::endl;
    std::cout << "Avg Mem Accesses per Walk:     " << std::fixed << std::setprecision(2) << avg_mem_accesses << std::endl;

    // AlexMap의 get_stats() API를 사용하려면 alex_map.h에 정의된
    // alex_impl 타입을 알아야 합니다.
    // const auto& stats = range_table.get_stats();
    // std::cout << "ALEX Model Nodes:              " << stats.num_model_nodes << std::endl;
    // std::cout << "ALEX Data Nodes:               " << stats.num_data_nodes << std::endl;
    // std::cout << "ALEX Retrains:                 " << stats.num_expand_and_retrains << std::endl;
    // std::cout << "ALEX Splits:                   " << stats.num_downward_splits + stats.num_sideways_splits << std::endl;


    std::cout << "----------------------------------------------------" << std::endl;
}


