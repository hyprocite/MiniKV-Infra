#pragma once
using RequestId = std::uint64_t;
using TokenId = std::uint32_t;
using BlockId  = std::size_t;

struct KVCacheConfig 
{
    std::size_t block_tokens = 16;
    std::size_t max_blocks = 1024;
    std::size_t block_bytes = 4096;
    std::size_t alignment  = 64;
    std::size_t max_active_requests = 0;    //最大请求限制


    void validate() const
    {
        if(block_tokens == 0  || max_blocks==0 || block_bytes ==0 )
        throw std::invalid_argument("block_tokens, max_blocks, and block_bytes must be greater than 0");
        if(alignment & (alignment - 1 ) != 0)
        throw std::invalid_argument("alignment must be a non-zero power of two");
        
        return;
    }


     std::size_t max_token_capacity() const noexcept
     {
        return max_blocks * block_tokens;
     }
};


struct CacheStats {
    
    std::size_t total_blocks = 0;
    std::size_t allocated_blocks = 0;
    std::size_t free_blocks = 0;
    std::size_t active_requests = 0;
    std::size_t active_tokens = 0;

   
    std::size_t peak_allocated_blocks = 0;
    std::uint64_t total_allocations = 0;
    std::uint64_t total_releases = 0;
    std::uint64_t failed_allocations = 0;
    std::uint64_t completed_requests = 0;

    
    double utilization() const noexcept { 
        if(total_blocks == 0) return 0.0;
        else{
            return (static_cast<double>(allocated_blocks)/static_cast<double>(total_blocks));
        }
    }
    double peak_utilization() const noexcept { 
        if(total_blocks == 0) return 0.0;
        else{
            return (static_cast<double>(peak_allocated_blocks)/static_cast<double>(total_blocks));
        }
    }
    double internal_fragmentation(std::size_t block_tokens) const noexcept {
        std::size_t total_slots = allocated_blocks * block_tokens;
        if(total_slots == 0 || active_tokens >= total_slots) return 0.0;
        else{
            return static_cast<double>(total_slots- active_tokens) / static_cast<double>(total_slots);
        }
     }
};