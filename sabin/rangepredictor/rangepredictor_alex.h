// rangepredictor_alex.h
#pragma once
#include <fstream>
#include "rangepredictor.h" // 부모 클래스
#include "alex_map.h"       // ALEX 라이브러리

namespace ParametricDramDirectoryMSI
{

class RangePredictorAlex : public RangePredictor
{
private:
    // ALEX Key: uint64_t (start_va)
    // ALEX Value (Payload): pair<uint64_t (end_va), RangeEntry (ppn_offset)>
    using AlexPayload = std::pair<uint64_t, RangeEntry>;
    using AlexIndex = alex::AlexMap<uint64_t, AlexPayload>;

    AlexIndex* m_index;
    std::string log_file_name;
    std::ofstream log_file;
    
    // 4KB page size (1 << 12)
    static const int PAGE_SHIFT = 12;

public:
    RangePredictorAlex();
    virtual ~RangePredictorAlex();

    // --- RangePredictor 인터페이스 구현 ---
    void insert(std::pair<uint64_t, uint64_t> key, RangeEntry value) override;
    bool lookup(uint64_t address, IntPtr& out_predicted_ppn) override; 
    bool get_access_cost(uint64_t address, std::vector<IntPtr>& out_accessedAddresses) override;
};

} // namespace ParametricDramDirectoryMSI
