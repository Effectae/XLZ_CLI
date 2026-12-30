#pragma once

namespace xlz_cli::core {

struct Opaque {
  void* inner;
  [[nodiscard]]
  constexpr auto get() const noexcept -> void* {
    return inner;
  }
};

}  // namespace xlz_cli::core
