#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace arenix {
inline constexpr std::size_t cache_line_hint = 64;
struct Stats {
    std::size_t blocks{}, reserved{}, requested{}, padding{}, allocations{}, peak_requested{};
    std::size_t consumed() const { return requested + padding; }
    std::size_t unused() const { return reserved - consumed(); }
};

// Region lifetime: individual frees are intentionally unsupported.
// Not synchronized: use a separate Arena per thread.
class Arena {
    struct AlignedDelete {
        std::size_t alignment;
        void operator()(std::byte* p) const noexcept {
            ::operator delete(p, std::align_val_t(alignment));
        }
    };
    struct Block {
        std::unique_ptr<std::byte, AlignedDelete> memory;
        std::size_t capacity;
        std::size_t cursor = 0;
        Block(std::size_t cap, std::size_t alignment)
            : memory(static_cast<std::byte*>(::operator new(cap, std::align_val_t(alignment))),
                     AlignedDelete{alignment}), capacity(cap) {}
        Block(Block&&) noexcept = default;
        Block& operator=(Block&&) noexcept = default;
        Block(const Block&) = delete;
    };
    std::vector<Block> blocks_;
    std::size_t block_size_, active_ = 0;
    Stats stats_{};

    static bool legal_alignment(std::size_t a) {
        return a && !(a & (a-1)) && a <= 4096;
    }
    static std::size_t checked_add(std::size_t a, std::size_t b) {
        if (b > std::numeric_limits<std::size_t>::max() - a) throw std::bad_alloc{};
        return a+b;
    }
    void* try_allocate(Block& b, std::size_t bytes, std::size_t alignment) {
        if (bytes > b.capacity-b.cursor) return nullptr;
        void* ptr = b.memory.get()+b.cursor;
        std::size_t space = b.capacity-b.cursor;
        if (!std::align(alignment, bytes, ptr, space)) return nullptr;
        const auto offset = static_cast<std::size_t>(static_cast<std::byte*>(ptr)-b.memory.get());
        const auto padding = offset-b.cursor;
        // Calculate before mutating the block, preserving invariants on overflow.
        const auto requested = checked_add(stats_.requested,bytes);
        const auto padded = checked_add(stats_.padding,padding);
        const auto allocations = checked_add(stats_.allocations,1);
        b.cursor=offset+bytes;
        stats_.requested=requested;
        stats_.padding=padded;
        stats_.allocations=allocations;
        stats_.peak_requested=std::max(stats_.peak_requested,requested);
        return ptr;
    }
public:
    explicit Arena(std::size_t block_size = 64*1024) : block_size_(block_size) {
        if (!block_size_) throw std::invalid_argument("Block size must be positive");
    }
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    Arena(Arena&&) = delete;
    Arena& operator=(Arena&&) = delete;

    // Throws on zero bytes, invalid alignment, and allocation failure.
    // Returned memory is uninitialized; start object lifetimes before typed use.
    void* allocate(std::size_t bytes, std::size_t alignment = alignof(std::max_align_t)) {
        if (!bytes) throw std::invalid_argument("Allocation size must be positive");
        if (!legal_alignment(alignment)) throw std::invalid_argument("Alignment must be a power of two <= 4096");
        for (; active_<blocks_.size(); ++active_) {
            if (void* result=try_allocate(blocks_[active_],bytes,alignment)) return result;
        }
        const auto capacity = std::max(block_size_,bytes);
        const auto new_reserved = checked_add(stats_.reserved,capacity);
        blocks_.emplace_back(capacity,std::max(cache_line_hint,alignment));
        stats_.blocks=blocks_.size();
        stats_.reserved=new_reserved;
        // The new block is allocated with at least the requested alignment.
        if (void* result=try_allocate(blocks_[active_],bytes,alignment)) return result;
        throw std::bad_alloc{};
    }
    template<class T, class... Args>
    T* make(Args&&... args) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "Arena::make requires trivially destructible objects");
        return ::new (allocate(sizeof(T),alignof(T))) T(std::forward<Args>(args)...);
    }
    // Invalidates ALL previously returned pointers; retains storage for reuse.
    void reset() noexcept {
        for (auto& block : blocks_) block.cursor=0;
        active_=0;
        stats_.requested=stats_.padding=stats_.allocations=0;
    }
    // Invalidates all pointers and returns region memory to the C++ allocator.
    void release() noexcept {
        blocks_.clear();
        active_=0;
        stats_.blocks=stats_.reserved=stats_.requested=stats_.padding=stats_.allocations=0;
    }
    Stats stats() const noexcept { return stats_; }
};
} // namespace arenix
