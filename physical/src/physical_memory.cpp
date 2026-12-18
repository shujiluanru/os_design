#include "physical/physical_memory.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace physical {

Memory::Memory(Size capacity) {
    configureVariable(capacity);
}
//固定分区初始化方法实现
void Memory::configureFixed(const std::vector<Size>& sizes) {
    if (sizes.empty()) {
        throw std::invalid_argument("at least one fixed partition is required");
    }

    std::vector<Partition> partitions;
    Size total = 0;
    for (const Size size : sizes) {
        //遍历用户输入的每一个起始分区的大小，通过了累加计算起始地址
        if (size == 0 || size > std::numeric_limits<Size>::max() - total) {
            throw std::invalid_argument("invalid fixed partition size or total");
        }
        partitions.push_back({total, size, 0, 0});//参数分别是分区起始地址，大小，进程号和申请内存大小
        total += size;
    }

    fixed_.swap(partitions);
    free_.clear();
    allocated_.clear();
    capacity_ = total;
    mode_ = Mode::Fixed;
    //保存固定分区，清空旧实验分配的数据，更新内存总容量及当前模式
}

//可变分区初始化（基于链表）
void Memory::configureVariable(Size capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("memory capacity must be positive");
    }
    std::list<FreeBlock> blocks{{0, capacity}};//freeblock是可变分区结构，从开始到结束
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
        //固定分区分配，遍历全部固定分区，寻找处于空闲状态并且分区大小大于申请大小的分区
        for (auto& part : fixed_) {
            if (part.isFree() && part.size >= requested) {
                part.pid = pid;
                part.requested = requested;
                return Result::Success;
            }
        }
        return Result::NoSuitablePartition;
    }
    //首次适应算法和最佳适应算法start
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
    //首次适应算法和最佳适应算法end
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
//分配回收算法
Result Memory::release(int pid) {
    if (pid <= 0) {
        return Result::InvalidRequest;
    }
    //1.对于固定分区的回收，直接清除占用即可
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
    //2可变回收的步骤
    //2.1找到被回收的进程
    const auto process = allocated_.find(pid);
    if (process == allocated_.end()) {
        return Result::ProcessNotFound;
    }
    const auto& part = process->second;
    const auto next = std::find_if(free_.begin(), free_.end(), [&part](const FreeBlock& block) {
        return block.start > part.start;
    });
    //2.2将回收的分区按地址顺序插入空闲链表
    auto block = free_.insert(next, {part.start, part.size});
    allocated_.erase(process);
    //2.3检查前后两个空闲块是否相邻，如果上一个空闲块的结束地址等于当前块的起始地址时，就可以合并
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
//内存碎片统计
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
