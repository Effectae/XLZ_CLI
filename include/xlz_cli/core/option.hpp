#pragma once

#include "../core.hpp"

#include <expected>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>

namespace xlz_cli::core::option {

namespace detail {
template <class Result, class... Args>
struct F;

template <class Result, class... Args>
struct F<Result(Args...)> {
  using Func = auto(Args...) -> Result;
  using Fp = Func*;

  Fp inner;

  constexpr auto operator()(Args... args) const -> Result { return inner(args...); }
};
}  // namespace detail

using Error = std::variant<std::string_view,  // describe the error by static string
                           std::string,       // dynamic message
                           std::error_code    // general error code
                           >;
using Result = std::expected<void, Error>;

struct OptFlag : detail::F<Result(Opaque)> {};
struct OptArg : detail::F<Result(Opaque, std::string_view)> {};

struct Opt : std::variant<OptFlag, OptArg> {};

}  // namespace xlz_cli::core::option
