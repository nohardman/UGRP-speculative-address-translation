// rangepredictor.h
#pragma once
#include <vector>
#include <utility>
#include "core.h"
#include "fixed_types.h"
// RangeEntry 구조체를 알아야 하므로 rangetable.h를 포함합니다.
#include "rangetable.h" 

namespace ParametricDramDirectoryMSI
{

/**
 * @class RangePredictor
 * @brief VA -> PA 예측을 수행하는 추상 기본 클래스.
 * B-tree와 분리되어 독립적으로 동작합니다.
 */
class RangePredictor
{
public:
    virtual ~RangePredictor() {}

    /**
     * @brief 예측기(모델)에 새로운 범위 데이터를 학습시킵니다.
     * @param key   <start_va, end_va> (Full Virtual Addresses)
     * @param value 해당 범위의 RangeEntry (ppn_offset 포함)
     */
    virtual void insert(std::pair<uint64_t, uint64_t> key, RangeEntry value) = 0;

    /**
     * @brief   주어진 VA(address)에 대한 예측된 PPN을 계산합니다.
     * @param   address             조회할 가상 주소 (Full VA)
     * @param   out_predicted_ppn   [out] 계산된 PPN ( (current_vpn - vpn_start) + ppn_offset )
     * @return  예측 성공 시 true (범위 찾음), 실패 시 false
     */
    virtual bool lookup(uint64_t address, IntPtr& out_predicted_ppn) = 0;
    virtual bool get_access_cost(uint64_t address, std::vector<IntPtr>& out_accessedAddresses) = 0;
};

} // namespace ParametricDramDirectoryMSI
