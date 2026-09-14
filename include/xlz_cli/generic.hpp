#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "./core/meta.hpp"
#include "./core/parse.hpp"

namespace XLZ_CLI::Generic {

using XLZ_CLI::Core::Parse::Converter;
using Takes = XLZ_CLI::Core::Parse::OptTakes;
template <class Opt, std::size_t N>
using SortedOpts = XLZ_CLI::Core::Meta::SortedOpts<Opt, N>;

struct Flag {
  bool inner;

  constexpr operator bool() const { return inner; }
};

template <typename T>
struct AssumeVal {
  using value_type = T;

  constexpr AssumeVal() = default;

  constexpr ~AssumeVal() {
    if (has_val) std::destroy_at(operator->());
  };

  constexpr AssumeVal(AssumeVal&& other) : has_val{other.has_val} {
    if (has_val) {
      std::construct_at(operator->(), std::move(*other));
      other.has_val = false;
      std::destroy_at(other.operator->());
    }
  };
  constexpr AssumeVal(AssumeVal const& other) : has_val{other.has_val} {
    if (has_val) std::construct_at(operator->(), *other);
  }

  auto operator=(AssumeVal&&) -> AssumeVal& = delete;
  auto operator=(AssumeVal const&) -> AssumeVal& = delete;

  constexpr auto operator->() -> T* { return &storage.val; };
  constexpr auto operator->() const -> T const* { return &storage.val; };

  constexpr auto operator*() const -> T const& { return *operator->(); }
  constexpr auto operator*() -> T& { return *operator->(); }

  constexpr auto assume() -> void { has_val = true; }

  constexpr operator bool() const { return has_val; }
  [[nodiscard]]
  constexpr auto has_value() const -> bool {
    return *this;
  };

 private:
  union _ {
    constexpr _() : empty{} {}
    constexpr ~_() {}

    std::monostate empty;
    T val;

  } storage;
  bool has_val{};
};

template <typename T>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report;

template <std::integral N>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report;

template <std::floating_point N>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report;

template <typename T>
  requires std::is_same_v<T, AssumeVal<typename T::value_type>>
constexpr auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report;

template <std::integral N, int base>
auto converter(Converter::Arg arg, Converter::ValPtr val) -> Converter::Report;

template <std::size_t N>
struct FixedString {
  std::array<char, N> storage;
  constexpr FixedString(const char (&str)[N]) : storage{std::to_array(str)} {}
  constexpr operator std::string_view() const { return {storage.data(), storage.size() - 1}; }
};

template <FixedString Name, FixedString Desc, class Vt, Takes N, Converter F = converter<Vt>>
struct GenOpt {
  using value_type = Vt;
  static constexpr std::string_view name{Name};
  static constexpr std::string_view desc{Desc};
  static constexpr Converter func{F};
  static constexpr Takes takes{N};

  [[no_unique_address]]
  Vt value;

  constexpr explicit operator Vt&() { return value; };
  constexpr explicit operator Vt const&() const { return value; };

  [[nodiscard]]
  constexpr auto get() const -> Vt const& {
    return value;
  };
  [[nodiscard]]
  constexpr auto get() -> Vt& {
    return value;
  };

  constexpr GenOpt() : value{} {};
  constexpr GenOpt(Vt val) : value{val} {}

  constexpr auto operator==(GenOpt const&) const -> bool = default;
};

template <class T>
concept Option = requires {
  typename T::value_type;
  { T::name } -> std::convertible_to<std::string_view>;
  { T::desc } -> std::convertible_to<std::string_view>;
  { T::func } -> std::convertible_to<Converter>;
  { T::takes } -> std::convertible_to<Takes>;
};

template <Option... opts>
struct OptSet : opts... {
  struct Opt {
    std::string_view name, desc;
    Converter func;
    Takes takes;
  };
  static constexpr auto size = sizeof...(opts);

  static constexpr auto make_sorted_opts() -> SortedOpts<Opt, size> {
    return {
        [] constexpr -> std::array<Opt, size> {
          return {Opt{
              .name{opts::name},
              .desc{opts::desc},
              .func{opts::func},
              .takes = opts::takes,
          }...};
        }(),
        [](Opt const& a, Opt const& b) constexpr -> bool { return a.name < b.name; },
    };
  }

  constexpr auto operator==(OptSet const&) const -> bool = default;

  constexpr OptSet() = default;

  constexpr OptSet(opts::value_type... def_vals) : opts{def_vals}... {}

  template <Option... Opt>
  constexpr OptSet(Opt&&... opt) : Opt{std::forward<Opt>(opt)}... {}

  template <Option Opt>
  [[nodiscard]]
  constexpr auto get() -> Opt& {
    return *this;
  };
  template <Option Opt>
  [[nodiscard]]
  constexpr auto get() const -> Opt const& {
    return *this;
  };
  auto parse(auto args_begin, auto args_end)
      -> std::pair<decltype(args_begin), XLZ_CLI::Core::Parse::Result> {
    std::array<Converter::ValPtr, size> vals;
    bind<static_matcher>(vals);
    std::span<Converter::ValPtr> vals_span{vals};
    static constexpr auto matcher = static_matcher.make_base();
    return XLZ_CLI::Core::Parse::parse(args_begin, args_end, matcher, vals_span);
  }

  template <auto const& StaticOptionMatcher>
  constexpr auto bind(XLZ_CLI::Core::Parse::ValPtrsViewer auto& valptrs) -> void {
    (
        [&] constexpr -> void {
          constexpr auto idx = StaticOptionMatcher.find(opts::name);
          static_assert(~idx != 0, "One or more option names not found in static matcher");
          valptrs[idx] = reinterpret_cast<Converter::ValPtr>(&static_cast<opts*>(this)->get());
        }(),
        ...);
  }

  static constexpr std::size_t name_idx{0}, converter_idx{1}, takes_idx{2}, desc_idx{3};
  using StaticMatcher =
      XLZ_CLI::Core::Meta::StaticOptionMatcher<size, name_idx, converter_idx, takes_idx,
                                               std::string_view, Converter, Takes,
                                               std::string_view>;

  [[nodiscard]]
  static constexpr auto gen_static_matcher(
      SortedOpts<Opt, size> sorted_opts = OptSet::make_sorted_opts()) -> StaticMatcher {
    return StaticMatcher::make_matcher(
        sorted_opts,
        [](Opt const& a) constexpr
            -> std::tuple<std::string_view, Converter, Takes, std::string_view> {
          return {a.name, a.func, a.takes, a.desc};
        });
  }

  static constexpr auto static_matcher = OptSet::gen_static_matcher();
};

}  // namespace XLZ_CLI::Generic
