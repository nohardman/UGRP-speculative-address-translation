// rangepredictor_alex.cc
#include "rangepredictor_alex.h"
#include "simulator.h" // Sim(), getConfig()
#include "config.h"    // getOutputDirectory()

namespace ParametricDramDirectoryMSI
{

// 4KB page size (1 << 12)
// [수정 1] .cc 파일의 'const int RangePredictorAlex::PAGE_SHIFT = 12;' 라인을 삭제했습니다.
// (초기화는 .h 파일에서 static const int로 이미 수행됨)

RangePredictorAlex::RangePredictorAlex()
{
    m_index = new AlexIndex();
    log_file_name = "rangepredictor_alex.log";
    log_file_name = std::string(Sim()->getConfig()->getOutputDirectory().c_str()) + "/" + log_file_name;
    log_file.open(log_file_name);
}

// ... 다른 RangePredictor 멤버 함수들 ...

// 소멸자 (객체가 소멸될 때 호출됨)
RangePredictorAlex::~RangePredictorAlex() {
    if (m_index != NULL){
	// 가정: 'm_index'가 RangePredictor 클래스 내의 ALEX 인스턴스 멤버 변수
    	const auto& stats = m_index->get_stats();

    // std::cout 또는 Sniper 시뮬레이터의 로그 기능을 사용해 출력
    	log_file << "\n--- ALEX RangePredictor Statistics ---" << std::endl;

    	log_file << "[General]" << std::endl;
    	log_file << "  Total Keys: " << stats.num_keys << std::endl;
    	log_file << "  Model Nodes: " << stats.num_model_nodes << std::endl;
    	log_file << "  Data Nodes: " << stats.num_data_nodes << std::endl;

    	log_file << "[Operations]" << std::endl;
    	log_file << "  Total Lookups: " << stats.num_lookups << std::endl;
    	log_file << "  Total Node Lookups (Internal): " << stats.num_node_lookups << std::endl;
    	log_file << "  Total Inserts: " << stats.num_inserts << std::endl;

    	log_file << "[Structure Updates (Splits/Retrains)]" << std::endl;
    	log_file << "  Expand & Scales: " << stats.num_expand_and_scales << std::endl;
    	log_file << "  Expand & Retrains: " << stats.num_expand_and_retrains << std::endl;
    	log_file << "  Downward Splits: " << stats.num_downward_splits << std::endl;
    	log_file << "  Sideways Splits: " << stats.num_sideways_splits << std::endl;
    	log_file << "  Model Node Expansions: " << stats.num_model_node_expansions << std::endl;
    	log_file << "  Model Node Splits: " << stats.num_model_node_splits << std::endl;

    	log_file << "[Timing (seconds)]" << std::endl;
    	log_file << "  Splitting Time: " << stats.splitting_time << std::endl;
    	log_file << "  Cost Computation Time: " << stats.cost_computation_time << std::endl;

    	log_file << "--------------------------------------\n" << std::endl;    
        delete m_index;
    }
    log_file.close();
}

void RangePredictorAlex::insert(std::pair<uint64_t, uint64_t> key, RangeEntry value)
{
    uint64_t start_va = key.first;
    uint64_t end_va = key.second;
    AlexPayload payload = std::make_pair(end_va, value);
    m_index->insert(start_va, payload);
    const auto& stats = m_index->get_stats();
    log_file << "  Total Keys: " << stats.num_keys << std::endl;
    log_file << "  Model Nodes: " << stats.num_model_nodes << std::endl;
    log_file << "  Data Nodes: " << stats.num_data_nodes << std::endl;
    log_file << "  Model Node Expansions: " << stats.num_model_node_expansions << std::endl;
    log_file << "  Model Node Splits: " << stats.num_model_node_splits << std::endl;	
}


/*bool RangePredictorAlex::lookup(uint64_t address, IntPtr& out_predicted_ppn)
{
    auto it = m_index->lower_bound(address);
    AlexIndex::reverse_iterator candidate_it;
    bool candidate_found = false;

    if (it != m_index->end() && it->key() == address)
    {
        uint64_t start_va = it.key();
        uint64_t end_va = it.payload().first; // [수정 2] it->payload() -> it.payload()

        if (address >= start_va && address < end_va)
        {
            // [수정 2] it->payload() -> it.payload()
            IntPtr ppn_offset = it.payload().second.offset; 
            IntPtr current_vpn = address >> PAGE_SHIFT;
            IntPtr vpn_start = start_va >> PAGE_SHIFT;
            
            out_predicted_ppn = (current_vpn - vpn_start) + ppn_offset;
            return true;
        }
        
        if (it == m_index->begin()) return false;
        candidate_it = AlexIndex::reverse_iterator(it);
        candidate_found = true;
    }
  
    if (!candidate_found)
    {
        if (it == m_index->begin()) return false; 
        candidate_it = AlexIndex::reverse_iterator(it); 
        if (candidate_it == m_index->rend()) return false; 
    }

    uint64_t start_va = candidate_it.key();
    uint64_t end_va = candidate_it.payload().first; 

    if (address >= start_va && address < end_va)
    {
        // [수정 2] it->payload() -> it.payload() (reverse_iterator)
        IntPtr ppn_offset = candidate_it.payload().second.offset;
        IntPtr current_vpn = address >> PAGE_SHIFT;
        IntPtr vpn_start = start_va >> PAGE_SHIFT; 

        out_predicted_ppn = (current_vpn - vpn_start) + ppn_offset;
        return true;
    }

    return false; 
}

*/

// [최종 수정된 lookup 함수]
bool RangePredictorAlex::lookup(uint64_t address, IntPtr& out_predicted_ppn)
{
    const auto& stats = m_index->get_stats();	
    // 1. "floor" 연산을 수행하는 전용 API를 사용합니다.
    //    address보다 작거나 같은(<=) 키를 가진 마지막 원소를 찾습니다.
    auto candidate_it = m_index->find_last_no_greater_than(address);

    // 2. 'is_end()'는 이터레이터가 유효하지 않은 경우(예: 맵이 비어있음) true를 반환합니다.
    if (candidate_it.is_end())
    {
        log_file << "Fast Path Hits (1-access): " << stats.num_find_last_fast << std::endl;
        log_file << "Slow Path Hits (2+ access): " << stats.num_find_last_slow << std::endl;
	return false;
    }

    // 3. 'candidate_it'는 이제 유효한 후보(key <= address)를 가리킵니다.
    //    이 후보의 범위 안에 address가 있는지 확인합니다.
    uint64_t start_va = candidate_it.key();
    uint64_t end_va = candidate_it.payload().first;

    // 4. 'address'가 후보 범위 [start_va, end_va) 내에 있는지 확인합니다.
    if (address >= start_va && address < end_va)
    {
        // 찾았음 (Hit). PPN을 계산합니다.
        IntPtr ppn_offset = candidate_it.payload().second.offset;
        IntPtr current_vpn = address >> PAGE_SHIFT;
        IntPtr vpn_start = start_va >> PAGE_SHIFT;

        out_predicted_ppn = (current_vpn - vpn_start) + ppn_offset;
        log_file << "Fast Path Hits (1-access): " << stats.num_find_last_fast << std::endl;
        log_file << "Slow Path Hits (2+ access): " << stats.num_find_last_slow << std::endl;
	return true;
    }

    // 5. Miss: 'address'가 후보 범위에 속하지 않음 (범위 사이의 "틈"에 위치).
    log_file << "Fast Path Hits (1-access): " << stats.num_find_last_fast << std::endl;
    log_file << "Slow Path Hits (2+ access): " << stats.num_find_last_slow << std::endl;
    return false;
}

bool RangePredictorAlex::get_access_cost(uint64_t address, std::vector<IntPtr>& out_accessedAddresses)
{
    out_accessedAddresses.clear();
    
    // 'find_last_no_greater_than_and_log' (로깅 *있는* 버전) 호출
    auto candidate_it = m_index->find_last_no_greater_than_and_log(address, out_accessedAddresses);
    
    if (candidate_it.is_end())
    {
        return false;
    }
    
    uint64_t start_va = candidate_it.key();
    uint64_t end_va = candidate_it.payload().first;

    // Hit인 경우 true 반환
    return (address >= start_va && address < end_va);
}
} // namespace ParametricDramDirectoryMSI
