// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <optional> // optional, nullopt
#include <string> // string

constexpr char DEFAULT_PORT_NAME[] = "YouMe Transformer";

struct Options {
    std::string portName = DEFAULT_PORT_NAME;
    std::optional<std::string> scriptPath;
    bool clear = false;
};

inline std::optional<Options> parseOptions(int argc,
    const char* const* argv) {
    Options options;
    for (int i = 1; i < argc; i++) {
        std::string argument = argv[i];
        if (argument == "--port" && i + 1 < argc) {
            options.portName = argv[++i];
        } else if (argument == "--clear") {
            options.clear = true;
        } else if (!options.scriptPath && !argument.starts_with("--")) {
            options.scriptPath = argument;
        } else {
            return std::nullopt;
        }
    }

    if (options.clear == options.scriptPath.has_value()) {
        return std::nullopt;
    }

    return options;
}
