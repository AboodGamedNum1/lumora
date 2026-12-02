// lumora-import: extract an audited .lumora package to a target directory.
// Usage: lumora-import <package> <target-dir>
// Exit codes (one per ImportStatus):
//   0 Ok, 1 BadArchive, 2 BadEntry, 3 BadPlan, 4 NoSpace, 5 WriteFailed, 6 Cancelled,
//   7 TargetNotEmpty, 64 usage error or unreadable package file.
// This tool re-implements no check; it reads the package and calls lumora::package::import_package.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "importer.h"

namespace {

int exit_code(lumora::package::ImportStatus s) {
  using lumora::package::ImportStatus;
  switch (s) {
    case ImportStatus::Ok: return 0;
    case ImportStatus::BadArchive: return 1;
    case ImportStatus::BadEntry: return 2;
    case ImportStatus::BadPlan: return 3;
    case ImportStatus::NoSpace: return 4;
    case ImportStatus::WriteFailed: return 5;
    case ImportStatus::Cancelled: return 6;
    case ImportStatus::TargetNotEmpty: return 7;
  }
  return 64;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 3) {
    std::fprintf(stderr,
                 "usage: lumora-import <package> <target-dir>\n"
                 "exit codes: 0 Ok, 1 BadArchive, 2 BadEntry, 3 BadPlan, 4 NoSpace, 5 WriteFailed,\n"
                 "            6 Cancelled, 7 TargetNotEmpty, 64 usage error or unreadable package\n");
    return 64;
  }

  std::ifstream in(argv[1], std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "cannot read %s\n", argv[1]);
    return 64;
  }
  const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                        std::istreambuf_iterator<char>());
  if (!in.good() && !in.eof()) {
    std::fprintf(stderr, "cannot read %s\n", argv[1]);
    return 64;
  }

  const auto r = lumora::package::import_package(bytes.data(), bytes.size(), argv[2]);
  std::printf("status: %s\nverdict: %s\nremoved_paths: %llu\n", lumora::package::to_string(r.status),
              r.verdict.c_str(), static_cast<unsigned long long>(r.removed_paths));
  return exit_code(r.status);
}
