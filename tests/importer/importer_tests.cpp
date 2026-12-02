// Tests for the package importer (core/package/importer.h). Real temporary directories, no
// mocking: every case runs the full pipeline from package bytes to files on disk. Rejections must
// leave the filesystem exactly as it was; cancel and write-phase failures must remove exactly what
// the call created, never pre-existing content.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "importer.h"
#include "zip_store.h"

namespace {

using lumora::package::ImportLimits;
using lumora::package::ImportStatus;
using lumora::package::import_package;

std::filesystem::path fresh_temp_dir() {
  static int counter = 0;
  return std::filesystem::temp_directory_path() / ("lumora-importer-test-" + std::to_string(++counter));
}

struct TempDir {
  std::filesystem::path p;
  TempDir() {
    p = fresh_temp_dir();
    std::filesystem::create_directories(p);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(p, ec);
  }
};

std::vector<std::uint8_t> read_file(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
}

void write_file(const std::filesystem::path& p, const std::vector<std::uint8_t>& bytes) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::size_t count_children(const std::filesystem::path& dir) {
  std::size_t n = 0;
  for (const auto& e : std::filesystem::directory_iterator(dir)) {
    (void)e;
    ++n;
  }
  return n;
}

lumora::scene::FileMap walk_tree(const std::filesystem::path& dir) {
  lumora::scene::FileMap files;
  for (const auto& e : std::filesystem::recursive_directory_iterator(dir)) {
    if (!e.is_regular_file()) continue;
    files[e.path().lexically_relative(dir).generic_string()] = read_file(e.path());
  }
  return files;
}

// Period-1000 content: compressible enough for method 8, but within the writer's ratio guard
// (zip_store.cpp only deflates when the ratio stays below about 200).
std::vector<std::uint8_t> patterned(std::size_t n) {
  std::vector<std::uint8_t> seed(1000);
  for (std::size_t i = 0; i < seed.size(); ++i) seed[i] = static_cast<std::uint8_t>((i * 37) % 251);
  std::vector<std::uint8_t> v(n);
  for (std::size_t i = 0; i < n; ++i) v[i] = seed[i % seed.size()];
  return v;
}

void put_u16le(std::vector<std::uint8_t>& z, std::size_t off, std::uint16_t v) {
  z[off] = static_cast<std::uint8_t>(v & 0xFF);
  z[off + 1] = static_cast<std::uint8_t>(v >> 8);
}

// Sets the compression method of a single-entry archive to 99 in the local and the central header.
void patch_method_99(std::vector<std::uint8_t>& z) {
  REQUIRE(z.size() > 4);
  REQUIRE(z[0] == 'P');
  put_u16le(z, 8, 99);
  for (std::size_t i = 4; i + 12 < z.size(); ++i) {
    if (z[i] == 'P' && z[i + 1] == 'K' && z[i + 2] == 1 && z[i + 3] == 2) {
      put_u16le(z, i + 10, 99);
      return;
    }
  }
  FAIL("central directory not found");
}

void put_u32le(std::vector<std::uint8_t>& z, std::size_t off, std::uint32_t v) {
  z[off] = static_cast<std::uint8_t>(v & 0xFF);
  z[off + 1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
  z[off + 2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
  z[off + 3] = static_cast<std::uint8_t>(v >> 24);
}

// Sets the declared uncompressed size of a single-entry archive in the local and central headers.
void patch_uncompressed_size(std::vector<std::uint8_t>& z, std::uint32_t v) {
  REQUIRE(z.size() > 30);
  REQUIRE(z[0] == 'P');
  put_u32le(z, 22, v);
  for (std::size_t i = 4; i + 28 < z.size(); ++i) {
    if (z[i] == 'P' && z[i + 1] == 'K' && z[i + 2] == 1 && z[i + 3] == 2) {
      put_u32le(z, i + 24, v);
      return;
    }
  }
  FAIL("central directory not found");
}

std::uint32_t get_u32le(const std::vector<std::uint8_t>& z, std::size_t off) {
  return static_cast<std::uint32_t>(z[off]) | (static_cast<std::uint32_t>(z[off + 1]) << 8) |
         (static_cast<std::uint32_t>(z[off + 2]) << 16) |
         (static_cast<std::uint32_t>(z[off + 3]) << 24);
}

// Inserts n bytes immediately after the single entry's deflate stream (before the central
// directory), raises the declared compressed size by n in both headers, and fixes the central
// directory offset in the end record. The stream itself is untouched: inflate finishes at the
// final block with the n inserted bytes never read.
void insert_trailing_after_stream(std::vector<std::uint8_t>& z, std::size_t data_end,
                                  std::uint32_t n) {
  REQUIRE(z.size() > 30);
  REQUIRE(z[0] == 'P');
  const std::uint32_t compressed = get_u32le(z, 18);
  z.insert(z.begin() + static_cast<std::ptrdiff_t>(data_end), n, 0xAB);
  put_u32le(z, 18, compressed + n);
  for (std::size_t i = 4; i + 24 < z.size(); ++i) {
    if (z[i] == 'P' && z[i + 1] == 'K' && z[i + 2] == 1 && z[i + 3] == 2) {
      put_u32le(z, i + 20, compressed + n);
      const std::size_t e = z.size() - 22;
      REQUIRE(z[e] == 'P');
      REQUIRE(z[e + 1] == 'K');
      REQUIRE(z[e + 2] == 5);
      REQUIRE(z[e + 3] == 6);
      put_u32le(z, e + 16, get_u32le(z, e + 16) + n);
      return;
    }
  }
  FAIL("central directory not found");
}

#ifdef _WIN32
// Quotes one argument the way CommandLineToArgvW reads it back (CreateProcess takes one line).
std::wstring quote_arg(const std::wstring& a) {
  if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
  std::wstring r = L"\"";
  std::size_t bs = 0;
  for (const wchar_t c : a) {
    if (c == L'\\') {
      ++bs;
      continue;
    }
    if (c == L'"') {
      r.append(bs * 2 + 1, L'\\');
      r += L'"';
    } else {
      r.append(bs, L'\\');
      r += c;
    }
    bs = 0;
  }
  r.append(bs * 2, L'\\');
  r += L'"';
  return r;
}
#endif

struct ProcessResult {
  int exit_code = -1;
  std::string out;
};

// Runs a program with an argument vector, never through a shell: the OS locates the executable
// (lpApplicationName / the execv path), only the arguments are quoted, and the child's stdout and
// stderr land in a file the caller owns, read back after exit. exit_code stays -1 when the
// process could not be started.
ProcessResult run_process(const std::filesystem::path& prog,
                          const std::vector<std::filesystem::path>& args,
                          const std::filesystem::path& out_file) {
  ProcessResult res;
#ifdef _WIN32
  // argv[0] is a placeholder token: lpApplicationName carries the executable, but the tool still
  // parses argv[1] and argv[2], so the line must lead with something for argv[0].
  std::wstring line = quote_arg(prog.wstring());
  for (const auto& a : args) {
    line += L' ';
    line += quote_arg(a.wstring());
  }
  SECURITY_ATTRIBUTES sa{};
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;
  const HANDLE out = CreateFileW(out_file.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (out == INVALID_HANDLE_VALUE) return res;
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
  si.hStdOutput = out;
  si.hStdError = out;
  PROCESS_INFORMATION pi{};
  std::vector<wchar_t> buf(line.begin(), line.end());
  buf.push_back(L'\0');
  if (!CreateProcessW(prog.wstring().c_str(), buf.data(), nullptr, nullptr, TRUE, 0, nullptr,
                      nullptr, &si, &pi)) {
    CloseHandle(out);
    return res;
  }
  CloseHandle(out);
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  res.exit_code = static_cast<int>(code);
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
#else
  const pid_t pid = fork();
  if (pid < 0) return res;
  if (pid == 0) {
    const int fd = open(out_file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
      dup2(fd, STDOUT_FILENO);
      dup2(fd, STDERR_FILENO);
    }
    std::vector<std::string> store;
    store.push_back(prog.string());
    for (const auto& a : args) store.push_back(a.string());
    std::vector<char*> argv;
    for (auto& s : store) argv.push_back(s.data());
    argv.push_back(nullptr);
    execv(argv[0], argv.data());
    _exit(127);
  }
  int status = 0;
  waitpid(pid, &status, 0);
  if (WIFEXITED(status)) res.exit_code = WEXITSTATUS(status);
#endif
  const auto bytes = read_file(out_file);
  res.out.assign(bytes.begin(), bytes.end());
  return res;
}

}  // namespace

TEST_CASE("happy path imports a real sample package and the imported tree loads") {
  TempDir tmp;
  const auto bytes = read_file(std::filesystem::path(LUMORA_SAMPLES_DIR) / "aurora.lumora");
  REQUIRE_FALSE(bytes.empty());
  const auto root = tmp.p / "out";
  const auto r = import_package(bytes.data(), bytes.size(), root);
  CHECK(r.status == ImportStatus::Ok);
  CHECK(r.removed_paths == 0);

  const lumora::scene::FileMap files = walk_tree(root);
  CHECK(files.count("manifest.json") == 1);
  CHECK(files.count("checksums.txt") == 1);
  const auto zr = lumora::scene::read_zip_store(bytes.data(), bytes.size());
  REQUIRE(zr.ok);
  CHECK(files.at("manifest.json") == zr.files.at("manifest.json"));
  const auto lr = lumora::scene::load_package(files);
  CHECK(lr.ok());
}

TEST_CASE("traversal entry name is rejected before anything is created") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["../evil.txt"] = {'x'};
  m["ok.txt"] = {'y'};
  const auto z = lumora::scene::write_zip(m);
  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadEntry);
  CHECK(r.verdict.find("BadName") != std::string::npos);
  CHECK(r.verdict.find("Traversal") != std::string::npos);
  CHECK(r.removed_paths == 0);
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("entry failing the archive audit leaves an existing empty target empty") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["x.txt"] = {'x', 'y', 'z'};
  auto z = lumora::scene::write_zip(m);
  patch_method_99(z);
  const auto root = tmp.p / "out";
  std::filesystem::create_directory(root);
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadArchive);
  CHECK(r.verdict == "UnsupportedMethod");
  CHECK(r.removed_paths == 0);
  REQUIRE(std::filesystem::exists(root));
  CHECK(count_children(root) == 0);
}

TEST_CASE("file versus directory conflict is rejected before anything is created") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["a"] = {'x'};
  m["a/b"] = {'y'};
  const auto z = lumora::scene::write_zip(m);
  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadPlan);
  CHECK(r.verdict == "FileDirectoryConflict");
  CHECK(r.removed_paths == 0);
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("reserve_bytes above the free space reports NoSpace before creation") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["a.txt"] = {'x'};
  const auto z = lumora::scene::write_zip(m);
  ImportLimits limits;
  limits.extract.reserve_bytes = 1ull << 40;  // 1 TiB, far above the free space here
  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root, limits);
  CHECK(r.status == ImportStatus::NoSpace);
  CHECK(r.verdict == "InsufficientSpace");
  CHECK(r.removed_paths == 0);
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("cancel between entries removes the partial tree") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["a.bin"] = patterned(100 * 1024);
  m["b.bin"] = {'y'};
  const auto z = lumora::scene::write_zip(m);
  const auto root = tmp.p / "out";
  int polls = 0;
  const auto r = import_package(z.data(), z.size(), root, {},
                                [&] { return ++polls > 3; });
  CHECK(r.status == ImportStatus::Cancelled);
  CHECK(r.verdict == "Cancelled");
  CHECK(r.removed_paths == 2);  // the one completed file and the root this call created
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("corrupt deflate data mid-write cleans up everything created") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["sub/a.txt"] = {'x', 'y'};
  m["sub/big.bin"] = patterned(100 * 1024);
  auto z = lumora::scene::write_zip(m);

  // Corrupt the first byte of big.bin's deflate stream: BFINAL 1 with block type 3 is reserved,
  // so inflate fails with BadBlockType on every platform.
  const auto audit = lumora::package::audit_zip(z.data(), z.size());
  REQUIRE(audit.verdict == lumora::package::ZipVerdict::Ok);
  bool patched = false;
  for (const auto& e : audit.entries) {
    if (e.name == "sub/big.bin") {
      REQUIRE(e.method == 8);
      z[static_cast<std::size_t>(e.data_offset)] = 0xFF;
      patched = true;
    }
  }
  REQUIRE(patched);

  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadEntry);
  CHECK(r.verdict == "BadBlockType");
  // The created set is exactly {root/sub/a.txt, root/sub, root}: each one is gone, and the
  // removal count matches that set, including the root the importer itself created.
  CHECK(r.removed_paths == 3);
  CHECK_FALSE(std::filesystem::exists(root / "sub" / "a.txt"));
  CHECK_FALSE(std::filesystem::exists(root / "sub"));
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("non-empty target is rejected and its content survives") {
  TempDir tmp;
  const auto root = tmp.p / "out";
  std::filesystem::create_directory(root);
  write_file(root / "foreign.txt", {'f'});
  lumora::scene::FileMap m;
  m["a.txt"] = {'x'};
  const auto z = lumora::scene::write_zip(m);
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::TargetNotEmpty);
  CHECK(r.removed_paths == 0);
  REQUIRE(std::filesystem::exists(root / "foreign.txt"));
  CHECK(read_file(root / "foreign.txt") == std::vector<std::uint8_t>{'f'});
}

TEST_CASE("deflate output shorter than the declared size is a SizeMismatch") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["short.bin"] = patterned(100 * 1024);
  auto z = lumora::scene::write_zip(m);

  const auto audit = lumora::package::audit_zip(z.data(), z.size());
  REQUIRE(audit.verdict == lumora::package::ZipVerdict::Ok);
  REQUIRE(audit.entries.size() == 1);
  REQUIRE(audit.entries[0].method == 8);
  // Declare an uncompressed size 16 bytes larger than the stream really holds: inflate succeeds
  // but returns fewer bytes than declared. The other direction (declared smaller than the stream
  // produces) caps inflate at the declared size and is the OutputLimit case below.
  patch_uncompressed_size(z, static_cast<std::uint32_t>(audit.entries[0].uncompressed_bytes + 16));

  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadEntry);
  CHECK(r.verdict == "SizeMismatch");
  CHECK(r.removed_paths == 1);  // the root this call created; the entry was never written
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("deflate stream with trailing bytes is a CompressedSizeMismatch") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["trailing.bin"] = patterned(100 * 1024);
  auto z = lumora::scene::write_zip(m);

  const auto audit = lumora::package::audit_zip(z.data(), z.size());
  REQUIRE(audit.verdict == lumora::package::ZipVerdict::Ok);
  REQUIRE(audit.entries.size() == 1);
  REQUIRE(audit.entries[0].method == 8);
  // Pad the entry's data region with 8 bytes past the end of the deflate stream: inflate finishes
  // at the final block with 8 of the declared bytes never read, so consumed != compressed_bytes.
  // (Only patching the size fields does not work: the audit flags the padded range as an Overlap.)
  const std::size_t data_end = static_cast<std::size_t>(
      audit.entries[0].data_offset + audit.entries[0].compressed_bytes);
  insert_trailing_after_stream(z, data_end, 8);

  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadEntry);
  CHECK(r.verdict == "CompressedSizeMismatch");
  CHECK(r.removed_paths == 1);  // the root this call created; the entry was never written
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("deflate output longer than the declared size is an OutputLimit") {
  TempDir tmp;
  lumora::scene::FileMap m;
  m["long.bin"] = patterned(100 * 1024);
  auto z = lumora::scene::write_zip(m);

  const auto audit = lumora::package::audit_zip(z.data(), z.size());
  REQUIRE(audit.verdict == lumora::package::ZipVerdict::Ok);
  REQUIRE(audit.entries.size() == 1);
  REQUIRE(audit.entries[0].method == 8);
  // Declare an uncompressed size 16 bytes smaller than the stream really holds: inflate caps at
  // the declared size and stops with OutputLimit, which the importer maps to BadEntry.
  patch_uncompressed_size(z, static_cast<std::uint32_t>(audit.entries[0].uncompressed_bytes - 16));

  const auto root = tmp.p / "out";
  const auto r = import_package(z.data(), z.size(), root);
  CHECK(r.status == ImportStatus::BadEntry);
  CHECK(r.verdict == "OutputLimit");
  CHECK(r.removed_paths == 1);  // the root this call created; the entry was never written
  CHECK_FALSE(std::filesystem::exists(root));
}

TEST_CASE("CLI smoke: lumora-import extracts a real sample package") {
  TempDir tmp;
  const auto target = tmp.p / "out";
  const auto r = run_process(std::filesystem::path(LUMORA_IMPORT_CLI_PATH),
                             {std::filesystem::path(LUMORA_SAMPLES_DIR) / "aurora.lumora", target},
                             tmp.p / "log.txt");
  CHECK(r.exit_code == 0);
  CHECK(r.out.find("status: Ok") != std::string::npos);
  CHECK(std::filesystem::exists(target / "manifest.json"));
}
