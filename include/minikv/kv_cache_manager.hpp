#pragma once
#include <algorithm>
#include <vector>
#include <unordered_map>
#include <optional>
#include "block_allocator.hpp"
#include "cache_types.hpp"


struct RequestTable
{
    std::vector<BlockId> blocks;
    std::size_t token_count = 0;

    std::size_t num_blocks() const noexcept { return blocks.size(); }
    std::optional<BlockId> physical_block(std::size_t logical_index) const noexcept{
        if(logical_index >= blocks.size()) return std::nullopt;
        return blocks[logical_index];
    }
};



class KVCacheManager{
    public:

    explicit KVCacheManager(const KVCacheConfig& config)
    : config_(config),allocator_(config){}

    KVCacheManager(const KVCacheManager&) = delete;
    KVCacheManager& operator=(const KVCacheManager&) = delete;

    bool create_request(RequestId req_id, std::size_t prompt_tokens = 0){
        if(requests_.count(req_id) >0) return false;
        if(config_.max_active_requests >0 && requests_.size()>= config_.max_active_requests) return false;
        
        auto need = blocks_needed(prompt_tokens);
        if(need == 0) requests_.emplace(req_id, RequestTable{});
        else{
             auto acquired = allocate_blocks_atomic(need);
             if (!acquired.has_value()) return false;
             RequestTable RequestBlockTable{std::move(*acquired),prompt_tokens};
             requests_.emplace(req_id,std::move(RequestBlockTable));
             active_tokens_ += prompt_tokens;
             return true;
        }
        return true;
    }

    bool append_tokens(RequestId req_id, std::size_t num_tokens){
        auto it = requests_.find(req_id);
        if(it == requests_.end()) return false;
        if(num_tokens == 0) return true;

        const std::size_t old_blocks = it->second.blocks.size();
        const std::size_t new_tokens = it->second.token_count+ num_tokens;
        const std::size_t needed_blocks = blocks_needed(new_tokens);
        const std::size_t new_blocks = needed_blocks - old_blocks;

        if(new_blocks >0)
        {
            it->second.blocks.reserve(needed_blocks);
            auto ac = allocate_blocks_atomic(new_blocks);
            if(!ac.has_value()) return false;
            it->second.blocks.insert(it->second.blocks.end(), ac->begin(), ac->end());   
        }
        active_tokens_ += num_tokens;
        it->second.token_count = new_tokens;
        return true;
     }


     bool finish_request(RequestId req_id){
        auto it = requests_.find(req_id);
        if(it == requests_.end()) return false;
        for (auto block :it->second.blocks)
        {
           if(allocator_.release(block))  ++total_releases_;
        } 
        active_tokens_ -= it->second.token_count;
        ++completed_requests_;
        requests_.erase(it);
        return true;
     }
    private:
    std::size_t blocks_needed(std::size_t token_count)const noexcept{
        if(token_count ==0 ) return 0;
        else{
            return (token_count-1)/config_.block_tokens +1 ;
        }
    }



    std::optional<std::vector<BlockId>> allocate_blocks_atomic(std::size_t count){
        std::vector<BlockId> acquired;
        acquired.reserve(count);
        for(size_t i = 0 ; i < count ; i++)
        {
            auto id = allocator_.allocate();
            if(!id.has_value()){
                for(BlockId rollback_id : acquired)
                {   
                    allocator_.release(rollback_id);
                }
                ++failed_allocations_;
                return std::nullopt;
             }
             acquired.push_back(*id);
        }
         total_allocations_ +=count;
         peak_allocated_blocks_ = std::max(peak_allocated_blocks_, allocator_.allocated_count());
        return acquired;
      }



    private:
    KVCacheConfig config_;
    BlockAllocator allocator_;
    std::unordered_map<RequestId,RequestTable> requests_;


    //标志位
    std::size_t active_tokens_ = 0;
    std::size_t peak_allocated_blocks_ = 0;
    std::uint64_t total_allocations_ = 0;
    std::uint64_t total_releases_ = 0;
    std::uint64_t failed_allocations_ = 0;
    std::uint64_t completed_requests_ = 0;
};