#pragma once
#include <cstddef>
#include <vector>
#include <limits>
#include <optional>

#include "fixed_block_pool.hpp"
#include "cache_types.hpp"

class BlockAllocator
{
    public:
    explicit BlockAllocator(KVCacheConfig config):
    ref_counts_(config.max_blocks,0) ,  pool_(validated(config).block_bytes, config.max_blocks, config.alignment)
    {
    }
    
    BlockAllocator(const BlockAllocator&) = delete;
    BlockAllocator& operator=(const BlockAllocator&) = delete;

    std::optional<BlockId> allocate() noexcept
    {
        auto id = pool_.allocate();
        if(!id.has_value()) return std::nullopt;
        ref_counts_[*id] = 1;
        return id;
    }

    bool retain(BlockId id) noexcept 
    {
        if( !(id < pool_.capacity() && ref_counts_[id] > 0 && ref_counts_[id] <std::numeric_limits<std::uint32_t>::max()))
        return false;
        
        ref_counts_[id] ++;
        return true;
    }

    bool release(BlockId id) noexcept
    {   
        if( !(id < pool_.capacity() && ref_counts_[id] > 0))
        return false;
        
        ref_counts_[id]--;
        if(ref_counts_[id] ==0) pool_.release(id);
        return true;
    }   

    std::byte* data(BlockId id) noexcept{
        return pool_.data(id);
    }
    const std::byte* data(BlockId id) const noexcept{
        return pool_.data(id);
    }

    //状态查询接口
    std::uint32_t ref_count(BlockId id) const noexcept
    {
        if(id >=pool_.capacity()) return 0;

        return ref_counts_[id];
    } 
    bool is_shared(BlockId id) const noexcept{
        if(id >=pool_.capacity()) return false;
        return ref_counts_[id] >1;    
    }         
    std::size_t capacity() const noexcept{
        return pool_.capacity();
    }          
    std::size_t allocated_count() const noexcept{
        return pool_.allocated_count();
    }      
    std::size_t free_count() const noexcept{
        return pool_.free_count();
    }            
    std::size_t block_size() const noexcept{
        return  pool_.block_size();
    }            




    private:
    static const KVCacheConfig& validated(const KVCacheConfig& cfg) { 
        cfg.validate(); 
        return cfg; 
    }


    FixedBlockMemoryPool pool_;
    std::vector<std::uint32_t> ref_counts_;
};