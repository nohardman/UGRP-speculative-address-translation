#pragma once

#include "common.h"
#include <string>
#include <map>

class RmmWalkerBaseline {
public:
    RmmWalkerBaseline();
    void run_online_simulation(const std::string& radix_log_file);
    void print_stats() const;

private:
    std::map<uint64_t, RangeEntry> range_table;

    void handle_allocation(uint64_t vpn, uint64_t ppn);
    bool find_ppn(uint64_t vpn, uint64_t& ppn_out);

    bool parse_access(const std::string& line, uint64_t& vpn_out);
    bool parse_allocation(const std::string& line, uint64_t& vpn_out, uint64_t& ppn_out);

    long long total_page_walks;
    long long hits;
    long long misses;
    long long allocations_processed;
    long long merges_done;
};
