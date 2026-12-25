#include <catch2/catch_test_macros.hpp>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "ce/error.hpp"
#include "ce/options.hpp"

TEST_CASE("parses options and positionals") {
    ce::OptionRegistry registry;
    registry.add(ce::OptionSpec{"verbose", 'v', ce::OptionType::Integer, std::int64_t{0}, {}, "verbose"});
    registry.add(ce::OptionSpec{"keep-image-references", '\0', ce::OptionType::Bool, false, {}, "images"});
    registry.add(ce::OptionSpec{"txt-output-formatting", '\0', ce::OptionType::Enum, std::string("plain"),
                                {"plain", "markdown"}, "formatting"});

    const char *argv[] = {"ce-convert", "-vv", "in.epub", "out.txtz", "--txt-output-formatting=markdown",
                          "--no-keep-image-references"};
    std::map<std::string, ce::OptionValue> values;
    std::set<std::string> explicit_names;
    const auto positional = registry.parse(6, argv, values, &explicit_names);

    REQUIRE(positional.size() == 2);
    REQUIRE(positional[0] == "in.epub");
    REQUIRE(positional[1] == "out.txtz");
    REQUIRE(std::get<std::int64_t>(values["verbose"]) == 2);
    REQUIRE(ce::value_as_string(values, "txt-output-formatting", "") == "markdown");
    REQUIRE_FALSE(ce::value_as_bool(values, "keep-image-references", true));
    REQUIRE(explicit_names.count("txt-output-formatting") == 1);
}

TEST_CASE("rejects unknown options and invalid choices") {
    ce::OptionRegistry registry;
    registry.add(ce::OptionSpec{"format", '\0', ce::OptionType::Enum, std::string("plain"), {"plain", "markdown"},
                                "formatting"});
    std::map<std::string, ce::OptionValue> values;
    const char *bad_choice[] = {"ce-convert", "--format=textile"};
    REQUIRE_THROWS_AS(registry.parse(2, bad_choice, values), ce::Error);
    const char *unknown[] = {"ce-convert", "--wat"};
    REQUIRE_THROWS_AS(registry.parse(2, unknown, values), ce::Error);
}

TEST_CASE("accepts short option values and the end-of-options marker") {
    ce::OptionRegistry registry;
    registry.add(ce::OptionSpec{"title", 't', ce::OptionType::String, std::string(""), {}, "title"});
    registry.add(ce::OptionSpec{"count", 'c', ce::OptionType::Integer, std::int64_t{0}, {}, "count"});
    registry.add(ce::OptionSpec{"flag", 'f', ce::OptionType::Bool, false, {}, "flag"});

    std::map<std::string, ce::OptionValue> values;
    const char *argv[] = {"ce-convert", "-tTitle", "-c=3", "-f", "--", "-not-an-option", "out.txt"};
    const auto positional = registry.parse(7, argv, values);
    REQUIRE(positional.size() == 2);
    REQUIRE(positional[0] == "-not-an-option");
    REQUIRE(positional[1] == "out.txt");
    REQUIRE(ce::value_as_string(values, "title", "") == "Title");
    REQUIRE(std::get<std::int64_t>(values["count"]) == 3);
    REQUIRE(ce::value_as_bool(values, "flag", false));
}

TEST_CASE("later options override earlier duplicates and invalid values are rejected") {
    ce::OptionRegistry registry;
    registry.add(ce::OptionSpec{"count", '\0', ce::OptionType::Integer, std::int64_t{0}, {}, "count"});
    registry.add(ce::OptionSpec{"flag", '\0', ce::OptionType::Bool, false, {}, "flag"});

    std::map<std::string, ce::OptionValue> values;
    const char *duplicate[] = {"ce-convert", "--count=1", "--count=2", "--flag", "--no-flag"};
    const auto positional = registry.parse(5, duplicate, values);
    REQUIRE(positional.empty());
    REQUIRE(std::get<std::int64_t>(values["count"]) == 2);
    REQUIRE_FALSE(std::get<bool>(values["flag"]));

    const char *bad_int[] = {"ce-convert", "--count=one"};
    REQUIRE_THROWS_AS(registry.parse(2, bad_int, values), ce::Error);
    const char *bad_bool[] = {"ce-convert", "--flag=maybe"};
    REQUIRE_THROWS_AS(registry.parse(2, bad_bool, values), ce::Error);
    const char *missing[] = {"ce-convert", "--count"};
    REQUIRE_THROWS_AS(registry.parse(2, missing, values), ce::Error);
}
