// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "session.hpp"
#include <memory>
#include <netinet/in.h>
#include <wolfssl/options.h>
#include <wolfssl/ssl.h>

class Transport {
    int fd;
    sockaddr_in peer{};
    std::unique_ptr<WOLFSSL_CTX, decltype(&wolfSSL_CTX_free)> context{nullptr, wolfSSL_CTX_free};
    std::unique_ptr<WOLFSSL, decltype(&wolfSSL_free)> session{nullptr, wolfSSL_free};

  public:
    Transport();
    ~Transport();
    void open(const Options& options);
    void send(const unsigned char* data, int length);
    int receive(unsigned char* data, int capacity);
};
