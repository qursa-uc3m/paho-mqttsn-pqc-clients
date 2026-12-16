# Paho MQTT-SN benchmark clients

Two one-shot MQTT-SN 1.2 programs for Linux. Both use Eclipse Paho's
`MQTTSNPacket` codec and a shared IPv4 transport over UDP or wolfSSL DTLS 1.3.
The [2.0 review](docs/mqtt-sn-2.md) describes the remaining interoperability checks.

## Build

Use CMake 3.18+, C++17, Python 3 and wolfSSL 5.9.4 with DTLS 1.3, DTLS MTU,
IP SAN verification and the desired groups enabled. The [Linux build](.github/workflows/linux.yml)
shows the tested configure options. CMake fetches the pinned Paho sources.
For an offline build, pass `-DPAHO_SOURCE_DIR=/path/to/paho.mqtt-sn.embedded-c`.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/wolfssl/prefix
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Run

Start a gateway and broker first. Match the gateway's port and certificate
identity. Use a distinct client ID per concurrent session.

```sh
export MQTT_WOLFSSL_GROUPS=ML_KEM_768
BENCH_MESSAGES=10 timeout 30 build/bin/sn-pub -i sensor -h 127.0.0.1 -p 10000 -t -A ca.pem -q 1
timeout 30 build/bin/sn-sub -i monitor -h 127.0.0.1 -p 10000 -t -A ca.pem
```

Omit both `-t` and `-A` for plain UDP. The caller sets the deadline so the
same timeout policy applies to both clients. Neither retries application requests.

Each session connects with CleanSession and a 60-second keepalive, registers
`wolfMQTT/example/testTopic`, performs the requested operation and sends DISCONNECT.

| Program | Operation ends when |
| --- | --- |
| `sn-pub -q 0` (default) | The write of `test` succeeds. The workflow includes a 1 ms drain before close. |
| `sn-pub -q 1` | A matching PUBACK accepts the publish. |
| `sn-sub` | A matching SUBACK grants QoS 0. The process exits without waiting for a delivery. |

`BENCH_MESSAGES` selects 1–100000 publishes per session. A successful run
prints elapsed seconds from transport setup through close. With `BENCH_DATA_DIR`
set, it appends the value to `time_output.txt` there. Set `BENCH_CLIENT` to
emit the local port and monotonic phase timestamps on stderr. The handshake
markers bracket `wolfSSL_connect`. Both clients use an MTU of 1152 and request
a HelloRetryRequest to match the wolfMQTT control.

## Validation

The loopback tests check complete datagrams, timing markers, rejected replies,
truncated replies and mismatched identifiers. Run the same success fixtures
against the instrumented wolfMQTT control from [the benchmark](https://github.com/qursa-uc3m/libcoap-pqc-bench/tree/final_test).

```sh
python3 tests/wire.py /path/to/pq-mqtt-sn-clients/build/bin Wire.test_publish Wire.test_subscribe
```

The benchmark supplies `-DWOLFSSL_CONTEXT_SOURCE=/path/to/hook.cpp` for the
optional liboqs callback. The hook exports `extern "C" int mqttsn_configure_wolfssl(WOLFSSL_CTX*)`
and returns 1 on success. Experimental groups require a wolfSSL build that
implements the corresponding negotiation and encoding.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).

Copyright (c) 2025-2026 Javier Blanco-Romero (@fj-blanco)<br>
Pervasive Computing Laboratory (PerLab)<br>
Telematic Engineering Department, Universidad Carlos III de Madrid (@perlab-uc3m)
