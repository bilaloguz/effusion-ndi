#pragma once

// We need to forward declare spdlog because we don't want to include the whole library here.
namespace spdlog {
    class logger;
}

void setup_logger();