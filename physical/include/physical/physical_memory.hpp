#pragma once

#include <cstdint>
#include <list>
#include <map>
#include <vector>

namespace physical {

using Size = std::uint64_t; // KiB

enum class Mode { Fixed, Variable };
enum class Fit { First, Best };
enum class Result { Success, InvalidRequest, DuplicateProcess, NoSuitablePartition, ProcessNotFound };

struct Partition {
    Size start{};
    Size size{};
    int pid{}; // 0 denotes a free partition
    Size requested{};

    bool isFree() const { return pid == 0; }
};

struct Statistics {
    Size capacity{};
    Size requested{};
    Size occupied{};
    Size free{};
    Size largestFree{};
    Size internalFragmentation{};
    Size externalFragmentation{};
};

class Memory {
public:
    explicit Memory(Size capacity = 1024);

    // These calls reset the simulation. Invalid sizes throw std::invalid_argument.
    void configureFixed(const std::vector<Size>& sizes);
    void configureVariable(Size capacity);

    Mode mode() const { return mode_; }
    Result allocate(int pid, Size requested, Fit fit = Fit::First);
    Result release(int pid);

    // Copies ordered by starting address. UI code never mutates the model's storage.
    std::vector<Partition> snapshot() const;
    Statistics statistics() const;

private:
    struct FreeBlock {
        Size start;
        Size size;
    };

    Mode mode_{Mode::Variable};
    Size capacity_{};
    std::vector<Partition> fixed_;
    std::list<FreeBlock> free_; // variable free list, sorted by address
    std::map<int, Partition> allocated_;
};

} // namespace physical
