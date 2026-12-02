#include <optional>
#include <cstddef>
#include <limits>
using BlockId = std::size_t;
using StoragePtr  = std::unique_ptr<std::byte[], AlignedDeleter>

inline bool will_add_overflow(std::size_t a, std::size_t b) noexcept {
    return a > std::numeric_limits<std::size_t>::max() - b;
}

struct AlignedDeleter
{   
    explicit AlignedDeleter( std::size_t alignment = 0) : alignment_(alignment){}
    void operator()(std::byte*ptr) const noexcept
    {
        if(ptr != nullptr)
         :: operator delete[](ptr, std:: align_val_t{alignment_});
    }
    private:
        std::size_t alignment_ = 0;
};


class FixedBlockMemoryPool
{
    public:

    explicit FixedBlockMemoryPool(std::size_t block_size,
                                  std::size_t block_count,
                                  std::size_t alignment = 64                                
    )
    {
         if (block_size == 0 || block_count == 0)
       throw std::invalid_argument("block_size and block_count must be > 0");

        if (alignment == 0 || (alignment & (alignment - 1)) != 0)
       throw std::invalid_argument("alignment must be a power of 2");

        if (will_add_overflow(block_size, alignment - 1))
       throw std::overflow_error("block_size alignment overflow");

        block_size_ = block_size;
        block_count_ = block_count;
        stride_ = (block_size + alignment - 1) & ~(alignment - 1);
        alignment_ = alignment;
        if (stride_ > std::numeric_limits<std::size_t>::max() / block_count) 
            throw std::overflow_error("total pool size overflow");

        const std::size_t total_bytes = stride_ * block_count;
        void* raw = ::operator new[](total_bytes, std::align_val_t{alignment_});
        storage_  = std::unique_ptr<std::byte[], AlignedDeleter>(static_cast<std::byte*>(raw) , AlignedDeleter{alignment_});
        
        allocated_.assign(block_count_,0);
        free_list_.reserve(block_count_);
        for(size_t  i = block_count_ ; i >0 ;--i )
            free_list_.push_back(i-1);
    }

    FixedBlockMemoryPool(const FixedBlockMemoryPool&) = delete;
    FixedBlockMemoryPool& operator=(const FixedBlockMemoryPool&) = delete;

        std::optional<BlockId> allocate() noexcept
        {
            if(!free_list_.empty())
            {   
                auto id = free_list_.back();
                allocated_[id] = 1;
                free_list_.pop_back();
                ++allocated_count_;
                return id;
            }
            return std::nullopt;
        }
        
        bool release(BlockId id) noexcept
        {
            if(allocated_[id] == 0 || id >= block_count_ ) return false;
            
            free_list_.push_back(id);
            allocated_[id] = 0;
            --allocated_count_;
            return true;
        }

        std::byte* data(BlockId id) noexcept
        {   
            if (id >= block_count_ || allocated_[id] == 0) {
                return nullptr;
            }
            return storage_.get() + id*stride_;
        }
        const std::byte* data(BlockId id) const noexcept 
        {
            if (id >= block_count_ || allocated_[id] == 0) {
                return nullptr;
            }
             return storage_.get() + id*stride_;
        }

        




        //状态查询接口
        std::size_t block_size() const noexcept
        {
            return block_size_;
        }

        std::size_t stride() const noexcept
        {
            return stride_;
        }
        
        std::size_t alignment() const noexcept
        {
            return alignment_;
        }  

        std::size_t capacity() const noexcept
        {
            return block_count_;
        }
        std::size_t allocated_count() const noexcept
        {
            return allocated_count_;
        }
        std::size_t free_count() const noexcept
        {
            return block_count_ - allocated_count_;
        }
        bool is_allocated(BlockId id) const noexcept
        {
            return allocated_[id] == 1; 
        }
    private:
        std::size_t block_size_;
        std::size_t block_count_;
        std::size_t alignment_;
        std::size_t stride_;
        std::size_t allocated_count_ = 0;

        StoragePtr storage_;
        std::vector<BlockId> free_list_;
        std::vector<std::uint8_t> allocated_;
};