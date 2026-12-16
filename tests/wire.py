# SPDX-License-Identifier: GPL-3.0-or-later
"""MQTT-SN 1.2 wire contract shared with the wolfMQTT reference clients."""

import os
import socket
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

BIN = Path(sys.argv.pop(1)).resolve()
TOPIC = b"wolfMQTT/example/testTopic"
CONNECT = (b"\x13\x04\x04\x01\x00<bench-12345-0", bytes.fromhex("03 05 00"))
REGISTER = (
    bytes.fromhex("20 0a 0000 0001") + TOPIC,
    bytes.fromhex("07 0b 0011 0001 00"),
)
SUBSCRIBE = (
    bytes.fromhex("1f 12 00 0002") + TOPIC,
    bytes.fromhex("08 13 00 0011 0002 00"),
)
DISCONNECT = (bytes.fromhex("02 18"), None)


def publish(mid):
    flags = 0x20 if mid else 0
    data = bytes([11, 12, flags, 0, 17, 0, mid]) + b"test"
    reply = bytes([7, 13, 0, 17, 0, mid, 0]) if mid else None
    return data, reply


class Wire(unittest.TestCase):
    def exchange(self, role, qos, requests, bad_reply=None):
        with (
            socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock,
            tempfile.TemporaryDirectory() as tmp,
        ):
            sock.bind(("127.0.0.1", 0))
            sock.settimeout(3)
            args = [
                BIN / ("sn-" + role),
                "-i",
                "bench-12345-0",
                "-h",
                "127.0.0.1",
                "-p",
                str(sock.getsockname()[1]),
            ]
            if role == "pub":
                args.extend(["-q", str(qos)])
            env = dict(
                os.environ,
                BENCH_DATA_DIR=tmp,
                BENCH_CLIENT="0",
                BENCH_MESSAGES=str(len(requests)),
            )
            with subprocess.Popen(
                args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
            ) as proc:
                try:
                    for expected, reply in [CONNECT, REGISTER, *requests, DISCONNECT]:
                        data, peer = sock.recvfrom(1024)
                        self.assertEqual(data, expected)
                        if bad_reply and reply == bad_reply[0]:
                            sock.sendto(bad_reply[1], peer)
                            break
                        if reply:
                            sock.sendto(reply, peer)
                    log = proc.communicate(timeout=3)[0].decode()
                finally:
                    if proc.poll() is None:
                        proc.kill()
            path = Path(tmp) / "time_output.txt"
            if bad_reply:
                self.assertNotEqual(proc.returncode, 0, log)
                self.assertFalse(path.exists())
                self.assertNotIn("BENCH operation", log)
            else:
                self.assertEqual(proc.returncode, 0, log)
                self.assertGreater(float(path.read_text()), 0)
                events = [
                    line.split()[1]
                    for line in log.splitlines()
                    if line.startswith("BENCH ")
                ]
                self.assertEqual(
                    events,
                    ["port", "connect", "connack"]
                    + ["request", "operation"] * len(requests),
                )

    def test_invalid_options(self):
        for args in (["-t"], ["-A", "ca.pem"], ["-q", "2"], ["-i", "x" * 24]):
            with self.subTest(args=args):
                result = subprocess.run(
                    [BIN / "sn-pub", *args], check=False, capture_output=True, timeout=2
                )
                self.assertEqual(result.returncode, 1)
                self.assertFalse(result.stdout)

    def test_subscribe(self):
        self.exchange("sub", 0, [SUBSCRIBE])

    def test_publish(self):
        self.exchange("pub", 0, [publish(0), publish(0)])
        self.exchange("pub", 1, [publish(2), publish(3)])

    def test_rejected_or_mismatched_reply(self):
        for request, invalid in [
            (CONNECT, "030501"),
            (REGISTER, "070b0011000200"),
            (publish(2), "070d0011000201"),
            (publish(2), "070d0011000300"),
            (publish(2), "070d0012000200"),
            (publish(2), "070d0011"),
            (SUBSCRIBE, "0813000011000202"),
        ]:
            with self.subTest(invalid=invalid):
                bad = request[1], bytes.fromhex(invalid)
                if request == SUBSCRIBE:
                    self.exchange("sub", 0, [SUBSCRIBE], bad)
                else:
                    self.exchange("pub", 1, [publish(2)], bad)


if __name__ == "__main__":
    unittest.main()
