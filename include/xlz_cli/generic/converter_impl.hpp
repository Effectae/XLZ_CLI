#pragma once

#include <charconv>
#include <concepts>

#include "../generic.hpp"

namespace XLZ_CLI::Generic {

template <>
constexpr auto converter<std::string_view>(Converter::Arg arg, Converter::ValPtr val)
    -> Converter::Report {
  *static_cast<std::string_view*>(val) = arg;
  return {};
}

template <std::integral N>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report {
  N* n = static_cast<N*>(val);
  int base = 10;
  if (arg.size() < 2)
    base = 10;
  else if (arg[0] == '0')
    switch (arg[1]) {
      case 'b':
        arg.remove_prefix(2);
        base = 0b10;
        break;
      case 'o':
        arg.remove_prefix(2);
        base = 0o10;
        break;
      case 'x':
        arg.remove_prefix(2);
        base = 0x10;
        break;
      default:
        return std::unexpected{std::format("Unknown format \"{}\"", arg.substr(0, 2))};
    };
  auto const* arg_start = arg.data();
  auto const* arg_end = arg_start + arg.size();
  auto [p, ec] = std::from_chars(arg_start, arg_end, *n, base);
  if (ec != decltype(ec){}) [[unlikely]]
    return std::unexpected{std::make_error_code(ec).message()};
  if (p != arg_end) [[unlikely]]
    return std::unexpected{std::format("Extra chars \"{}\"", p)};
  return {};
};

template <std::integral N, int base>
auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report {
  N* n = static_cast<N*>(val);
  auto const* arg_start = arg.data();
  auto const* arg_end = arg_start + arg.size();
  auto [p, ec] = std::from_chars(arg_start, arg_end, *n, base);
  if (ec != decltype(ec){}) [[unlikely]]
    return std::unexpected{std::make_error_code(ec).message()};
  if (p != arg_end) [[unlikely]]
    return std::unexpected{std::format("Extra chars \"{}\"", p)};
  return {};
};

template <std::floating_point N>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report {
  N* n = static_cast<N*>(val);
  auto const* arg_start = arg.data();
  auto const* arg_end = arg_start + arg.size();
  auto [p, ec] = std::from_chars(arg_start, arg_end, *n);
  if (ec != decltype(ec){}) [[unlikely]]
    return std::unexpected{std::make_error_code(ec).message()};
  if (p != arg_end) [[unlikely]]
    return std::unexpected{std::format("Extra chars \"{}\"", p)};
  return {};
};

template <typename T>
  requires std::is_same_v<T, AssumeVal<typename T::value_type>>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report {
  auto* n = static_cast<T*>(val);
  auto result =
      converter<typename T::value_type>(arg, static_cast<Converter::ValPtr>(n->operator->()));
  if (result) n->assume();
  return result;
}

}  // namespace XLZ_CLI::Generic
