// SPDX-License-Identifier: GPL-3.0-or-later
#include "transport.hpp"
#include <MQTTSNPacket.h>
#include <stdexcept>
#include <unistd.h>

static void require(bool valid, const char* message) {
    if (!valid)
        throw std::runtime_error(message);
}

void run(Options& o) {
    Transport transport;
    transport.open(o);
    unsigned char buf[256];
    auto send = [&](int n) { transport.send(buf, n); };
    // These MQTT-SN 1.2 replies all have fixed, short lengths.
    auto receive = [&](int type, int size) {
        int n = transport.receive(buf, sizeof(buf));
        require(n == size && buf[0] == n && buf[1] == type, "unexpected MQTT-SN reply");
    };

    MQTTSNPacket_connectData options = MQTTSNPacket_connectData_initializer;
    options.clientID.cstring = o.id.data();
    options.duration = 60;
    event("connect");
    send(MQTTSNSerialize_connect(buf, sizeof(buf), &options));
    receive(MQTTSN_CONNACK, 3);
    int status;
    require(MQTTSNDeserialize_connack(&status, buf, 3) == 1 && status == 0, "CONNECT rejected");
    event("connack");

    char name[] = "wolfMQTT/example/testTopic";
    MQTTSNString topic = MQTTSNString_initializer;
    topic.cstring = name;
    send(MQTTSNSerialize_register(buf, sizeof(buf), 0, 1, &topic));
    receive(MQTTSN_REGACK, 7);
    unsigned short registered, id;
    unsigned char rc;
    require(MQTTSNDeserialize_regack(&registered, &id, &rc, buf, 7) == 1 && id == 1 && rc == 0 &&
                registered != 0 && registered != 0xffff,
            "invalid REGACK");

    MQTTSN_topicid target{};
    target.type = MQTTSN_TOPIC_TYPE_NORMAL;
    unsigned short ack_topic;
    if (o.publisher) {
        target.data.id = registered;
        unsigned char payload[] = "test";
        for (int i = 0; i < o.messages; ++i) {
            unsigned short packet = o.qos ? 1 + (i + 1) % 65535 : 0;
            event("request");
            send(MQTTSNSerialize_publish(buf, sizeof(buf), 0, o.qos, 0, packet, target, payload,
                                         sizeof(payload) - 1));
            if (o.qos) {
                receive(MQTTSN_PUBACK, 7);
                require(MQTTSNDeserialize_puback(&ack_topic, &id, &rc, buf, 7) == 1 &&
                            id == packet && rc == 0 && ack_topic == registered,
                        "invalid PUBACK");
            }
            event("operation");
        }
    } else {
        target.data.long_ = {name, sizeof(name) - 1};
        event("request");
        send(MQTTSNSerialize_subscribe(buf, sizeof(buf), 0, 0, 2, &target));
        receive(MQTTSN_SUBACK, 8);
        int qos;
        require(MQTTSNDeserialize_suback(&qos, &ack_topic, &id, &rc, buf, 8) == 1 && id == 2 &&
                    rc == 0 && qos == 0 && ack_topic == registered,
                "invalid SUBACK");
        event("operation");
    }
    send(MQTTSNSerialize_disconnect(buf, sizeof(buf), -1));
    if (o.publisher && !o.qos)
        usleep(1000);
}
