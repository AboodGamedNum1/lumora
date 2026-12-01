// Texture-residency policy implementation. Binding contract: texcache.h.
// CPU metadata only: no GPU resources, I/O, clocks or threads. All arithmetic is exact u64.
// Structure: entries_ is kept oldest-to-newest; every lookup is a linear scan (n <= 4096).
// Strong exception guarantee: failing validations allocate nothing; every mutating method
// builds its full result before committing, so any allocation failure leaves *this unchanged.
#include "texcache.h"
#include <algorithm>

namespace lumora::texcache {

Result Cache::admit(std::uint64_t id, std::uint64_t bytes) {
  if (bytes == 0) return {Status::BadSize, {}};
  if (bytes > budget_) return {Status::TooLarge, {}};
  std::size_t target = entries_.size();
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].id == id) { target = i; break; }
  }
  const bool is_new = target == entries_.size();
  if (is_new && entries_.size() >= kMaxEntries) return {Status::EntryLimit, {}};
  // Overflow-safe headroom: bytes <= budget_, so this never wraps.
  const std::uint64_t headroom = budget_ - bytes;
  // Bytes that would stay resident without any eviction, excluding the target's old cost.
  const std::uint64_t live0 = is_new ? resident_ : resident_ - entries_[target].bytes;
  // Pass 1 (no allocation): count the minimal LRU-first evictions, skipping pinned and the
  // target. If evicting every reclaimable entry cannot fit, fail without touching anything.
  std::uint64_t remaining = live0;
  std::size_t n_evict = 0;
  for (std::size_t i = 0; i < entries_.size() && remaining > headroom; ++i) {
    if (i == target || entries_[i].pinned) continue;
    remaining -= entries_[i].bytes;
    ++n_evict;
  }
  if (remaining > headroom) return {Status::PinnedPressure, {}};
  // Pass 2: build the result. All allocation happens here, before any commit.
  std::vector<std::uint64_t> evicted;
  std::vector<std::size_t> evicted_idx;
  evicted.reserve(n_evict);
  evicted_idx.reserve(n_evict);
  if (n_evict > 0) {
    for (std::size_t i = 0; i < entries_.size() && evicted.size() < n_evict; ++i) {
      if (i == target || entries_[i].pinned) continue;
      evicted.push_back(entries_[i].id);
      evicted_idx.push_back(i);
    }
  }
  std::vector<Entry> next;
  next.reserve(entries_.size() - n_evict + (is_new ? 1 : 0));
  std::size_t skip = 0;
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (i == target) continue;
    if (skip < evicted_idx.size() && evicted_idx[skip] == i) { ++skip; continue; }
    next.push_back(entries_[i]);
  }
  Entry e;
  e.id = id;
  e.bytes = bytes;
  e.pinned = is_new ? false : entries_[target].pinned;
  next.push_back(e);
  // Commit.
  entries_ = std::move(next);
  resident_ = remaining + bytes;
  return {Status::Ok, std::move(evicted)};
}

Result Cache::set_budget(std::uint64_t budget) {
  if (budget == budget_) return {Status::Ok, {}};
  // Pass 1 (no allocation): count the minimal LRU-first evictions, skipping pinned.
  std::uint64_t remaining = resident_;
  std::size_t n_evict = 0;
  for (std::size_t i = 0; i < entries_.size() && remaining > budget; ++i) {
    if (entries_[i].pinned) continue;
    remaining -= entries_[i].bytes;
    ++n_evict;
  }
  if (remaining > budget) return {Status::PinnedPressure, {}};
  if (n_evict == 0) {  // Includes budget increases: no rebuild needed.
    budget_ = budget;
    return {Status::Ok, {}};
  }
  // Pass 2: build the result. All allocation happens here, before any commit.
  std::vector<std::uint64_t> evicted;
  std::vector<std::size_t> evicted_idx;
  evicted.reserve(n_evict);
  evicted_idx.reserve(n_evict);
  for (std::size_t i = 0; i < entries_.size() && evicted.size() < n_evict; ++i) {
    if (entries_[i].pinned) continue;
    evicted.push_back(entries_[i].id);
    evicted_idx.push_back(i);
  }
  std::vector<Entry> next;
  next.reserve(entries_.size() - n_evict);
  std::size_t skip = 0;
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (skip < evicted_idx.size() && evicted_idx[skip] == i) { ++skip; continue; }
    next.push_back(entries_[i]);
  }
  entries_ = std::move(next);
  resident_ = remaining;
  budget_ = budget;
  return {Status::Ok, std::move(evicted)};
}

Status Cache::touch(std::uint64_t id) {
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].id == id) {
      if (i + 1 < entries_.size()) {
        // Allocation-free move to MRU: rotate the entry to the back.
        std::rotate(entries_.begin() + static_cast<std::ptrdiff_t>(i),
                    entries_.begin() + static_cast<std::ptrdiff_t>(i) + 1, entries_.end());
      }
      return Status::Ok;
    }
  }
  return Status::NotFound;
}

Status Cache::set_pinned(std::uint64_t id, bool pinned) {
  for (Entry& e : entries_) {
    if (e.id == id) {
      e.pinned = pinned;
      return Status::Ok;
    }
  }
  return Status::NotFound;
}

Status Cache::erase(std::uint64_t id) {
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    if (entries_[i].id == id) {
      if (entries_[i].pinned) return Status::Pinned;
      resident_ -= entries_[i].bytes;
      entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
      return Status::Ok;
    }
  }
  return Status::NotFound;
}

void Cache::clear() {
  entries_.clear();
  resident_ = 0;
}

} // namespace lumora::texcache
