#pragma once

#include "../core.hpp"
#include "../core/option.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <concepts>
#include <cstddef>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>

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
  constexpr explicit operator std::string_view() const noexcept { return inner; }
};

template <std::size_t Nm>
struct FixedString {
  std::array<char, Nm> storage;

  // NOLINTNEXTLINE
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

  constexpr explicit operator CStr() const noexcept { return {storage.data()}; }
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

union OptHandler {
  core::option::OptArg arg;
  core::option::OptFlag flag;
};

}  // namespace indep

struct GenericMatcher {
  std::size_t size;
  indep::CStr const* options;
  std::bitset<8> const* handler_kinds;
  indep::OptHandler const* handler_ptrs;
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
    // NOLINTBEGIN

    // Repack Opt

    auto const ptr = handler_ptrs[distance];

    constexpr auto opt_flag_index = []<class Variant, class Tp> consteval -> std::size_t {
      constexpr auto size = std::variant_size_v<Variant>;
      std::size_t result{~0UZ};
      [&]<std::size_t... Is>(std::index_sequence<Is...>) -> void {
        ((std::is_same_v<Tp, std::variant_alternative_t<Is, Variant>> && (result = Is, 0)), ...);
      }(std::make_index_sequence<size>{});
      return result;
    }.template operator()<core::option::Opt, core::option::OptFlag>();

    if (handler_kinds[distance / 8][distance % 8] == static_cast<bool>(opt_flag_index)) return ptr.flag;
    return ptr.arg;
    // NOLINTEND
  }
  [[nodiscard]]
  constexpr auto get_opaque(std::ptrdiff_t distance) const noexcept -> core::Opaque {
    return opaques[distance];  // NOLINT
  }
};

template <indep::FixedString Identify, class T>
struct Value {
  using value_type = T;

  static constexpr auto identify{Identify};

  T inner;
  template <class Self>
  constexpr auto get(this Self&& self) noexcept -> auto&& {
    return std::forward<Self>(self).Value<Identify, T>::inner;
  }
};

struct CliSelf {
  template <class Self>
  constexpr auto get(this Self&& self) noexcept -> auto&& {
    return std::forward<Self>(self);
  }
};

template <class V>
struct Handler {
  constexpr static core::option::Opt handler{core::option::OptArg{nullptr}};
};

template <indep::FixedString opt_name,
          class opt_base,
          core::option::Opt const& opt_handler = Handler<typename opt_base::value_type>::handler>
  requires std::same_as<opt_base, Value<opt_base::identify, typename opt_base::value_type>>
struct Option {
  constexpr static auto name = static_cast<indep::CStr>(opt_name);
  constexpr static auto handler = opt_handler;

  using base_type = opt_base;

  template <class Self>
  constexpr auto get(this Self&& self) noexcept -> auto&& {
    return std::forward<Self>(self).base_type::template get<Self>();
  }
};

template <class... Args>
struct CLI : Args... {
  template <class Base, class Self>
  constexpr auto get(this Self&& self) -> decltype(auto) {
    return std::forward<Self>(self).Base::template get<Self>();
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
            // NOLINTNEXTLINE
            result[index++] = indep::ReOption{Arg::name, Arg::handler};
          }
        }.template operator()<Args>(),
        ...);

    std::ranges::sort(result,
                      [](indep::ReOption const& a, indep::ReOption const& b) -> bool { return a.name < b.name; });
    return result;
  }();

  constexpr static arr<indep::CStr> option_names = [] -> arr<indep::CStr> {
    arr<indep::CStr> result;
    std::ranges::transform(sorted_reoptions, result.begin(), &indep::ReOption::name);
    return result;
  }();

  constexpr static std::bitset<options_count> option_handlers_kind = [] -> std::bitset<options_count> {
    std::bitset<options_count> result;
    for (auto const& [idx, hl] : sorted_reoptions | std::views::enumerate) {
      const auto i = hl.handler.index();
      // Opt handler only has two ways to deal.
      result.set(idx, i == 1);
    }
    return result;
  }();
  constexpr static arr<indep::OptHandler> option_handler_ptrs = [] -> arr<indep::OptHandler> {
    arr<indep::OptHandler> result;
    std::ranges::transform(
        sorted_reoptions,
        result.begin(),
        [](core::option::Opt const& hl) -> indep::OptHandler {
          return std::visit(
              []<class Hl>(Hl const& f) -> indep::OptHandler {
                if constexpr (std::same_as<Hl, core::option::OptFlag>) return {.flag{f}};
                if constexpr (std::same_as<Hl, core::option::OptArg>) return {.arg{f}};
              },
              hl);
        },
        &indep::ReOption::handler);
    return result;
  }();

  struct Matcher {
    arr<core::Opaque> opaques;
    constexpr explicit Matcher(CLI& cli) {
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
    auto make_generic_matcher() & noexcept -> GenericMatcher {
      return {
          options_count,
          option_names.data(),
          reinterpret_cast<std::bitset<8> const*>(&option_handlers_kind),  // NOLINT
          option_handler_ptrs.data(),
          opaques.data(),
      };
    }
  };
};

}  // namespace xlz_cli::generic
