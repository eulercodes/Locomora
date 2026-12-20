// SPDX-License-Identifier: Apache-2.0
//
// locomora: headless command-line front end of the Locomora engine.
// Milestone 0.1 only offers inspection commands; `run` arrives with the
// kinematic backend in 0.2.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

#include "locomora/backend.hpp"
#include "locomora/rng.hpp"
#include "locomora/version.hpp"

namespace {

void print_usage(std::ostream& out) {
  out << "Usage: locomora <command> [options]\n"
         "\n"
         "Commands:\n"
         "  info                      Print version and build information\n"
         "  backends                  List registered motion backends\n"
         "  rng --seed N [--stream S] [--count K]\n"
         "                            Print the first K raw values of the seeded random\n"
         "                            stream (to verify reproducibility across machines)\n"
         "  help, --help, -h          Show this help\n"
         "  --version                 Print the version\n";
}

bool parse_u64(std::string_view text, std::uint64_t& out) {
  if (text.empty() || text.front() == '-') {
    return false;
  }
  const std::string copy(text);
  char* end = nullptr;
  const unsigned long long value = std::strtoull(copy.c_str(), &end, 10);
  if (end == copy.c_str() || *end != '\0') {
    return false;
  }
  out = static_cast<std::uint64_t>(value);
  return true;
}

int cmd_info() {
  std::cout << "Locomora " << locomora::kVersion << "\n";
#if defined(__clang__)
  std::cout << "compiler: clang " << __clang_version__ << "\n";
#elif defined(__GNUC__)
  std::cout << "compiler: gcc " << __VERSION__ << "\n";
#elif defined(_MSC_VER)
  std::cout << "compiler: msvc " << _MSC_VER << "\n";
#endif
  std::cout << "C++ standard: " << __cplusplus << "\n";
  return 0;
}

int cmd_backends() {
  const auto ids = locomora::BackendRegistry::instance().ids();
  if (ids.empty()) {
    std::cout << "No motion backends are registered in this build.\n"
                 "The kinematic backend is planned for milestone 0.2.\n";
    return 0;
  }
  for (const auto& id : ids) {
    const auto backend = locomora::BackendRegistry::instance().create(id);
    if (backend) {
      const auto info = backend->info();
      std::cout << info.id << "\t" << (info.physics_based ? "physics" : "kinematic") << "\t"
                << info.display_name << "\n";
    }
  }
  return 0;
}

int cmd_rng(int argc, char** argv) {
  std::uint64_t seed = 0;
  std::uint64_t stream = 0;
  std::uint64_t count = 8;
  bool have_seed = false;

  for (int i = 2; i < argc; ++i) {
    const std::string_view arg = argv[i];
    const bool has_value = (i + 1 < argc);
    if (arg == "--seed" && has_value) {
      have_seed = parse_u64(argv[++i], seed);
      if (!have_seed) {
        std::cerr << "locomora: invalid --seed value\n";
        return 2;
      }
    } else if (arg == "--stream" && has_value) {
      if (!parse_u64(argv[++i], stream)) {
        std::cerr << "locomora: invalid --stream value\n";
        return 2;
      }
    } else if (arg == "--count" && has_value) {
      if (!parse_u64(argv[++i], count) || count > 1000000U) {
        std::cerr << "locomora: invalid --count value (0..1000000)\n";
        return 2;
      }
    } else {
      std::cerr << "locomora: unknown or incomplete option '" << arg << "'\n";
      return 2;
    }
  }
  if (!have_seed) {
    std::cerr << "locomora: rng needs --seed N\n";
    return 2;
  }

  locomora::Rng rng(seed, stream);
  for (std::uint64_t i = 0; i < count; ++i) {
    std::printf("0x%08x\n", static_cast<unsigned>(rng.next_u32()));
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    print_usage(std::cerr);
    return 2;
  }
  const std::string_view command = argv[1];
  if (command == "help" || command == "--help" || command == "-h") {
    print_usage(std::cout);
    return 0;
  }
  if (command == "--version") {
    std::cout << locomora::kVersion << "\n";
    return 0;
  }
  if (command == "info") {
    return cmd_info();
  }
  if (command == "backends") {
    return cmd_backends();
  }
  if (command == "rng") {
    return cmd_rng(argc, argv);
  }
  std::cerr << "locomora: unknown command '" << command << "'\n\n";
  print_usage(std::cerr);
  return 2;
}
