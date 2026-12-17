#include "physical/physical_memory.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace physical;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void checkCoverage(const Memory& memory) {
    Size address = 0;
    bool previousFree = false;
    for (const auto& part : memory.snapshot()) {
        check(part.start == address && part.size > 0, "partitions must cover memory continuously");
        if (memory.mode() == Mode::Variable) {
            check(!(previousFree && part.isFree()), "adjacent free blocks must be merged");
        }
        previousFree = part.isFree();
        address += part.size;
    }
    const auto stats = memory.statistics();
    check(address == stats.capacity && stats.occupied + stats.free == stats.capacity,
          "all memory must be accounted for");
}

int main() {
    Memory memory;
    memory.configureFixed({128, 256, 128});
    check(memory.allocate(1, 100) == Result::Success, "fixed partition allocation");
    check(memory.allocate(2, 128) == Result::Success, "first adequate fixed partition");
    check(memory.allocate(1, 1) == Result::DuplicateProcess, "duplicate PID rejected");
    check(memory.allocate(3, 150) == Result::NoSuitablePartition, "fixed partition shortage");
    check(memory.statistics().internalFragmentation == 156, "fixed internal fragmentation");
    check(memory.release(2) == Result::Success, "fixed release");
    check(memory.release(2) == Result::ProcessNotFound, "double release rejected");
    checkCoverage(memory);

    memory.configureVariable(100);
    for (int pid = 1; pid <= 4; ++pid) {
        check(memory.allocate(pid, 20) == Result::Success, "variable allocation");
    }
    memory.release(1);
    memory.release(3);
    check(memory.statistics().externalFragmentation == 40, "external fragmentation exists");
    check(memory.allocate(5, 30) == Result::NoSuitablePartition, "total free is not contiguous");
    check(memory.release(2) == Result::Success, "release joins free neighbors");
    check(memory.snapshot().front().size == 60, "both neighbors merged");
    check(memory.release(4) == Result::Success, "release remaining process");
    check(memory.snapshot().size() == 1 && memory.snapshot()[0].size == 100, "complete coalescing");
    checkCoverage(memory);

    for (Fit fit : {Fit::First, Fit::Best}) {
        memory.configureVariable(160);
        memory.allocate(1, 60);
        memory.allocate(2, 10);
        memory.allocate(3, 30);
        memory.allocate(4, 60);
        memory.release(1);
        memory.release(3);
        check(memory.allocate(5, 25, fit) == Result::Success, "strategy allocation");
        const auto expectedStart = fit == Fit::First ? 0U : 70U;
        bool found = false;
        for (const auto& part : memory.snapshot()) {
            if (part.pid == 5) {
                found = part.start == expectedStart;
            }
        }
        check(found, "first and best fit must choose different holes");
        checkCoverage(memory);
    }

    memory.configureVariable(16);
    check(memory.allocate(0, 1) == Result::InvalidRequest, "invalid PID");
    check(memory.allocate(1, 0) == Result::InvalidRequest, "zero-sized request");
    check(memory.allocate(1, 16) == Result::Success && memory.statistics().free == 0, "exact fit");
    check(memory.release(1) == Result::Success, "exact-fit release");
    try {
        memory.configureFixed({std::numeric_limits<Size>::max(), 1});
        check(false, "overflowing configuration must throw");
    } catch (const std::invalid_argument&) {
        check(memory.statistics().capacity == 16, "invalid configuration preserves memory");
    }
    checkCoverage(memory);
    std::cout << "Physical memory tests passed.\n";
}
