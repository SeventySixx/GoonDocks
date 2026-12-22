#include "config/command_line.hpp"

#include <doctest/doctest.h>

#include <initializer_list>
#include <vector>

namespace {

gd::ParseResult parse(std::initializer_list<std::string_view> arguments) {
    const std::vector<std::string_view> list(arguments);
    return gd::parse_command_line(list);
}

} // namespace

TEST_CASE("command line selects the room viewer") {
    CHECK_FALSE(parse({}).options->view_only);
    CHECK(parse({"--view"}).options->view_only);
}

TEST_CASE("command line reads all options") {
    const auto result =
        parse({"--scale", "2", "--ntsc-aspect", "--frames", "10", "--screenshot", "out.bmp"});
    REQUIRE(result.options);
    CHECK(result.options->window_scale == 2);
    CHECK(result.options->pixel_aspect == gd::PixelAspect::Ntsc);
    CHECK(result.options->frame_limit == 10);
    CHECK(result.options->screenshot_path == "out.bmp");
}

TEST_CASE("command line selects a room") {
    const auto result = parse({"--assets", "dir", "--area", "2:10", "--screen", "0"});
    REQUIRE(result.options);
    CHECK(result.options->assets_directory == "dir");
    CHECK(result.options->layer == 2);
    CHECK(result.options->area == 10);
    CHECK(result.options->screen == 0);
}

TEST_CASE("a chosen place skips the title, and the default is where a new game starts") {
    const auto plain = parse({});
    CHECK_FALSE(plain.options->direct);
    CHECK(plain.options->layer == 0);
    CHECK(plain.options->area == 2);
    CHECK(parse({"--area", "1:3"}).options->direct);
    CHECK(parse({"--screen", "1"}).options->direct);
}

TEST_CASE("command line reads scripted presses") {
    const auto result = parse({"--press", "start@5", "--press", "select@12"});
    REQUIRE(result.options);
    REQUIRE(result.options->presses.size() == 2);
    CHECK(result.options->presses[0] == gd::ScriptedPress{gd::Button::Start, 5});
    CHECK(result.options->presses[1] == gd::ScriptedPress{gd::Button::Select, 12});
    CHECK_FALSE(parse({"--press", "start"}).options);
    CHECK_FALSE(parse({"--press", "fire@3"}).options);
    CHECK_FALSE(parse({"--press", "start@x"}).options);
}

TEST_CASE("command line rejects bad input") {
    CHECK_FALSE(parse({"--unknown"}).options);
    CHECK_FALSE(parse({"--area", "1"}).options);
    CHECK_FALSE(parse({"--screen", "-1"}).options);
    CHECK_FALSE(parse({"--scale"}).options);
    CHECK_FALSE(parse({"--scale", "0"}).options);
    CHECK_FALSE(parse({"--scale", "99"}).options);
    CHECK_FALSE(parse({"--frames", "3x"}).options);
    CHECK_FALSE(parse({"--screenshot", "out.bmp"}).options);
}
