#include "config/asset_location.hpp"

#include <doctest/doctest.h>

TEST_CASE("assets go next to the executable when possible") {
    const auto writable = std::filesystem::temp_directory_path();
    const auto missing = writable / "goondocks-missing-directory";
    CHECK(gd::choose_output_directory(std::nullopt, writable, "user") == writable);
    CHECK(gd::choose_output_directory(std::nullopt, missing, "user") == "user");
    CHECK(gd::choose_output_directory(std::filesystem::path("chosen"), writable, "user") ==
          "chosen");
}
