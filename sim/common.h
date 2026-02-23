#pragma once

#include <cstdint> // uint64_t

// 4KB 페이지 (12비트 시프트)
const int PAGE_SHIFT = 12;

/**
 * @brief RMM Range Table에 저장될 항목 (Value)
 * Key는 Start VPN이며, map/alex의 key로 사용됩니다.
 */
struct RangeEntry {
    uint64_t page_count; // 이 Range에 포함된 4KB 페이지의 수
    uint64_t start_ppn;  // 이 Range가 매핑되는 시작 PPN

    // ALEX 라이브러리는 Value 타입에 기본 생성자가 필요합니다.
    RangeEntry() : page_count(0), start_ppn(0) {}
    
    RangeEntry(uint64_t count, uint64_t ppn) 
        : page_count(count), start_ppn(ppn) {}
};
