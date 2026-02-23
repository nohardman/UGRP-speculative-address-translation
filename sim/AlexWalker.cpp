#include "AlexWalker.h"
#include <stdexcept>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <iostream>
#include <chrono>    // 시간 측정을 위해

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
    }

    // curr == end() 인 경우: 'it'가 end()였음을 의미. prev는 마지막 유효한 요소
    if (current_it == table.end() && it == table.end()) {
        return prev_it;
    }

    return table.end(); // 'it'를 찾지 못함 (비정상)
}
// (생성자 및 파싱 함수는 Baseline과 동일하게 유지)
AlexWalker::AlexWalker()
    : total_page_walks(0), hits(0), misses(0), allocations_processed(0), merges_done(0) {}

bool AlexWalker::parse_access(const std::string& line, uint64_t& vpn_out) {
    const std::string prefix = "[RADIX] RADIX is coming.. with address ";
    size_t pos = line.find(prefix);
    if (pos != std::string::npos) {
        try {
            uint64_t va = std::stoull(line.substr(pos + prefix.length()));
            vpn_out = va >> PAGE_SHIFT;
            return true; // ★ return 추가
        } catch (...) { return false; }
    }
    return false; // ★ return 추가
}

bool AlexWalker::parse_allocation(const std::string& line, uint64_t& vpn_out, uint64_t& ppn_out) {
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
            return true; // ★ return 추가
        } catch (...) { return false; }
    }
    return false; // ★ return 추가
}

// --- RMM 로직 (AlexMap) ---

/**
 * @brief RMM 병합 로직 (AlexMap)
 * AlexMap API를 사용하되, iterator를 직접 수정하지 않고 erase/insert로 안전하게 업데이트.
 */
void AlexWalker::handle_allocation(uint64_t vpn, uint64_t ppn) {
    allocations_processed++;

    /*// 1. "다음" Range 확인 (AlexMap::find)
    auto next_it = range_table.find(vpn + 1);
    // .payload() 사용 (헤더 주석: *it는 참조 아님)
    bool merge_with_next = (next_it != range_table.end() && next_it.payload().start_ppn == ppn + 1);
*/
    
    /*// 2. "이전" Range 확인 (AlexMap::upper_bound)
    auto prev_it = range_table.upper_bound(vpn);
    bool merge_with_prev = false;
    uint64_t prev_start_vpn_key = 0; // 병합 시 사용할 키 저장
    RangeEntry prev_entry_value;    // 병합 시 사용할 값 저장

    // AlexMap iterator는 --it 불가, begin()과 비교
    if (prev_it != range_table.begin()) {
        // lower_bound(vpn)을 찾아 그 이전 iterator를 얻는 방식으로 접근
        auto current_or_prev = range_table.lower_bound(vpn);
        if (current_or_prev != range_table.begin()) {
             // current_or_prev가 vpn과 같거나 크므로, 그 이전이 실제 prev 후보
             auto potential_prev = current_or_prev;
             // AlexMap iterator는 --it가 안되므로 begin부터 다시 찾아야 할 수 있음
             // (Alex 구현에 따라 더 효율적인 방법이 있을 수 있음)
             auto temp_it = range_table.begin();
             auto last_it = range_table.begin(); // potential_prev 직전 iterator 저장용
             while(temp_it != potential_prev && temp_it != range_table.end()) {
                 last_it = temp_it;
                 ++temp_it;
             }
             if(temp_it == potential_prev) { // potential_prev를 찾았고 그 이전(last_it)이 존재
                prev_it = last_it;

                // .key(), .payload() 사용
                const uint64_t& prev_start_vpn = prev_it.key();
                const RangeEntry& prev_entry = prev_it.payload();
                if ((prev_start_vpn + prev_entry.page_count == vpn) &&
                    (prev_entry.start_ppn + prev_entry.page_count == ppn)) {
                    merge_with_prev = true;
                    prev_start_vpn_key = prev_start_vpn; // 키 저장
                    prev_entry_value = prev_entry;       // 값 저장
                }
             }
        }
    }*/

    // ★★★ "이전" Range 확인 로직 수정 ★★★
    // (find_ppn의 로직을 vpn - 1에 대해 적용)

    bool merge_with_prev = false;
    uint64_t prev_start_vpn_key = 0;
    RangeEntry prev_entry_value;

    uint64_t key_to_find = vpn - 1; // 우리가 찾아야 할 키
    auto it = range_table.lower_bound(key_to_find);
    AlexMapIterator candidate_it = range_table.end();

    if (it != range_table.end() && it.key() == key_to_find) {
         // Case 1: (vpn - 1)이 정확히 Range의 시작 키임
         candidate_it = it;
    } else {
         // Case 2: (vpn - 1)보다 큰 키를 찾았거나(it.key() > key_to_find),
         //         (vpn - 1)이 모든 Range보다 큼(it == end()).
         //         따라서 'it' 직전의 Range가 후보가 됨.
         auto prev_it_helper = find_previous_iterator(range_table, it);
         if (prev_it_helper != range_table.end()) {
             candidate_it = prev_it_helper;
         }
    }

    // 후보가 유효하고, (vpn, ppn)이 이 후보와 연속적인지 확인
    if (candidate_it != range_table.end()) {
        const uint64_t& current_prev_key = candidate_it.key();
        const RangeEntry& current_prev_value = candidate_it.payload();

        // (vpn - 1)이 후보 Range의 *마지막* 페이지인지, PPN이 연속적인지 확인
        if ((current_prev_key + current_prev_value.page_count - 1 == key_to_find) && // (1) VA 연속
            (current_prev_value.start_ppn + current_prev_value.page_count - 1 == ppn - 1)) { // (2) PA 연속

            // ★ 수정: 위 조건은 vpn-1이 마지막 페이지일 때만 확인합니다.
            // 우리가 원하는 것은 (current_prev_key + current_prev_value.page_count == vpn) 입니다.
            // 코드를 더 단순화하겠습니다. (v5 로직이 맞았어야 하는데...)

            // ★★★ (v5 로직 재시도 - 디버깅 필요) ★★★
            // v5의 로직이 이론적으로 맞습니다. 버그가 있다면 헬퍼 함수에 있습니다.
            auto prev_it = find_previous_iterator(range_table, range_table.lower_bound(vpn));
            if (prev_it != range_table.end()) {
                const uint64_t& current_prev_key = prev_it.key();
                const RangeEntry& current_prev_value = prev_it.payload();
                if ((current_prev_key + current_prev_value.page_count == vpn) &&
                    (current_prev_value.start_ppn + current_prev_value.page_count == ppn)) {

                    merge_with_prev = true;
                    prev_start_vpn_key = current_prev_key;
                    prev_entry_value = current_prev_value;
                }
            }
        }
    }

    // 3. 병합 시나리오 (AlexMap API: erase(key), insert(key, value))
    /*if (merge_with_prev && merge_with_next) {
        // Case 1: A + new + B
	std::cout << "Case 1" <<  <<  << std::endl;
	merges_done++;
        RangeEntry next_entry_value = next_it.payload(); // 값 복사
        range_table.erase(next_it.key());         // B 삭제 (key 사용)
        range_table.erase(prev_start_vpn_key);    // A 삭제 (key 사용)
        // A+new+B 삽입
        range_table.insert(prev_start_vpn_key,
                           RangeEntry(prev_entry_value.page_count + 1 + next_entry_value.page_count,
                                      prev_entry_value.start_ppn));

    }*/ 
    //int case = 0;
    if (merge_with_prev) {
        //case = 1;
	// Case 2: A + new
        //std::cout << "Case 2" << std::endl;
        merges_done++;
        range_table.erase(prev_start_vpn_key); // A 삭제
        // A+new 삽입
        range_table.insert(prev_start_vpn_key,
                           RangeEntry(prev_entry_value.page_count + 1, prev_entry_value.start_ppn));
	std::cout << vpn << " -- " << prev_start_vpn_key << std::endl;
    }

    /*} else if (merge_with_next) {
        //std::cout << "Case 3" << std::endl;
        // Case 3: new + B
        merges_done++;
        RangeEntry next_entry_value = next_it.payload(); // 값 복사
        range_table.erase(next_it.key());         // B 삭제
        // new+B 삽입
        range_table.insert(vpn, RangeEntry(1 + next_entry_value.page_count, ppn));

    } */
    else {
	//case = 2;
        // Case 4: new
        //std::cout << "Case 4" << std::endl;
        range_table.insert(vpn, RangeEntry(1, ppn));
	std::cout << vpn << " -- " << vpn << std::endl;
    }
    //return case
}


/**
 * @brief RMM 탐색 로직 (AlexMap)
 * AlexMap::upper_bound와 .key(), .payload() 사용
 */
bool AlexWalker::find_ppn(uint64_t vpn, uint64_t& ppn_out) {
    // AlexMap::upper_bound 사용
    auto it = range_table.upper_bound(vpn);

    // AlexMap iterator는 --it 불가, begin()과 비교
    if (it == range_table.begin()) {
        return false; // 이전 항목 없음
    }

    // 이전 iterator 찾기 (위 handle_allocation과 유사한 로직)
     auto current_or_prev = range_table.lower_bound(vpn);
     if (current_or_prev != range_table.begin()) {
         auto temp_it = range_table.begin();
         auto last_it = range_table.begin();
         while(temp_it != current_or_prev && temp_it != range_table.end()) {
             last_it = temp_it;
             ++temp_it;
         }
         if(temp_it == current_or_prev) {
            it = last_it; // 실제 후보 iterator
         } else {
            // lower_bound가 end()인 경우 등, 이전 항목을 못 찾으면 miss
            return false;
         }
     } else {
        // lower_bound가 begin()인데 upper_bound도 begin()인 경우, 테이블 비었거나 vpn이 가장 작음
         return false;
     }


    // .key(), .payload() 사용
    const uint64_t& start_vpn = it.key();
    const RangeEntry& entry = it.payload();

    if (vpn >= start_vpn && vpn < (start_vpn + entry.page_count)) {
        ppn_out = entry.start_ppn + (vpn - start_vpn);
        return true;
    }
    return false;
}

// --- 메인 시뮬레이션 로직 및 통계 출력 ---
// (run_online_simulation, print_stats 함수는 이전 Alex 버전과 100% 동일,
//  단, print_stats에서 Alex 전용 통계 함수 이름 확인 필요)

void AlexWalker::run_online_simulation(const std::string& radix_log_file) {
    std::ifstream log_file(radix_log_file);
    if (!log_file.is_open()) {
        throw std::runtime_error("Error: Could not open RADIX log file: " + radix_log_file);
    }
    auto start_time = std::chrono::high_resolution_clock::now();
    std::string line;
    uint64_t vpn, ppn;

    while (std::getline(log_file, line)) {
        if (parse_access(line, vpn)) {
            total_page_walks++;
            //auto start_time = std::chrono::high_resolution_clock::now();
	    
	    if (find_ppn(vpn, ppn)) {
		//auto end_time = std::chrono::high_resolution_clock::now();
                //std::chrono::duration<double, std::milli> duration_ms = end_time - start_time;
        	//std::cout << total_page_walks <<"th walks : " << duration_ms.count() << " ms" << std::endl;
		hits++;
            } else {
		//auto end_time = std::chrono::high_resolution_clock::now();
                //std::chrono::duration<double, std::milli> duration_ms = end_time - start_time;
                //std::cout << total_page_walks <<"th walks : " << duration_ms.count() << " ms" << std::endl;
		misses++;
            }
	  
            continue;
	}
        if (parse_allocation(line, vpn, ppn)) {
            auto start_time = std::chrono::high_resolution_clock::now();
            handle_allocation(vpn, ppn);
	    auto end_time = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> duration_ms = end_time - start_time;
            std::cout << duration_ms.count() << " ms" << std::endl;
            continue;
        }
    }
    auto end_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> duration_ms = end_time - start_time;
    std::cout << duration_ms.count() << " ms" << std::endl;
    std::cout << "[Sim] ALEX (Learned Index) simulation complete." << std::endl;
}

void AlexWalker::print_stats() const {
    double hit_rate = (total_page_walks == 0) ? 0.0 : (static_cast<double>(hits) / total_page_walks) * 100.0;

    std::cout << "\n--- RMM Walker (AlexMap Learned Index) Stats ---" << std::endl;
    std::cout << "Total Page Walks (Accesses):   " << total_page_walks << std::endl;
    std::cout << "RMM Hits:                      " << hits << std::endl;
    std::cout << "RMM Misses (Fallback to Paging): " << misses << std::endl;
    std::cout << "RMM Hit Rate:                  " << std::fixed << std::setprecision(2) << hit_rate << "%" << std::endl;
    std::cout << "--- Table Update Stats ---" << std::endl;
    std::cout << "Total Allocations (4KB pages): " << allocations_processed << std::endl;
    std::cout << "Page Merges Performed:         " << merges_done << std::endl;
    std::cout << "Final Table Size:              " << range_table.size() << " Ranges" << std::endl;

    // AlexMap API 확인 필요: get_stats()가 있는지?
    // auto stats = range_table.get_stats();
    // std::cout << "Est. Memory (Bytes):           " << stats.alex_.approximate_memory_footprint() << std::endl; // 내부 Alex 객체 접근 필요

    std::cout << "----------------------------------------------------" << std::endl;
}
