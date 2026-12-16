// SPDX-License-Identifier: GPL-3.0-or-later
#include "transport.hpp"
#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <netdb.h>
#include <stdexcept>
#include <unistd.h>

#ifdef CUSTOM_WOLFSSL_CONTEXT
extern "C" int mqttsn_configure_wolfssl(WOLFSSL_CTX*);
#endif

static void check(bool success, const char* operation) {
    if (!success)
        throw std::runtime_error(operation);
}

Transport::Transport() : fd(socket(AF_INET, SOCK_DGRAM, 0)) { check(fd >= 0, "UDP socket failed"); }

Transport::~Transport() {
    if (session && wolfSSL_is_init_finished(session.get()))
        wolfSSL_shutdown(session.get());
    close(fd);
}

void Transport::open(const Options& options) {
    addrinfo hints{}, *address = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    check(getaddrinfo(options.host.c_str(), options.port.c_str(), &hints, &address) == 0,
          "IPv4 resolution failed");
    peer = *reinterpret_cast<sockaddr_in*>(address->ai_addr);
    freeaddrinfo(address);
    check(connect(fd, reinterpret_cast<sockaddr*>(&peer), sizeof(peer)) == 0, "UDP connect failed");
    if (std::getenv("BENCH_CLIENT")) {
        sockaddr_in local{};
        socklen_t len = sizeof(local);
        check(getsockname(fd, reinterpret_cast<sockaddr*>(&local), &len) == 0,
              "local port unavailable");
        std::fprintf(stderr, "BENCH port %u\n", unsigned(ntohs(local.sin_port)));
    }
    if (options.ca.empty())
        return;

    check(wolfSSL_Init() == WOLFSSL_SUCCESS, "wolfSSL initialization failed");
    context.reset(wolfSSL_CTX_new(wolfDTLSv1_3_client_method()));
    auto ctx = context.get();
    check(ctx, "DTLS 1.3 context unavailable");
#ifdef CUSTOM_WOLFSSL_CONTEXT
    check(mqttsn_configure_wolfssl(ctx) == 1, "wolfSSL context hook failed");
#endif
    wolfSSL_CTX_set_verify(ctx, WOLFSSL_VERIFY_PEER, nullptr);
    check(wolfSSL_CTX_load_verify_locations(ctx, options.ca.c_str(), nullptr) == WOLFSSL_SUCCESS,
          "CA load failed");
    auto group = std::getenv("MQTT_WOLFSSL_GROUPS");
    check(wolfSSL_CTX_set1_groups_list(ctx, group ? group : "ML_KEM_768") == WOLFSSL_SUCCESS,
          "unsupported group");
    session.reset(wolfSSL_new(ctx));
    auto ssl = session.get();
    check(ssl, "DTLS session allocation failed");
    in_addr address_bytes{};
    auto host = options.host.c_str();
    int verified = inet_pton(AF_INET, host, &address_bytes) == 1
                       ? wolfSSL_check_ip_address(ssl, host)
                       : wolfSSL_check_domain_name(ssl, host);
    check(verified == WOLFSSL_SUCCESS, "peer name setup failed");
    check(wolfSSL_dtls_set_peer(ssl, &peer, sizeof(peer)) == WOLFSSL_SUCCESS &&
              wolfSSL_set_dtls_fd_connected(ssl, fd) == WOLFSSL_SUCCESS,
          "DTLS socket setup failed");
    // Match the reference client's MTU and HelloRetryRequest path.
    check(wolfSSL_NoKeyShares(ssl) == WOLFSSL_SUCCESS, "key share setup failed");
    check(wolfSSL_dtls_set_mtu(ssl, 1152) == WOLFSSL_SUCCESS, "DTLS MTU setup failed");
    event("dtls_start");
    int rc = wolfSSL_connect(ssl);
    if (rc != WOLFSSL_SUCCESS)
        throw std::runtime_error("DTLS handshake failed: " +
                                 std::to_string(wolfSSL_get_error(ssl, rc)));
    event("dtls_ready");
    auto negotiated = wolfSSL_get_curve_name(ssl);
    check(negotiated, "missing negotiated group");
    std::fprintf(stderr, "Negotiated %s group %s\n", wolfSSL_get_version(ssl), negotiated);
}

void Transport::send(const unsigned char* data, int length) {
    check(length > 0, "MQTT-SN serialization failed");
    auto sent = session ? wolfSSL_write(session.get(), data, length) : ::send(fd, data, length, 0);
    check(sent == length, "datagram write failed");
}

int Transport::receive(unsigned char* data, int capacity) {
    auto n = session ? wolfSSL_read(session.get(), data, capacity) : recv(fd, data, capacity, 0);
    check(n > 0, "datagram read failed");
    return n;
}
