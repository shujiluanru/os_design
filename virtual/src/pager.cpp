#include "vm/pager.hpp"

#include <stdexcept>

namespace vm {

double Statistics::faultRate() const {
    return accesses == 0 ? 0.0 : static_cast<double>(faults) / static_cast<double>(accesses);
}

Pager::Pager(std::size_t frames, std::uint32_t pageSize, Algorithm algorithm) {
    reset(frames, pageSize, algorithm);
}

void Pager::reset(std::size_t frames, std::uint32_t pageSize, Algorithm algorithm) {
    if (frames == 0 || pageSize == 0) {
        throw std::invalid_argument("frame count and page size must be positive");
    }
    std::vector<Frame> emptyFrames(frames);
    frames_.swap(emptyFrames);
    table_.clear();
    stats_ = {};
    pageSize_ = pageSize;
    algorithm_ = algorithm;
}

std::size_t Pager::chooseFrame() const {
    std::size_t selected = 0;
    for (std::size_t i = 0; i < frames_.size(); ++i) {
        const auto& current = frames_[i];
        if (!current.page) {
            return i;
        }
        const auto& candidate = frames_[selected];
        const auto currentTime = algorithm_ == Algorithm::FIFO ? current.loadedAt : current.lastUsedAt;
        const auto candidateTime = algorithm_ == Algorithm::FIFO ? candidate.loadedAt : candidate.lastUsedAt;
        if (currentTime < candidateTime) {
            selected = i;
        }
    }
    return selected;
}

AccessResult Pager::access(Access request) {
    if (request.page < 0) {
        throw std::invalid_argument("page number must be nonnegative");
    }

    auto& entry = table_.try_emplace(request.page, PageEntry{request.page, {}, false, false}).first->second;
    ++stats_.accesses;
    if (entry.valid) {
        const auto frame = *entry.frame;
        frames_[frame].lastUsedAt = stats_.accesses;
        entry.dirty = entry.dirty || request.write;
        return {request, false, frame, {}, false};
    }

    ++stats_.faults;
    const std::size_t frame = chooseFrame();
    const auto victim = frames_[frame].page;
    bool writeBack = false;
    if (victim) {
        auto& oldEntry = table_.at(*victim);
        writeBack = oldEntry.dirty;
        ++stats_.replacements;
        if (writeBack) {
            ++stats_.writeBacks;
        }
        oldEntry.valid = false;
        oldEntry.dirty = false;
        oldEntry.frame.reset();
    }

    frames_[frame] = {request.page, stats_.accesses, stats_.accesses};
    entry.frame = frame;
    entry.valid = true;
    entry.dirty = request.write;
    return {request, true, frame, victim, writeBack};
}

} // namespace vm
