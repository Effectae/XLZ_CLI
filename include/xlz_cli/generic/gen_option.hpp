#pragma once

#include "../core/option.hpp"
#include "xlz_cli/core.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <string_view>

namespace xlz_cli::generic {

namespace indep {

struct CStr {
  char const* inner;

  constexpr auto operator<=>(CStr const& other) const -> std::strong_ordering {
    auto const *p = inner, *q = other.inner;
    for (;;) {
      auto a = *p++, b = *q++;  // NOLINT
      if (a != b) {
        return a < b ? std::strong_ordering::less : std::strong_ordering::greater;
      }
      if (0 == a) return std::strong_ordering::equal;
    }
  }

  constexpr auto operator==(CStr const& other) const noexcept -> bool {
    return (*this <=> other) == std::strong_ordering::equal;
  }
  constexpr operator std::string_view() const noexcept { return inner; }
};

template <std::size_t Nm>
struct FixedString {
  std::array<char, Nm> storage;

  constexpr FixedString(char const (&str)[Nm]) noexcept { std::ranges::copy(str, str + Nm, storage.begin()); }

  template <std::size_t N>
  constexpr auto operator<=>(FixedString<N> const& other) const noexcept -> std::strong_ordering {
    return std::lexicographical_compare_three_way(
        storage.begin(), storage.end(), other.storage.begin(), other.storage.end());
  }
  template <std::size_t N>
  constexpr auto operator==(FixedString<N> const& other) const noexcept -> bool {
    return std::ranges::equal(storage, other.storage);
  }

  constexpr operator CStr() const noexcept { return {storage.data()}; }
};

template <class T>
concept BaseOption = requires {
  { T::name } -> std::convertible_to<CStr>;
  { T::handler } -> std::convertible_to<core::option::Opt>;
};

struct ReOption {  // NOLINT
  CStr name;
  core::option::Opt handler;
};

template <std::size_t N>
struct SortedReOptions {
  using arr_type = std::array<ReOption, N>;
  arr_type inner;

  constexpr SortedReOptions(arr_type arr) :
      inner{[&] constexpr -> arr_type {
        std::ranges::sort(arr, [](ReOption const& a, ReOption const& b) -> bool { return a.name < b.name; });
        return arr;
      }} {}
};

}  // namespace indep

struct GenericMatcher {
  std::size_t size;
  indep::CStr const* options;
  core::option::Opt const* handlers;
  core::Opaque* opaques;

  [[nodiscard]]
  constexpr auto find_option(std::string_view option) const noexcept -> std::optional<std::ptrdiff_t> {
    auto const opts = std::span{options, size};
    auto const it =
        std::ranges::lower_bound(opts, option, {}, [](indep::CStr const& v) -> std::string_view { return {v}; });

    if (it == opts.end() || std::string_view{*it} != option) [[unlikely]]
      return std::nullopt;
    return std::ranges::distance(opts.begin(), it);
  }
  [[nodiscard]]
  constexpr auto get_handler(std::ptrdiff_t distance) const noexcept -> core::option::Opt {
    return handlers[distance];  // NOLINT
  }
  [[nodiscard]]
  constexpr auto get_opaque(std::ptrdiff_t distance) const noexcept -> core::Opaque {
    return opaques[distance];  // NOLINT
  }
};

template <class T>
struct Value {
  using value_type = T;

  T inner;
  template <class Self>
  constexpr auto get(this Self&& self) noexcept {
    return std::forward<Self>(self).Value<T>::inner;
  }
};

template <class V>
struct Handler {
  constexpr static core::option::Opt handler{core::option::OptArg{nullptr}};
};

template <indep::FixedString opt_name,
          class opt_base,
          core::option::Opt const& opt_handler = Handler<typename opt_base::value_type>::handler>
  requires std::same_as<opt_base, Value<typename opt_base::value_type> >
struct Option {
  constexpr static auto name = auto{opt_name};
  constexpr static auto handler = auto{opt_handler};

  using base_type = opt_base;

  template <class Self>
  constexpr auto get(this Self&& self) noexcept {
    return std::forward<Self>(self).base_type::template get<Self>();
  }
};

template <class... Args>
struct Cli : Args... {
  template <class Base, class Self>
  constexpr auto get(this Self&& self) {
    return std::forward<Self>(self).Base::get();
  }

  constexpr static std::size_t options_count{(0 + ... + static_cast<std::size_t>(indep::BaseOption<Args>))};

  template <class T>
  using arr = std::array<T, options_count>;

  static constexpr auto sorted_reoptions = [] -> arr<indep::ReOption> {
    arr<indep::ReOption> result;
    std::size_t index{};

    (
        [&]<class Arg> -> void {
          if constexpr (indep::BaseOption<Arg>) {
            result[index++] = indep::ReOption{Arg::name, Arg::handler};
          }
        }.template operator()<Args>(),
        ...);
    return result;
  }();

  constexpr static arr<indep::CStr> option_names = [] -> arr<indep::CStr> {
    arr<indep::CStr> result;
    std::ranges::transform(sorted_reoptions, result.begin(), &indep::ReOption::name);
    return result;
  }();

  // TODO(optimization): create new variant class to separate kind and function pointer for
  // compact layout
  constexpr static arr<core::option::Opt> option_handlers = [] -> arr<core::option::Opt> {
    arr<core::option::Opt> result;
    std::ranges::transform(sorted_reoptions, result.begin(), &indep::ReOption::handler);
    return result;
  }();

  struct Matcher {
    arr<core::Opaque> opaques;
    constexpr Matcher(Cli& cli) {
      (
          [&]<class Arg> -> void {
            if constexpr (indep::BaseOption<Arg>) {
              constexpr auto it = std::ranges::lower_bound(option_names, Arg::name);
              static_assert(it != option_names.end());
              constexpr auto distance = std::ranges::distance(option_names.begin(), it);
              opaques[distance] = core::Opaque{static_cast<void*>(&cli.template get<Arg>())};
            }
          }.template operator()<Args>(),
          ...);
    }
    [[nodiscard]]
    auto make_generic_matcher() const& noexcept -> GenericMatcher {
      return {options_count, option_names.data(), option_handlers.data(), opaques.data()};
    }
  };
};

}  // namespace xlz_cli::generic
