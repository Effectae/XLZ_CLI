#pragma once

namespace xlz_cli::core {

struct Opaque {
  void* inner;
  constexpr explicit operator void*() const noexcept { return inner; }
};

}  // namespace xlz_cli::core
