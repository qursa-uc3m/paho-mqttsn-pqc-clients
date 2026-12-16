// SPDX-License-Identifier: GPL-3.0-or-later
#include "session.hpp"
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <stdexcept>
#include <string_view>
#include <unistd.h>

long long now_ns() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000000000LL + t.tv_nsec;
}

void event(const char* name) {
    if (std::getenv("BENCH_CLIENT"))
        std::fprintf(stderr, "BENCH %s %lld\n", name, now_ns());
}

static int number(std::string_view text, int min, int max) {
    int value;
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value < min || value > max)
        throw std::invalid_argument("invalid numeric argument");
    return value;
}

static Options parse(int argc, char** argv) {
#ifdef PUBLISHER
    Options o{true};
#else
    Options o{false};
#endif
    bool secure = false;
    int opt;
    while ((opt = getopt(argc, argv, "h:p:i:q:tA:")) != -1) {
        switch (opt) {
        case 'h':
            o.host = optarg;
            break;
        case 'p':
            number(optarg, 1, 65535);
            o.port = optarg;
            break;
        case 'i':
            o.id = optarg;
            break;
        case 'q':
            o.qos = number(optarg, 0, 1);
            break;
        case 't':
            secure = true;
            break;
        case 'A':
            o.ca = optarg;
            break;
        default:
            throw std::invalid_argument(
                "usage: [-h host] [-p port] [-i id] [-q 0|1] [-t -A ca.pem]");
        }
    }
    if (auto count = std::getenv("BENCH_MESSAGES"))
        o.messages = number(count, 1, 100000);
    if (optind != argc || o.id.empty() || o.id.size() > 23 || o.host.empty())
        throw std::invalid_argument("expected host and 1-23 byte client ID");
    if (secure != !o.ca.empty())
        throw std::invalid_argument("DTLS requires both -t and -A ca.pem");
    if (!o.publisher && (o.qos || o.messages != 1))
        throw std::invalid_argument("subscription requires QoS 0 and one operation");
    return o;
}

int main(int argc, char** argv) try {
    auto options = parse(argc, argv);
    auto start = now_ns();
    run(options);
    auto elapsed = (now_ns() - start) / 1e9;
    if (auto dir = std::getenv("BENCH_DATA_DIR")) {
        auto path = std::string(dir) + "/time_output.txt";
        auto file = std::fopen(path.c_str(), "a");
        if (!file)
            throw std::runtime_error("cannot open timing file");
        int written = std::fprintf(file, "%.9f\n", elapsed);
        if (std::fclose(file) || written < 0)
            throw std::runtime_error("cannot record duration");
    } else {
        std::printf("%.9f\n", elapsed);
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
