#include "vm/pager.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace vm;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void checkMappings(const Pager& pager) {
    for (const auto& [page, entry] : pager.pageTable()) {
        check(entry.page == page, "page table key matches page number");
        check(entry.valid == entry.frame.has_value(), "valid bit matches frame mapping");
        if (entry.valid) {
            check(*entry.frame < pager.frames().size() && pager.frames()[*entry.frame].page == page,
                  "valid entry maps to its physical frame");
        } else {
            check(!entry.dirty, "evicted entry is clean after write-back");
        }
    }
    for (std::size_t frame = 0; frame < pager.frames().size(); ++frame) {
        if (pager.frames()[frame].page) {
            const auto& entry = pager.pageTable().at(*pager.frames()[frame].page);
            check(entry.valid && entry.frame == frame, "every occupied frame has one valid entry");
        }
    }
}

int main() {
    for (Algorithm algorithm : {Algorithm::FIFO, Algorithm::LRU}) {
        Pager pager(3, 4096, algorithm);
        check(pager.statistics().faultRate() == 0.0, "empty run has zero fault rate");
        check(pager.access({1, true}).fault, "write first faults and sets dirty bit");
        pager.access({2});
        pager.access({3});
        check(!pager.access({1}).fault && pager.pageTable().at(1).dirty, "read hit preserves dirty bit");
        const auto result = pager.access({4});
        const int expectedVictim = algorithm == Algorithm::FIFO ? 1 : 2;
        check(result.evictedPage == expectedVictim, "FIFO and LRU select different victims");
        check(result.writeBack == (expectedVictim == 1), "dirty victim is written back");
        check(pager.statistics().faults == 4 && pager.statistics().replacements == 1, "fault and replacement counts");
        check(std::abs(pager.statistics().faultRate() - 0.8) < 1e-9, "fault rate");
        checkMappings(pager);
        check(!pager.pageTable().at(expectedVictim).valid, "victim entry invalidated");
        check(pager.access({expectedVictim}).fault, "evicted page faults when accessed again");
        checkMappings(pager);
    }

    const int sequence[] = {7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2};
    for (Algorithm algorithm : {Algorithm::FIFO, Algorithm::LRU}) {
        Pager pager(3, 1024, algorithm);
        for (int page : sequence) {
            pager.access({page});
            checkMappings(pager);
        }
        check(pager.statistics().faults == (algorithm == Algorithm::FIFO ? 10U : 9U),
              "classic reference sequence fault count");
        pager.reset(1, 2048, algorithm);
        for (int page = 0; page < 6; ++page) {
            pager.access({page, true});
        }
        check(pager.statistics().faultRate() == 1.0 && pager.statistics().writeBacks == 5,
              "one-frame high-fault scenario with dirty write-backs");
        check(pager.pageSize() == 2048 && pager.frames().size() == 1, "configurable frame count and page size");
        checkMappings(pager);
        try {
            pager.access({-1});
            check(false, "negative page must throw");
        } catch (const std::invalid_argument&) {
            check(pager.statistics().accesses == 6, "invalid access preserves counters");
        }
        try {
            pager.reset(0, 4096, algorithm);
            check(false, "zero frames must throw");
        } catch (const std::invalid_argument&) {
            check(pager.frames().size() == 1, "invalid reset preserves configuration");
        }
    }
    std::cout << "Virtual memory tests passed.\n";
}
