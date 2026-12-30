#pragma once

#include "../core.hpp"
#include "./option.hpp"

#include <concepts>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>

namespace xlz_cli::core::parse {

template <class T>
concept OptionsMatcher = requires(T matcher, std::string_view option, std::ptrdiff_t distance) {
  { matcher.find_option(option) } -> std::same_as<std::optional<std::ptrdiff_t>>;
  { matcher.get_handler(distance) } -> std::same_as<option::Opt>;
  { matcher.get_opaque(distance) } -> std::same_as<Opaque>;
};

namespace indep {
template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};
};  // namespace indep

struct Success {};

struct NotOption {
  std::string_view string;
};
struct InvalidOption {
  std::string_view invalid_option;
};

struct MissingArgument {
  std::string_view option;
};
struct OptionArgError {
  std::string_view option;
  std::string_view argument;
  option::Error error;
};

struct OptionFlagError {
  std::string_view option;
  option::Error error;
};

struct Status : std::variant<Success, NotOption, InvalidOption, MissingArgument, OptionArgError, OptionFlagError> {
  explicit constexpr operator bool() const noexcept { return std::holds_alternative<Success>(*this); }
};

template <class Iter>
struct Result {
  Iter pos;
  Status status;
};

template <std::ranges::forward_range Args, OptionsMatcher Matcher>
  requires std::convertible_to<std::ranges::range_value_t<Args>, std::string_view>
constexpr auto parse(Args args, Matcher& matcher) -> Result<std::ranges::iterator_t<Args>> {
  auto const begin = std::ranges::begin(args);
  auto const end = std::ranges::end(args);
  auto it = begin;
  for (; it != end; it++) {
    using SV = std::string_view;
    SV const it_str = *it;
    if (!it_str.starts_with(SV{"--"})) return {it, {NotOption{it_str}}};
    auto const body = it_str.substr(2);
    if (body.empty()) return {++it, {Success{}}};
    auto const pos = body.find('=');
    auto const option_str = body.substr(0, pos);  // extra option from str
    if (auto const option_distance = matcher.find_option(option_str); option_distance) [[likely]] {
      auto const distance = *option_distance;
      const option::Opt handler = matcher.get_handler(distance);

      const auto opaque = matcher.get_opaque(distance);

      using Ret = Status;
      auto ret = std::visit(
          indep::Overloaded{
              [&](option::OptFlag const& hl) -> Ret {
                auto ret = hl(opaque);
                if (!ret) return {OptionFlagError{.option = option_str, .error = std::move(ret.error())}};

                return {Success{}};
              },
              [&](option::OptArg const& hl) -> Ret {
                auto arg = body.substr(pos + 1);
                auto ret = hl(opaque, arg);
                if (!ret)
                  return {OptionArgError{.option = option_str, .argument = arg, .error = std::move(ret.error())}};
                return {Success{}};
              },
          },
          handler);

      if (!ret) return {it, std::move(ret)};

    } else return {it, {InvalidOption{option_str}}};  // NOLINT
  }
  return {it, {Success{}}};
}

}  // namespace xlz_cli::core::parse
