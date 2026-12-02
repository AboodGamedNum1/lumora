#include "importer.h"

#include <fstream>
#include <system_error>
#include <vector>

#include "deflate.h"

namespace lumora::package {
namespace {

constexpr std::uint64_t kWriteBlock = 64ull << 10;  // 64 KiB; cancelled() is polled per block

bool is_cancelled(const std::function<bool()>& cancelled) { return cancelled && cancelled(); }

// Local names for the inflate outcomes; deflate.h is a frozen header with no to_string.
const char* inflate_status_name(InflateStatus s) {
  switch (s) {
    case InflateStatus::Ok: return "Ok";
    case InflateStatus::Truncated: return "Truncated";
    case InflateStatus::BadBlockType: return "BadBlockType";
    case InflateStatus::BadStoredLen: return "BadStoredLen";
    case InflateStatus::BadHuffman: return "BadHuffman";
    case InflateStatus::BadSymbol: return "BadSymbol";
    case InflateStatus::BadDistance: return "BadDistance";
    case InflateStatus::OutputLimit: return "OutputLimit";
  }
  return "Unknown";
}

ImportResult fail(ImportStatus s, std::string verdict) {
  ImportResult r;
  r.status = s;
  r.verdict = std::move(verdict);
  return r;
}

// Removes the given absolute paths in list order (already deepest first), tolerating paths that
// are gone, and returns how many were actually removed.
std::uint64_t remove_all(const std::vector<std::filesystem::path>& paths) {
  std::uint64_t removed = 0;
  for (const auto& p : paths) {
    std::error_code ec;
    if (std::filesystem::remove(p, ec) && !ec) ++removed;
  }
  return removed;
}

// What this call created, in removal order (deepest first), for the file-writing phase: the
// partial file if any, the completed files in reverse, every plan directory in reverse, then the
// root chain this call created, root first. The plan-directory part comes from cleanup_paths, the
// module that owns deletion order; the root chain is tracked here because the plan is relative to
// root and never lists it.
std::vector<std::filesystem::path> file_phase_cleanup(const ExtractPlan& plan,
                                                      const std::vector<EntryInfo>& entries,
                                                      std::size_t completed_files, bool partial_file_exists,
                                                      const std::filesystem::path& root,
                                                      const std::vector<std::filesystem::path>& created_root_chain) {
  std::vector<std::filesystem::path> out;
  for (const auto& rel : cleanup_paths(plan, entries, completed_files, partial_file_exists))
    out.push_back(root / rel);
  for (const auto& p : created_root_chain) out.push_back(p);  // root first, then its created parents
  return out;
}

}  // namespace

const char* to_string(ImportStatus s) {
  switch (s) {
    case ImportStatus::Ok: return "Ok";
    case ImportStatus::BadArchive: return "BadArchive";
    case ImportStatus::BadEntry: return "BadEntry";
    case ImportStatus::BadPlan: return "BadPlan";
    case ImportStatus::NoSpace: return "NoSpace";
    case ImportStatus::WriteFailed: return "WriteFailed";
    case ImportStatus::Cancelled: return "Cancelled";
    case ImportStatus::TargetNotEmpty: return "TargetNotEmpty";
  }
  return "Unknown";
}

ImportResult import_package(const std::uint8_t* data, std::size_t size, const std::filesystem::path& root,
                            const ImportLimits& limits, std::function<bool()> cancelled) {
  // Stage 1: rejections only. Nothing below this comment creates or opens anything until the
  // target check, the space check and the plan have all passed.
  const ZipAuditResult audit = audit_zip(data, size, limits.zip);
  if (audit.verdict != ZipVerdict::Ok) return fail(ImportStatus::BadArchive, to_string(audit.verdict));

  const std::vector<EntryInfo> entries = to_entry_infos(audit.entries);
  const SetResult set = validate_entries(entries, limits.entries);
  if (set.verdict != SetVerdict::Ok) {
    std::string v = to_string(set.verdict);
    if (set.verdict == SetVerdict::BadName) v += std::string(" (") + to_string(set.name_verdict) + ")";
    return fail(ImportStatus::BadEntry, std::move(v));
  }

  // Target: absent (created below) or an existing empty directory.
  std::error_code ec;
  const bool root_exists = std::filesystem::exists(root, ec);
  if (ec) return fail(ImportStatus::WriteFailed, "TargetQueryFailed");
  if (root_exists) {
    if (!std::filesystem::is_directory(root, ec) || ec)
      return fail(ImportStatus::WriteFailed, "TargetNotDirectory");
    if (std::filesystem::directory_iterator(root, ec) != std::filesystem::directory_iterator())
      return fail(ImportStatus::TargetNotEmpty, "TargetNotEmpty");
    if (ec) return fail(ImportStatus::WriteFailed, "TargetQueryFailed");
  }

  // Free space measured at the first existing ancestor of root.
  std::filesystem::path probe = root;
  while (!std::filesystem::exists(probe, ec)) {
    if (ec) return fail(ImportStatus::WriteFailed, "SpaceQueryFailed");
    const std::filesystem::path parent = probe.parent_path();
    if (parent == probe) return fail(ImportStatus::WriteFailed, "SpaceQueryFailed");
    probe = parent;
  }
  const std::filesystem::space_info space = std::filesystem::space(probe, ec);
  if (ec) return fail(ImportStatus::WriteFailed, "SpaceQueryFailed");

  const ExtractPlan plan = plan_extraction(entries, space.available, limits.extract);
  if (plan.verdict != ExtractVerdict::Ok) {
    if (plan.verdict == ExtractVerdict::InsufficientSpace)
      return fail(ImportStatus::NoSpace, to_string(plan.verdict));
    return fail(ImportStatus::BadPlan, to_string(plan.verdict));
  }

  // Stage 2: creation. Everything created by this call is tracked; cleanup removes only that,
  // deepest first. A path that already exists as a directory counts as created-by-someone-else and
  // is never removed here (extract_plan.h documents case-variant directories in one plan).
  std::vector<std::filesystem::path> created_root_chain;  // root first, then created ancestors
  if (!root_exists) {
    std::vector<std::filesystem::path> missing;  // root first, walking up
    for (std::filesystem::path p = root; !std::filesystem::exists(p, ec); p = p.parent_path()) {
      if (ec) return fail(ImportStatus::WriteFailed, "CreateDirectoryFailed");
      missing.push_back(p);
    }
    std::filesystem::create_directories(root, ec);
    if (ec) return fail(ImportStatus::WriteFailed, "CreateDirectoryFailed");
    created_root_chain = std::move(missing);
  }

  std::vector<std::filesystem::path> created_dirs;  // plan order (parents before children)
  for (const auto& dir : plan.directories) {
    const std::filesystem::path target = root / dir;
    std::error_code dec;
    const bool made = std::filesystem::create_directory(target, dec);
    if (dec) {
      std::error_code iec;
      if (std::filesystem::is_directory(target, iec) && !iec) continue;  // already there: not ours
      ImportResult r = fail(ImportStatus::WriteFailed, "CreateDirectoryFailed");
      std::vector<std::filesystem::path> cleanup(created_dirs.rbegin(), created_dirs.rend());
      cleanup.insert(cleanup.end(), created_root_chain.begin(), created_root_chain.end());
      r.removed_paths = remove_all(cleanup);
      return r;
    }
    if (made) created_dirs.push_back(target);  // false without error: existed as a directory already
  }

  const auto cleanup_file_phase = [&](std::size_t completed, bool partial) {
    return remove_all(
        file_phase_cleanup(plan, entries, completed, partial, root, created_root_chain));
  };

  // Stage 3: write each entry in file_order (the plan's creation order).
  for (std::size_t done = 0; done < plan.file_order.size(); ++done) {
    if (is_cancelled(cancelled)) {
      ImportResult r = fail(ImportStatus::Cancelled, "Cancelled");
      r.removed_paths = cleanup_file_phase(done, false);
      return r;
    }
    const ZipEntry& ze = audit.entries[plan.file_order[done]];
    const std::uint8_t* src = data + ze.data_offset;

    const std::uint8_t* out_data = src;
    std::uint64_t out_size = ze.compressed_bytes;
    std::vector<std::uint8_t> inflated;
    if (ze.method == 0) {
      // Stored: copied verbatim, but only when the declared sizes agree (zip_audit enforces this;
      // the check is repeated here rather than trusting it).
      // Defensive only: the audit forces stored sizes equal, so no test reaches this; not dead code.
      if (ze.compressed_bytes != ze.uncompressed_bytes) {
        ImportResult r = fail(ImportStatus::BadEntry, "StoredSizeMismatch");
        r.removed_paths = cleanup_file_phase(done, false);
        return r;
      }
    } else {
      InflateResult ir = inflate_raw(src, ze.compressed_bytes, ze.uncompressed_bytes);
      if (ir.status != InflateStatus::Ok) {
        ImportResult r = fail(ImportStatus::BadEntry, inflate_status_name(ir.status));
        r.removed_paths = cleanup_file_phase(done, false);
        return r;
      }
      if (ir.data.size() != ze.uncompressed_bytes) {
        ImportResult r = fail(ImportStatus::BadEntry, "SizeMismatch");
        r.removed_paths = cleanup_file_phase(done, false);
        return r;
      }
      if (ir.consumed != ze.compressed_bytes) {
        ImportResult r = fail(ImportStatus::BadEntry, "CompressedSizeMismatch");
        r.removed_paths = cleanup_file_phase(done, false);
        return r;
      }
      inflated = std::move(ir.data);
      out_data = inflated.data();
      out_size = inflated.size();
    }

    const std::filesystem::path target = root / ze.name;
    bool partial = false;
    {
      std::ofstream out(target, std::ios::binary | std::ios::trunc);
      if (!out) {
        std::error_code xec;
        partial = std::filesystem::exists(target, xec);
        ImportResult r = fail(ImportStatus::WriteFailed, "OpenFailed");
        r.removed_paths = cleanup_file_phase(done, partial);
        return r;
      }
      partial = true;
      bool failed = false, stopped = false;
      for (std::uint64_t off = 0; off < out_size; off += kWriteBlock) {
        if (is_cancelled(cancelled)) {
          stopped = true;
          break;
        }
        const std::uint64_t n = (out_size - off < kWriteBlock) ? (out_size - off) : kWriteBlock;
        out.write(reinterpret_cast<const char*>(out_data + off), static_cast<std::streamsize>(n));
        if (!out) {
          failed = true;
          break;
        }
      }
      out.close();
      if (stopped) {
        ImportResult r = fail(ImportStatus::Cancelled, "Cancelled");
        r.removed_paths = cleanup_file_phase(done, partial);
        return r;
      }
      if (failed || !out) {
        ImportResult r = fail(ImportStatus::WriteFailed, "WriteFailed");
        r.removed_paths = cleanup_file_phase(done, partial);
        return r;
      }
    }
  }

  ImportResult r;
  r.status = ImportStatus::Ok;
  r.verdict = "Ok";
  return r;
}

}  // namespace lumora::package
