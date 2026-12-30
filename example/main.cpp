#include <xlz_cli/cli.hpp>
#include <xlz_cli/core/parse.hpp>
#include <xlz_cli/generic/gen_option.hpp>

#include <charconv>
#include <print>

namespace xcli = xlz_cli::generic;

template <auto Lambda>
struct HandlerOpt {
  constexpr static xlz_cli::core::option::Opt handler{xlz_cli::core::option::OptArg{Lambda}};
};

template <auto Lambda>
struct HandlerFlag {
  constexpr static xlz_cli::core::option::Opt handler{xlz_cli::core::option::OptFlag{Lambda}};
};
using int_value = xcli::Value<"cli_int", int>;
using int_set =
    xcli::Option<"set_int",
                 int_value,

                 HandlerOpt<[](xlz_cli::core::Opaque opaque, std::string_view arg) -> xlz_cli::core::option::Result {
                   auto& val = *reinterpret_cast<int*>(opaque.get());
                   auto const& [p, err] = std::from_chars(arg.begin(), arg.end(), val);
                   if (p != arg.end())
                     return std::unexpected{
                         std::format("Failed to parse int: exist extra chars {}", std::string_view{p, arg.end()})};
                   if (err != std::errc{}) {
                     return std::unexpected{std::make_error_code(err)};
                   }

                   return {};
                 }>::handler>;
using int_add =
    xcli::Option<"add_int",
                 int_value,

                 HandlerOpt<[](xlz_cli::core::Opaque opaque, std::string_view arg) -> xlz_cli::core::option::Result {
                   auto& val = *reinterpret_cast<int*>(opaque.get());

                   int buf;
                   auto const& [p, err] = std::from_chars(arg.begin(), arg.end(), buf);
                   if (p != arg.end())
                     return std::unexpected{
                         std::format("Failed to parse int: exist extra chars {}", std::string_view{p, arg.end()})};
                   if (err != std::errc{}) {
                     return std::unexpected{std::make_error_code(err)};
                   }
                   val += buf;

                   return {};
                 }>::handler

                 >;
using int_reset = xcli::Option<"reset_int",
                               int_value,

                               HandlerFlag<[](xlz_cli::core::Opaque opaque) -> xlz_cli::core::option::Result {
                                 auto& val = *reinterpret_cast<int*>(opaque.get());
                                 val = 0;
                                 return {};
                               }>::handler>;

using CLI = xcli::CLI<int_value, int_set, int_add, int_reset>;

auto main(int argc, char* argv[]) -> int {
  xlz_cli::Args args{argc, argv};

  CLI cli{int_value{100}};
  static_assert(sizeof cli == sizeof(int));

  std::println("option count: {}", CLI::options_count);

  std::println("defualt value: {}", cli.get<int_value>());

  CLI::Matcher matcher{cli};
  auto pmatcher = matcher.make_generic_matcher();
  auto const& [pos, status] = xlz_cli::core::parse::parse(args.subspan(1), pmatcher);

  std::println("CompletelyParse? {}", pos == args.end());

  std::println("int value: {}",

               cli.get<int_reset>());
}
