# MQTT-SN 2.0 readiness

This 17 December 2026 review covers connection setup and acknowledgement
handling on the benchmark path. The reference is the [17 November working
draft announcement](https://groups.oasis-open.org/discussion/mqtt-sn-2-0-draft-november-17th-2026-uploaded)
and the working text at [11db699](https://github.com/oasis-tcs/mqtt/pull/194).
That proposal is still open. The checks below apply to this revision.

The benchmark gateway at [8a7bb20](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/tree/8a7bb20674d48dec1838777bb410ddb86d46bc30)
incorporates [Paho develop at 4c9da82](https://github.com/eclipse-paho/paho.mqtt-sn.embedded-c/tree/4c9da82f6d5ae3abf55777d0fcc432aff1018217).
Paths below refer to its 2.0 tree.

## Findings

* **CONNECT.** The [packet decoder](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/blob/8a7bb20674d48dec1838777bb410ddb86d46bc30/MQTTSN2Packet/src/MQTTSNConnectServer.c#L118-L144)
  reads the packet identifier, version, keep alive and maximum packet size in
  [draft order](https://github.com/icraggs/mqtt/blob/11db6996629f3aada4da40cb6013e1b53e825c59/mqtt-sn-2.0/prose/edit/records/packets/connect.yaml). The bundled [GatewayTester](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/blob/8a7bb20674d48dec1838777bb410ddb86d46bc30/MQTTSN2Gateway/GatewayTester/src/LGwProxy.cpp#L144-L154)
  still emits the [1.2 constants](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/blob/8a7bb20674d48dec1838777bb410ddb86d46bc30/MQTTSN2Gateway/GatewayTester/src/LMqttsnClientApp.h#L215-L252)
  for CONNECT and protocol ID. A successful build of this tester gives no
  evidence of a 2.0 exchange.
* **CONNACK.** [MQTT-SN-2.2-4](https://github.com/icraggs/mqtt/blob/11db6996629f3aada4da40cb6013e1b53e825c59/mqtt-sn-2.0/prose/edit/records/statements/ctrl-pack-format-02-identifier.yaml)
  requires the response to echo the request identifier. The [broker reply handler](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/blob/8a7bb20674d48dec1838777bb410ddb86d46bc30/MQTTSN2Gateway/src/MQTTGWConnectionHandler.cpp#L42-L85)
  zeroes the response structure and only assigns the reason code. The
  [encoder](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/blob/8a7bb20674d48dec1838777bb410ddb86d46bc30/MQTTSN2Packet/src/MQTTSNConnectServer.c#L270-L283) writes that
  zero identifier. A loopback CONNECT with ID 1 produced `06 02 00 00 00 00`.
  The fourth and fifth bytes should be `00 01`. A success-code-only check misses this.
* **Transparent connections.** The same handler maps broker acceptance to
  zero. In the [proposed MQTT-SN-3.2.4-3](https://github.com/icraggs/mqtt/blob/11db6996629f3aada4da40cb6013e1b53e825c59/mqtt-sn-2.0/prose/edit/records/statements/ctrl-pack-catalog-02-connack.yaml),
  transparent success distinguishes MQTT 5.0 (0x1B) from 3.1.1 (0x1C).
  Zero remains valid for non-transparent success. Check the selected mode and
  draft revision before interpreting the result.
* **SUBACK.** The [direct broker path](https://github.com/qursa-uc3m/paho.mqtt-sn.embedded-c.wolfssl-pq/blob/8a7bb20674d48dec1838777bb410ddb86d46bc30/MQTTSN2Gateway/src/MQTTGWSubscribeHandler.cpp#L43-L66)
  passes the broker message ID into SUBACK. Test its correspondence to the
  original request under concurrent subscriptions as required by
  [MQTT-SN-3.7.6-2](https://github.com/icraggs/mqtt/blob/11db6996629f3aada4da40cb6013e1b53e825c59/mqtt-sn-2.0/prose/edit/records/statements/ctrl-pack-catalog-07-subscribe.yaml).

## Criteria for adding a workload

Pin a fresh draft and gateway together. Check CONNECT correlation with two
distinct nonzero identifiers. Exercise alias assignment, QoS 0 and QoS 1
publishes, SUBACK and disconnect with independent wire fixtures and a broker.
Map each measured operation to its 2.0 counterpart before comparing timings.
The 1.2 REGISTER exchange in particular must be accounted for explicitly.
