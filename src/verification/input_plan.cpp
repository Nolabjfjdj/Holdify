#include "input_plan.hpp"

#include <charconv>
#include <string_view>
#include <system_error>

namespace holdify::verification {
namespace {

bool parseInteger(std::string_view value, long long& result) {
    if (value.empty()) {
        return false;
    }

    const auto parsed = std::from_chars(
        value.data(),
        value.data() + value.size(),
        result
    );

    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}

}

InputPlan parseInputPlan(const std::string& plan) {
    InputPlan result;

    if (plan.empty()) {
        result.error = "The solver returned an empty input plan.";
        return result;
    }

    std::size_t position = 0;
    bool firstLine = true;
    bool foundInput = false;
    bool previousPressed = false;
    long long previousTick = -1;

    while (position < plan.size()) {
        const auto lineEnd = plan.find('\n', position);
        const auto length = lineEnd == std::string::npos
            ? plan.size() - position
            : lineEnd - position;

        std::string_view line(plan.data() + position, length);
        position = lineEnd == std::string::npos ? plan.size() : lineEnd + 1;

        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }

        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.remove_prefix(3);
            }
        }

        if (line.empty() || line.front() == '#') {
            continue;
        }

        if (line.starts_with("attempt=") || line.starts_with("until=")) {
            result.error = "Multi-attempt solver plans are not supported by the current verifier.";
            result.edges.clear();
            return result;
        }

        if (!line.starts_with("input=")) {
            result.error = "The solver plan contains an unrecognized line.";
            result.edges.clear();
            return result;
        }

        const auto values = line.substr(6);
        const auto separator = values.find(',');
        if (separator == std::string_view::npos ||
            values.find(',', separator + 1) != std::string_view::npos) {
            result.error = "An input entry does not contain exactly a tick and a button mask.";
            result.edges.clear();
            return result;
        }

        long long tick = 0;
        long long mask = 0;
        if (!parseInteger(values.substr(0, separator), tick) ||
            !parseInteger(values.substr(separator + 1), mask) ||
            tick < 0 || mask < 0 || mask > 1) {
            result.error = "The input plan contains an invalid tick or a non-single-player button mask.";
            result.edges.clear();
            return result;
        }

        if (tick <= previousTick) {
            result.error = "The input plan must contain at most one strictly ordered button transition per physics tick.";
            result.edges.clear();
            return result;
        }

        const bool pressed = mask == 1;
        if (pressed == previousPressed) {
            result.error = "The input plan contains a button state that does not change. Only real press/release transitions are accepted.";
            result.edges.clear();
            return result;
        }

        result.edges.push_back({tick, pressed});
        previousTick = tick;
        previousPressed = pressed;
        foundInput = true;
    }

    if (!foundInput) {
        result.error = "The solver plan contains no input entries.";
        return result;
    }

    result.ok = true;
    return result;
}

}
