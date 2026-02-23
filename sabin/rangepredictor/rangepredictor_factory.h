// rangepredictor_factory.h
#pragma once
//#include <string>
#include "rangepredictor.h"
#include "rangepredictor_alex.h" // ALEX 구현체 포함
// (다른 구현체는 필요시 나중에 추가)

namespace ParametricDramDirectoryMSI
{

class RangePredictorFactory
{
public:
    /**
     * @brief   설정(predictor_type)에 맞는 RangePredictor 구현 인스턴스를 생성합니다.
     * @param   predictor_type  "alex", "none" 등
     * @return  생성된 RangePredictor의 포인터.
     * "none"이거나 지원하지 않는 타입이면 nullptr 반환.
     */
    static RangePredictor* create(String predictor_type)
    {
        if (predictor_type == "alex")
        {
            return new RangePredictorAlex();
        }
        else if (predictor_type == "none" || predictor_type.empty())
        {
            // 비용 예측 모델 사용 안 함
            return nullptr;
        }
        
        // 지원하지 않는 타입
        return nullptr; 
    }
};

} // namespace ParametricDramDirectoryMSI
