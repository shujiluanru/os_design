#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace vm {

enum class Algorithm { FIFO, LRU };

struct Access {
    int page;
    bool write = false;
};

struct PageEntry {
    int page{};
    std::optional<std::size_t> frame;
    bool valid{};
    bool dirty{};
};

struct Frame {
    std::optional<int> page;
    std::uint64_t loadedAt{};
    std::uint64_t lastUsedAt{};
};

struct Statistics {
    std::uint64_t accesses{};
    std::uint64_t faults{};
    std::uint64_t replacements{};
    std::uint64_t writeBacks{};

    double faultRate() const;
};

struct AccessResult {
    Access access;
    bool fault;
    std::size_t frame;
    std::optional<int> evictedPage;
    bool writeBack;
};

class Pager {
public:
    explicit Pager(std::size_t frames = 3, std::uint32_t pageSize = 4096,
                   Algorithm algorithm = Algorithm::FIFO);

    // Reset the page table, physical frames, and all counters.
    void reset(std::size_t frames, std::uint32_t pageSize, Algorithm algorithm);
    AccessResult access(Access request);

    Algorithm algorithm() const { return algorithm_; }
    std::uint32_t pageSize() const { return pageSize_; } // bytes
    const std::vector<Frame>& frames() const { return frames_; }
    const std::map<int, PageEntry>& pageTable() const { return table_; }
    Statistics statistics() const { return stats_; }

private:
    std::size_t chooseFrame() const;

    Algorithm algorithm_{};
    std::uint32_t pageSize_{};
    std::vector<Frame> frames_;
    std::map<int, PageEntry> table_;
    Statistics stats_;
};

} // namespace vm
