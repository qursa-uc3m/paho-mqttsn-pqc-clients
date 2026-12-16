// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>

struct Options {
    bool publisher;
    std::string host = "127.0.0.1";
    std::string port = "10000";
    std::string id = "paho-bench";
    std::string ca{};
    int qos = 0;
    int messages = 1;
};

long long now_ns();
void event(const char* name);
void run(Options& options);
