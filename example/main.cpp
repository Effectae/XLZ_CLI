#include <array>
#include <cstddef>
#include <limits>
#include <print>
#include <ranges>
#include <string_view>
#include <variant>
#include <xlz_cli/args.hpp>
#include <xlz_cli/core/parse_impl.hpp>
#include <xlz_cli/generic.hpp>
#include <xlz_cli/generic/converter_impl.hpp>
#include <xlz_cli/generic/converter_impl_spe.hpp>

using namespace XLZ_CLI;

using Generic::Takes;
using Converter = Generic::Converter;

namespace Cli {
auto list_options() -> void;

using ArgOpt = Generic::GenOpt<"arg", "Print if give a argument",
                               Generic::AssumeVal<std::string_view>, Takes::One>;
using FloatOpt =
    Generic::GenOpt<"float", "Print if give a float", Generic::AssumeVal<double>, Takes::One>;
using NumOpt = Generic::GenOpt<"num", "Print if give a num", std::size_t, Takes::One>;
using FlagOpt = Generic::GenOpt<"flag", "Print true if used flag", Generic::Flag, Takes::No>;

using OptSet = Generic::OptSet<
    ArgOpt, FloatOpt, NumOpt, FlagOpt,
    Generic::GenOpt<"list-options", "List all of options", std::monostate, Takes::No,
                    [](Converter::Arg arg, Converter::ValPtr val) -> Converter::Report {
                      std::println("Print the list of options:");
                      list_options();
                      std::println("The end of list.");
                      return {};
                    }>>;

// Two way to set default value

constexpr static OptSet default_cli{NumOpt{std::numeric_limits<std::size_t>::max()}};

constexpr static OptSet default_cli_by_other_way{{},
                                                 {},
                                                 std::numeric_limits<std::size_t>::max(),
                                                 {},
                                                 {}};  // depended permutation of Opt declaration

static_assert(default_cli_by_other_way == default_cli);

constexpr static auto const& matcher = OptSet::static_matcher;

auto list_options() -> void {
  constexpr auto size = OptSet::size;
  const auto& names = matcher.get_arrays<OptSet::name_idx>();
  const auto& descs = matcher.get_arrays<OptSet::desc_idx>();

  for (std::size_t i{}; i < size; i++) std::println("\t{:<10} {}", names[i], descs[i]);
}
};  // namespace Cli

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

auto main(int argc, char const* const* argv) -> int {
  Args<> args{argc, argv};

  auto cli = Cli::default_cli;  // Copy from the default value done on compile-time
  auto [it, result] = cli.parse(++args.begin(), args.end());

  using Result = decltype(result);

  std::print("The state of parse:");
  std::visit(
      Overloaded{
          [](Result::Success) -> void { std::println("Success"); },
          [](Result::ConvertErr const& err) -> void { std::println("ConvertErr {}", err.err); },
          [&](Result::UnknownOption const& e) -> void {
            auto opt = e.option;
            opt.remove_prefix(2);
            if (opt.empty())
                // Support '--'
                [[likely]] {
              std::println("Success");
              it++;
              return;
            };
            std::println("Unknown option: {}", opt);
          },
          [](Result::MissingArgument const& e) -> void {
            std::println("Missing an argument in {}", e.option);
          },
          [](Result::MissingArguments const& e) -> void {
            std::println("Missing arguments in {}", e.option);
          },
      },
      result.state);

  auto const& arg = cli.get<Cli::ArgOpt>().get();
  if (arg) std::println("Arg:{}", *arg);
  auto const& float_pointer = cli.get<Cli::FloatOpt>().get();
  if (float_pointer) std::println("Float:{}", *float_pointer);
  auto const& num = cli.get<Cli::NumOpt>().get();
  if (num != std::numeric_limits<std::size_t>::max()) std::println("Num:{}", num);
  auto const& flag = cli.get<Cli::FlagOpt>().get();
  std::println("flag : {}", flag ? "enabled" : "disabled");

  if (it != args.end()) {
    std::println("Extra arguments:");
    do {
      std::println("{}", *it);
    } while (++it != args.end());
  }
}
