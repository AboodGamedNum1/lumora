# Package importer

`core/package/importer.h` turns an audited `.lumora` package held in memory into files on disk. It
is the filesystem-facing consumer of the package pipeline: `audit_zip` (core/package/zip_audit.h),
`to_entry_infos`, `validate_entries` (core/package/entry_policy.h), `plan_extraction` and
`cleanup_paths` (core/package/extract_plan.h), and `inflate_raw` (core/package/deflate.h). The
rules those modules enforce come from docs/security-model.md, "Archive defenses". The importer adds
no checks of its own and no new numeric limits: `ImportLimits` holds `ZipAuditLimits`, the entry
policy `Limits` and `ExtractLimits` by value.

`tools/importer` builds `lumora-import`, a thin CLI twin of `lumora-packer`:
`lumora-import <package> <target-dir>` prints the status, the verdict text and the removed-paths
count, and exits with a distinct code per status. It re-implements no check.

Not yet called from Android. The Android reader still loads packages from memory through
`read_zip_store` and `load_package`; wiring the importer into `lumora_jni.cpp` is a later step.

## Pipeline and guarantees

The call order is fixed: `audit_zip`, `to_entry_infos`, `validate_entries`, then `plan_extraction`
with the free bytes measured at the first existing ancestor of the target. Only after all four
pass does the importer create directories in plan order and then write entries in `file_order`.

- Every rejection (BadArchive, BadEntry from the policy, BadPlan, NoSpace, TargetNotEmpty) is
  decided before the first `create_directory` or file open. A rejected package leaves the
  filesystem exactly as it was.
- Stored entries (method 0) are copied verbatim, but only when the declared compressed and
  uncompressed sizes agree; a mismatch is BadEntry. Deflated entries (method 8) go through
  `inflate_raw` with the declared uncompressed size as the output cap; an inflate failure, an
  output size that differs from the declared size, or input left over after the final block is
  BadEntry. The declared size is not trusted in either direction.
- `cancelled()` is polled before each entry and before each 64 KiB write block inside one entry,
  so a cancel stops between blocks. Because `inflate_raw` is a one-shot API, peak memory is the
  largest entry's uncompressed size; that is a known limitation and streaming inflate is its own
  later scope.
- On cancel or a write-phase failure after creation began, the importer removes exactly what this
  call created, deepest first, and reports how many paths were actually removed in
  `removed_paths`. The removal order for the file phase comes from `cleanup_paths`; the importer
  additionally tracks the directories it created itself and never removes pre-existing content.
  A directory that already exists counts as success at creation time (the plan can list
  case-variant directories) and is never removed by cleanup.

## Target directory and free space

The target must be absent or an existing empty directory, matching the plan module's rule that
extraction goes into a new, empty target. An absent target is created (with any missing ancestors)
and removed again if the import does not finish. An existing directory with any content is
rejected with TargetNotEmpty before anything is touched. An existing non-directory at the target
path is WriteFailed. The free-space query runs on the first existing ancestor of the target;
NoSpace is the plan's InsufficientSpace verdict, free bytes below the total uncompressed size plus
`ExtractLimits::reserve_bytes`. The empty-target precondition is what makes foreign-file survival
structural rather than tested, so it must not be loosened on the assumption that the tests still
cover a looser rule.

## Status mapping

`ImportResult::verdict` always carries the exact upstream verdict name as text, or a fixed detail
tag where no upstream verdict exists.

| Status | Raised when | verdict text |
| --- | --- | --- |
| Ok | import finished | `Ok` |
| BadArchive | `audit_zip` rejected | `to_string(ZipVerdict)` |
| BadEntry | `validate_entries` rejected | `to_string(SetVerdict)`, plus `to_string(NameVerdict)` in parentheses when the SetVerdict is BadName |
| BadEntry | inflate failed mid-write | the `InflateStatus` name |
| BadEntry | declared sizes disagreed mid-write | `StoredSizeMismatch`, `SizeMismatch` or `CompressedSizeMismatch` |
| BadPlan | `plan_extraction` rejected | `to_string(ExtractVerdict)` |
| NoSpace | free space below total plus reserve | `InsufficientSpace` |
| WriteFailed | create, open or write failed; target not a directory; space query failed | `CreateDirectoryFailed`, `OpenFailed`, `WriteFailed`, `TargetNotDirectory` or `SpaceQueryFailed` |
| Cancelled | `cancelled()` returned true | `Cancelled` |
| TargetNotEmpty | target exists and is not an empty directory | `TargetNotEmpty` |

## CLI exit codes

One exit code per status, so scripts can branch without parsing the output:

| Exit code | Meaning |
| --- | --- |
| 0 | Ok |
| 1 | BadArchive |
| 2 | BadEntry |
| 3 | BadPlan |
| 4 | NoSpace |
| 5 | WriteFailed |
| 6 | Cancelled |
| 7 | TargetNotEmpty |
| 64 | usage error or unreadable package file |

The same table is printed in the `lumora-import` usage text.

## CRC verification is deferred, not skipped

The archive audit records each entry's declared CRC32 but does not verify it, and this importer
does not verify entry CRCs either: the only CRC32 implementation in the tree today is private to
core/scene/zip_store.cpp, and the frozen-header rule for this milestone means the importer cannot
reuse it. Corrupted content is still caught at load time, because `load_package` verifies every
file against the package's `checksums.txt` (SHA-256). The follow-up, after the zlib swap lands,
is to verify entry CRCs during import using zlib's own crc32.

## Evidence and extent

Evidence label: unit tests and a CLI smoke test on Linux CI; build and tests on Windows CI. No
emulator, device or hardware claims. The test suite (tests/importer/importer_tests.cpp, real
temporary directories, no mocking) covers: the happy path on samples/aurora.lumora with
`load_package` over the imported tree; a traversal name rejected with nothing created; an entry
failing the archive audit with an existing empty target left empty; a file-versus-directory
conflict rejected; NoSpace via a `reserve_bytes` far above the disk size; cancel between entries
with the partial tree and the created root removed; a corrupt deflate stream failing mid-write
with everything created removed; a non-empty target rejected with its content untouched; and one
CLI smoke test that runs the built `lumora-import` on the real sample package and checks the exit
code and printed status. Windows path handling (path quoting, per-configuration binary location
via the `$<TARGET_FILE:...>` definition, directory semantics) is verified by Windows CI only.
