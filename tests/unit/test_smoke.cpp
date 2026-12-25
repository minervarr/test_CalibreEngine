#include <catch2/catch_test_macros.hpp>

#include "ce/version.hpp"

TEST_CASE("version is set") {
    REQUIRE(ce::CE_VERSION != nullptr);
    REQUIRE(ce::CE_VERSION[0] != '\0');
}
