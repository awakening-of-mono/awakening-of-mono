#pragma once
// Disc reads off the main thread (no PS2 equivalent). Every EE thread runs on the host's main thread, so a read the
// sheet servicer waits for would hold the picture too. A worker reads the blocks the stream asked for, and then what
// follows them on the disc; the servicer waits in its own state (file_backend.h discAwait) and copies from here.
// It holds the disc's own bytes, below NicoOverlay: nothing here goes stale when a slot changes.
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace kernel {

class DiscReadAhead {
public:
    static constexpr std::uint64_t kBlock = 64 * 1024;
    static constexpr int kBlocks = 32;                      // 2 MB in all
    static constexpr std::uint64_t kMaxWant = kBlock * 15;  // with the block it starts in, half of them
    static constexpr std::uint64_t kAhead = kBlock * 16;
    static constexpr int kRun = 4;  // blocks in one read: a new request waits for no more than that

    using Reader = std::function<std::size_t(std::uint64_t off, void* dst, std::size_t n)>;
    explicit DiscReadAhead(Reader reader) : reader_(std::move(reader)) {}
    DiscReadAhead(const DiscReadAhead&) = delete;
    DiscReadAhead& operator=(const DiscReadAhead&) = delete;
    ~DiscReadAhead() {
        {
            std::lock_guard<std::mutex> lock(mu_);
            stop_ = true;
        }
        work_.notify_all();
        if (worker_.joinable())
            worker_.join();
    }

    // Asks for [off, off+n), then for what follows it. It replaces the request before it.
    void want(std::uint64_t off, std::uint64_t n) {
        if (n == 0 || n > kMaxWant)
            return;
        {
            std::lock_guard<std::mutex> lock(mu_);
            first_ = off / kBlock;
            needEnd_ = (off + n - 1) / kBlock + 1;
            aheadEnd_ = std::max(needEnd_, first_ + kAhead / kBlock);
            if (!data_) {
                data_ = std::make_unique<std::uint8_t[]>(kBlock * kBlocks);
                run_ = std::make_unique<std::uint8_t[]>(kBlock * kRun);
                worker_ = std::thread([this] { work(); });
            }
        }
        work_.notify_one();
    }

    // Whether the worker is through with [off, off+n), read or failed; waits up to `limit` for it.
    bool wait(std::uint64_t off, std::uint64_t n, std::chrono::microseconds limit) {
        std::unique_lock<std::mutex> lock(mu_);
        return done_.wait_for(lock, limit, [&] { return through(off, n); });
    }

    // False, and nothing copied, unless all of [off, off+n) is here.
    bool copy(std::uint64_t off, void* dst, std::size_t n) {
        std::lock_guard<std::mutex> lock(mu_);
        if (n == 0)
            return false;
        for (std::uint64_t b = off / kBlock; b <= (off + n - 1) / kBlock; ++b) {
            Block* const k = find(b);
            if (!k)
                return false;
            if (k->size < std::min(off + n, (b + 1) * kBlock) - b * kBlock) {
                k->index =
                    kNone;  // a read error or the disc's end: the caller's own read decides, the next one retries
                return false;
            }
        }
        std::uint8_t* d = static_cast<std::uint8_t*>(dst);
        while (n != 0) {
            Block* const k = find(off / kBlock);
            const std::uint64_t at = off % kBlock;
            const std::size_t part = static_cast<std::size_t>(std::min<std::uint64_t>(n, kBlock - at));
            std::memcpy(d, bytes(*k) + at, part);
            k->used = ++clock_;
            d += part;
            off += part;
            n -= part;
        }
        return true;
    }

private:
    static constexpr std::uint64_t kNone = ~0ull;
    struct Block {
        std::uint64_t index = kNone;
        std::uint64_t used = 0;
        std::size_t size = 0;
    };

    Block* find(std::uint64_t index) {
        for (Block& b : blocks_)
            if (b.index == index)
                return &b;
        return nullptr;
    }
    std::uint8_t* bytes(const Block& b) { return data_.get() + static_cast<std::size_t>(&b - blocks_) * kBlock; }
    bool through(std::uint64_t off, std::uint64_t n) {
        for (std::uint64_t b = off / kBlock; b <= (off + n - 1) / kBlock; ++b)
            if (!find(b))
                return false;
        return true;
    }
    // The next blocks to read: what was asked for first, then what follows it.
    bool pick(std::uint64_t& at, int& count) {
        at = first_;
        while (at < aheadEnd_ && find(at))
            ++at;
        if (at >= aheadEnd_)
            return false;
        const std::uint64_t end = at < needEnd_ ? needEnd_ : aheadEnd_;
        count = 1;
        while (count < kRun && at + static_cast<std::uint64_t>(count) < end &&
               !find(at + static_cast<std::uint64_t>(count)))
            ++count;
        return true;
    }
    void keep(std::uint64_t index, const std::uint8_t* src, std::size_t size) {
        Block* slot = nullptr;
        for (Block& b : blocks_) {
            if (b.index != kNone && b.index >= first_ && b.index < aheadEnd_)
                continue;
            if (!slot || b.index == kNone || (slot->index != kNone && b.used < slot->used))
                slot = &b;
        }
        if (!slot)
            return;
        std::memcpy(bytes(*slot), src, size);
        slot->index = index;
        slot->size = size;
        slot->used = ++clock_;
    }
    void work() {
        std::unique_lock<std::mutex> lock(mu_);
        for (;;) {
            std::uint64_t at = 0;
            int count = 0;
            work_.wait(lock, [&] { return stop_ || pick(at, count); });
            if (stop_)
                return;
            lock.unlock();
            const std::size_t got = reader_(at * kBlock, run_.get(), static_cast<std::size_t>(count) * kBlock);
            lock.lock();
            for (int i = 0; i < count; ++i) {
                const std::size_t from = static_cast<std::size_t>(i) * kBlock;
                const std::size_t size = got > from ? std::min<std::size_t>(got - from, kBlock) : 0;
                if (!find(at + static_cast<std::uint64_t>(i)))
                    keep(at + static_cast<std::uint64_t>(i), run_.get() + from, size);
            }
            done_.notify_all();
        }
    }

    Reader reader_;
    std::mutex mu_;
    std::condition_variable work_, done_;
    std::thread worker_;
    std::unique_ptr<std::uint8_t[]> data_, run_;
    Block blocks_[kBlocks];
    std::uint64_t clock_ = 0;
    std::uint64_t first_ = 0, needEnd_ = 0, aheadEnd_ = 0;
    bool stop_ = false;
};

}  // namespace kernel
