#pragma once

#include <span>

namespace xlz_cli {

template <class ArgStr = char*>
struct Args : std::span<ArgStr> {
  constexpr Args(int argc, char* argv[]) noexcept : std::span<ArgStr>{argv, static_cast<std::size_t>(argc)} {}
  using std::span<ArgStr>::span;
};

}  // namespace xlz_cli
