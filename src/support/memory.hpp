// ============================================================================
// File: src/support/memory.hpp
// Purpose: Monotonic arena allocator with destructor tracking
// ============================================================================
#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "types.hpp"

namespace zephyr {

/// Bump allocator that destroys objects in reverse construction order.
class Arena {
public:
    /// Construct an arena with a given initial block size.
    explicit Arena(usize block_size = 64U * 1024U) : block_size_(block_size) { add_block(); }

    /// Destroy every object still alive in the arena.
    ~Arena() { reset(); }

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    Arena(Arena&&) = delete;
    Arena& operator=(Arena&&) = delete;

    /// Construct one object in arena storage and register its destructor.
    template <class T, class... Args>
    T& create(Args&&... args) {
        void* const storage = allocate(sizeof(T), alignof(T));
        T* const object = std::construct_at(static_cast<T*>(storage), std::forward<Args>(args)...);
        destructors_.emplace_back(object, +[](void* ptr) noexcept {
            std::destroy_at(static_cast<T*>(ptr));
        });
        return *object;
    }

    /// Destroy all live objects; allocated blocks are kept for reuse.
    void reset() noexcept {
        for (auto it = destructors_.rbegin(); it != destructors_.rend(); ++it) {
            it->second(it->first);
        }
        destructors_.clear();
        cursor_ = 0;
    }

    /// Number of objects currently alive in the arena.
    [[nodiscard]] usize live_count() const noexcept { return destructors_.size(); }

private:
    using Destroy = void (*)(void*) noexcept;

    void add_block() {
        blocks_.emplace_back(std::make_unique<unsigned char[]>(block_size_));
        cursor_ = 0;
    }

    void* allocate(usize size, usize alignment) {
        unsigned char* const base = blocks_.back().get() + cursor_;
        const usize address = reinterpret_cast<usize>(base);
        const usize aligned = (address + alignment - 1U) & ~(alignment - 1U);
        const usize padding = aligned - address;
        if (cursor_ + padding + size > block_size_) {
            add_block();
            return allocate(size, alignment);
        }
        cursor_ += padding;
        void* const result = blocks_.back().get() + cursor_;
        cursor_ += size;
        return result;
    }

    usize block_size_;
    usize cursor_ = 0;
    std::vector<std::unique_ptr<unsigned char[]>> blocks_;
    std::vector<std::pair<void*, Destroy>> destructors_;
};

} // namespace zephyr
