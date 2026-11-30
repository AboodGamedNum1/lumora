// Texture-residency policy for the wallpaper engine. CPU metadata only: no GPU resources, I/O, clocks or threads.
// The renderer supplies stable u64 texture IDs and measured resident byte costs. The caller performs GPU destruction
// for the returned eviction IDs only after a successful operation. This module does not upload or destroy textures.
// Normal allocation and standard containers are allowed. Evidence: unit-test software evidence, not GPU evidence.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
namespace lumora::texcache {
constexpr std::size_t kMaxEntries = 4096;
enum class Status : std::uint8_t { Ok, BadSize, TooLarge, PinnedPressure, EntryLimit, NotFound, Pinned };
struct Entry {
  std::uint64_t id = 0;
  std::uint64_t bytes = 0;
  bool pinned = false;
};
struct Result {
  Status status = Status::Ok;
  std::vector<std::uint64_t> evicted;
};
// Oldest-to-newest order is explicit, not a timestamp or wrapping sequence counter. No method exposes mutable state.
// All u64 IDs are valid, including 0 and UINT64_MAX. Budget 0 is valid. Byte costs must be positive.
// Sum resident bytes must never overflow u64 and never exceed budget. Entries are unique by ID.
// The class is single-threaded. Callers synchronize it. Allocation exceptions may propagate; every mutating method
// must give the strong exception guarantee (allocation failure leaves the cache unchanged).
class Cache {
 public:
  explicit Cache(std::uint64_t budget = 64ull << 20) : budget_(budget) {}
  std::uint64_t budget() const { return budget_; }
  std::uint64_t resident_bytes() const { return resident_; }
  const std::vector<Entry>& entries() const { return entries_; } // LRU first, MRU last; invalidated by mutation

  // Admit a new unpinned entry or replace an existing cost, preserving its pinned flag. Successful admit makes
  // the target MRU, even when its cost did not change. Evict other unpinned entries LRU-first only until the new
  // total fits. Never evict the target. Pinned entries are skipped but keep their relative order.
  // Validation precedence: bytes == 0 -> BadSize; bytes > budget -> TooLarge; new ID at kMaxEntries -> EntryLimit
  // (even if byte eviction could free a slot); then insufficient reclaimable bytes -> PinnedPressure.
  // On any status other than Ok: state unchanged and evicted empty. Compute needed space without overflowing:
  // evaluate against budget minus target bytes, not resident + target bytes. All methods preserve exact u64 costs.
  // Example budget 10: admit(1,4), admit(2,4), touch(1), admit(3,5) evicts [2], order [1,3], resident 9.
  // Replacement example: order [(1,4),(2,4),(3,2)], budget 10; admit(1,7) evicts [2], order [(3,2),(1,7)].
  // If 2 is pinned in that example, admit(1,7) is PinnedPressure and changes nothing.
  Result admit(std::uint64_t id, std::uint64_t bytes);

  // New budget may be any u64. Evict unpinned entries LRU-first until resident <= new budget. PinnedPressure if
  // even evicting all unpinned entries would not suffice. Failure leaves budget, entries and resident unchanged.
  // Same budget is a no-op. Empty cache may shrink to 0. Successful evicted list is in actual LRU eviction order.
  Result set_budget(std::uint64_t budget);

  // Found -> Ok and moves entry to MRU; missing -> NotFound, no change. Pin state is unaffected.
  Status touch(std::uint64_t id);
  // Found -> Ok, sets pin state without changing order; repeated pin/unpin is Ok. Missing -> NotFound.
  Status set_pinned(std::uint64_t id, bool pinned);
  // Missing -> NotFound; pinned -> Pinned; otherwise removes exactly this entry, adjusts bytes and returns Ok.
  // No implicit touch and no eviction list: the caller explicitly requested this resource's removal.
  Status erase(std::uint64_t id);
  // Removes all entries, including pinned ones, resets resident to 0, retains budget. No GPU work is performed.
  void clear();
 private:
  std::uint64_t budget_;
  std::uint64_t resident_ = 0;
  std::vector<Entry> entries_;
};
} // namespace lumora::texcache
