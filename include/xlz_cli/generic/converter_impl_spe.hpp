#pragma once

#include "../generic.hpp"

namespace XLZ_CLI::Generic {

template <>
constexpr auto converter<Flag>(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report {
  static_cast<Flag*>(val)->inner = true;
  return {};
}

}  // namespace XLZ_CLI::Generic
