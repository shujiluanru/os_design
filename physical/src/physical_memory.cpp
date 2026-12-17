#include "physical/physical_memory.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace physical {

Memory::Memory(Size capacity) {
    configureVariable(capacity);
}

void Memory::configureFixed(const std::vector<Size>& sizes) {
    if (sizes.empty()) {
        throw std::invalid_argument("at least one fixed partition is required");
    }

    std::vector<Partition> partitions;
    Size total = 0;
    for (const Size size : sizes) {
        if (size == 0 || size > std::numeric_limits<Size>::max() - total) {
            throw std::invalid_argument("invalid fixed partition size or total");
        }
        partitions.push_back({total, size, 0, 0});
        total += size;
    }

    fixed_.swap(partitions);
    free_.clear();
    allocated_.clear();
    capacity_ = total;
    mode_ = Mode::Fixed;
}

void Memory::configureVariable(Size capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("memory capacity must be positive");
    }
    std::list<FreeBlock> blocks{{0, capacity}};
    free_.swap(blocks);
    fixed_.clear();
    allocated_.clear();
    capacity_ = capacity;
    mode_ = Mode::Variable;
}

Result Memory::allocate(int pid, Size requested, Fit fit) {
    if (pid <= 0 || requested == 0) {
        return Result::InvalidRequest;
    }

    if (mode_ == Mode::Fixed) {
        if (std::any_of(fixed_.begin(), fixed_.end(), [pid](const Partition& part) {
                return part.pid == pid;
            })) {
            return Result::DuplicateProcess;
        }
        for (auto& part : fixed_) {
            if (part.isFree() && part.size >= requested) {
                part.pid = pid;
                part.requested = requested;
                return Result::Success;
            }
        }
        return Result::NoSuitablePartition;
    }

    if (allocated_.count(pid) != 0) {
        return Result::DuplicateProcess;
    }

    auto selected = free_.end();
    for (auto it = free_.begin(); it != free_.end(); ++it) {
        if (it->size < requested) {
            continue;
        }
        if (selected == free_.end() || it->size < selected->size) {
            selected = it;
        }
        if (fit == Fit::First || it->size == requested) {
            break;
        }
    }
    if (selected == free_.end()) {
        return Result::NoSuitablePartition;
    }

    allocated_.emplace(pid, Partition{selected->start, requested, pid, requested});
    if (selected->size == requested) {
        free_.erase(selected);
    } else {
        selected->start += requested;
        selected->size -= requested;
    }
    return Result::Success;
}

Result Memory::release(int pid) {
    if (pid <= 0) {
        return Result::InvalidRequest;
    }
    if (mode_ == Mode::Fixed) {
        for (auto& part : fixed_) {
            if (part.pid == pid) {
                part.pid = 0;
                part.requested = 0;
                return Result::Success;
            }
        }
        return Result::ProcessNotFound;
    }

    const auto process = allocated_.find(pid);
    if (process == allocated_.end()) {
        return Result::ProcessNotFound;
    }
    const auto& part = process->second;
    const auto next = std::find_if(free_.begin(), free_.end(), [&part](const FreeBlock& block) {
        return block.start > part.start;
    });
    auto block = free_.insert(next, {part.start, part.size});
    allocated_.erase(process);

    if (block != free_.begin()) {
        const auto previous = std::prev(block);
        if (previous->start + previous->size == block->start) {
            previous->size += block->size;
            free_.erase(block);
            block = previous;
        }
    }
    const auto following = std::next(block);
    if (following != free_.end() && block->start + block->size == following->start) {
        block->size += following->size;
        free_.erase(following);
    }
    return Result::Success;
}

std::vector<Partition> Memory::snapshot() const {
    if (mode_ == Mode::Fixed) {
        return fixed_;
    }
    std::vector<Partition> partitions;
    partitions.reserve(free_.size() + allocated_.size());
    for (const auto& block : free_) {
        partitions.push_back({block.start, block.size, 0, 0});
    }
    for (const auto& entry : allocated_) {
        partitions.push_back(entry.second);
    }
    std::sort(partitions.begin(), partitions.end(), [](const Partition& a, const Partition& b) {
        return a.start < b.start;
    });
    return partitions;
}

Statistics Memory::statistics() const {
    Statistics stats;
    stats.capacity = capacity_;
    for (const auto& part : snapshot()) {
        if (part.isFree()) {
            stats.free += part.size;
            stats.largestFree = std::max(stats.largestFree, part.size);
        } else {
            stats.occupied += part.size;
            stats.requested += part.requested;
        }
    }
    stats.internalFragmentation = stats.occupied - stats.requested;
    if (mode_ == Mode::Variable) {
        stats.externalFragmentation = stats.free - stats.largestFree;
    }
    return stats;
}

} // namespace physical
