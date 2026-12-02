// Package importer: turns an audited .lumora package held in memory into files on disk. This is the
// filesystem-facing consumer of the package pipeline (core/package/zip_audit.h, entry_policy.h,
// extract_plan.h, deflate.h): it audits the bytes, applies the entry policy, plans the extraction
// against the measured free space, then creates exactly what the plan lists, in the plan's order.
// Source of the rules: docs/security-model.md, "Archive defenses". Evidence label: unit tests and a
// CLI smoke test (tools/importer) on Linux CI, build and tests on Windows CI. Not yet called from
// Android.
//
// Guarantees:
//   - Every rejection (BadArchive, BadEntry, BadPlan, NoSpace, TargetNotEmpty) is decided before the
//     first create_directory or file open, so a rejected package leaves the filesystem untouched.
//   - Cancellation and write-phase failures after creation began remove exactly what this call
//     created, deepest first, and report how many paths were removed. Pre-existing content is never
//     removed.
//   - Peak memory is the largest entry's uncompressed size (whole-entry inflate, no streaming yet).
#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

#include "entry_policy.h"
#include "extract_plan.h"
#include "zip_audit.h"

namespace lumora::package {

// The three existing limit structs by value; no new numeric limits.
struct ImportLimits {
  ZipAuditLimits zip;
  Limits entries;
  ExtractLimits extract;
};

enum class ImportStatus {
  Ok,
  BadArchive,      // audit_zip rejected; verdict names the ZipVerdict
  BadEntry,        // validate_entries rejected (verdict names the SetVerdict, plus the NameVerdict
                   // when the SetVerdict is BadName), or an entry failed to inflate or to match its
                   // declared sizes (verdict names the InflateStatus or the mismatch)
  BadPlan,         // plan_extraction rejected; verdict names the ExtractVerdict
  NoSpace,         // plan_extraction found free_bytes below total + reserve; verdict InsufficientSpace
  WriteFailed,     // a create_directory, open or write failed after creation began, or the target
                   // exists but is not a directory, or the free-space query failed
  Cancelled,       // cancelled() returned true between entries or between write blocks of one entry
  TargetNotEmpty   // root exists as a directory that is not empty; nothing was touched
};

const char* to_string(ImportStatus s);

struct ImportResult {
  ImportStatus status = ImportStatus::BadArchive;
  std::string verdict;             // exact upstream verdict name (to_string of the failing stage's
                                   // enum) or a fixed detail tag; "Ok" on success
  std::uint64_t removed_paths = 0; // paths actually removed by cleanup; 0 unless creation began
};

// Imports the package bytes (data, size) under root. root must be absent (it is created, with any
// missing ancestors, and removed again if the import fails) or an existing empty directory. The
// free-space check uses the first existing ancestor of root. cancelled() is polled before each
// entry and before each 64 KiB write block inside one entry; a null cancelled() never cancels.
ImportResult import_package(const std::uint8_t* data, std::size_t size, const std::filesystem::path& root,
                            const ImportLimits& limits = {}, std::function<bool()> cancelled = {});

}  // namespace lumora::package
