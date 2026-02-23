#pragma once

#include "common.h"
#include <string>
#include "alex_map.h" // alex_map.h 사용

// AlexMap 내부 구현의 iterator 타입을 사용
using AlexMapIterator = alex::Alex<uint64_t, RangeEntry, alex::AlexCompare, std::allocator<std::pair<uint64_t, RangeEntry>>, false>::Iterator;

class AlexWalker {
public:
    AlexWalker();
    void run_online_simulation(const std::string& radix_log_file);
    void print_stats() const;

private:
    alex::AlexMap<uint64_t, RangeEntry> range_table;

    void handle_allocation(uint64_t vpn, uint64_t ppn);
    bool find_ppn(uint64_t vpn, uint64_t& ppn_out);

    bool parse_access(const std::string& line, uint64_t& vpn_out);
    bool parse_allocation(const std::string& line, uint64_t& vpn_out, uint64_t& ppn_out);

    long long total_page_walks;
    long long hits;
    long long misses;
    long long allocations_processed;
    long long merges_done;
    
    // ★★★ 오류 수정: 이 줄이 빠져있었습니다. ★★★
    long long total_memory_accesses_for_find; 
};


