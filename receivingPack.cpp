#include <stdint.h>
#include "device_state.h"

#ifndef ARDUINO
struct SerialStub {
  void begin(unsigned long) {}
  void print(const char *) {}
  void print(char) {}
  void print(uint8_t) {}
  void println(const char *) {}
  void println(uint8_t) {}
  void println() {}
};

static SerialStub Serial;
#endif

struct Packet {
  uint8_t src;
  uint8_t dst;
  uint8_t type;
  uint8_t seq;
  uint8_t len;
  uint8_t payload[6];
  uint8_t crc;
};

uint8_t crc8(const uint8_t *data, uint8_t len);

const uint8_t DEVICE_ID = 2;
const uint8_t PACKET_TYPE_DATA = 1;
const uint8_t PACKET_TYPE_ACK = 2;

bool hasLastSeq = false;
uint8_t lastAcceptedSeq = 0;
DeviceState selfState;

void computePacketCrc(Packet &p) {
  uint8_t buffer[11];
  buffer[0] = p.src;
  buffer[1] = p.dst;
  buffer[2] = p.type;
  buffer[3] = p.seq;
  buffer[4] = p.len;

  for (uint8_t i = 0; i < p.len; i++) {
    buffer[5 + i] = p.payload[i];
  }

  p.crc = crc8(buffer, 5 + p.len);
}

bool isPacketValid(const Packet &p) {
  if (p.len > sizeof(p.payload))
    return false;

  uint8_t buffer[11];
  buffer[0] = p.src;
  buffer[1] = p.dst;
  buffer[2] = p.type;
  buffer[3] = p.seq;
  buffer[4] = p.len;

  for (uint8_t i = 0; i < p.len; i++) {
    buffer[5 + i] = p.payload[i];
  }

  return crc8(buffer, 5 + p.len) == p.crc;
}

bool sendRawPacket(const Packet &p) {
  // Replace this with your real radio send call.
  // Example: radio.write(&p, sizeof(Packet));
  (void)p;
  Serial.println("RX: ACK sent");
  return true;
}

bool readRawPacket(Packet &p, uint16_t timeoutMs) {
  // Replace this with your real radio receive call with timeout.
  (void)p;
  (void)timeoutMs;
  return false;
}

void sendAckFor(const Packet &dataPacket) {
  Packet ack;
  ack.src = DEVICE_ID;
  ack.dst = dataPacket.src;
  ack.type = PACKET_TYPE_ACK;
  ack.seq = dataPacket.seq;
  ack.len = 0;
  computePacketCrc(ack);
  sendRawPacket(ack);
}

void handleIncomingPacket(const Packet &p) {
  if (!isPacketValid(p)) {
    Serial.println("RX: CRC fail");
    return;
  }

  if (p.dst != DEVICE_ID)
    return;

  if (p.type != PACKET_TYPE_DATA)
    return;

  bool isDuplicate = hasLastSeq && (p.seq == lastAcceptedSeq);

  if (!isDuplicate) {
    if (applyTeamSyncPayload(selfState, p.payload, p.len)) {
      Serial.print("RX: team=");
      Serial.print(selfState.teamId);
      Serial.print(" captain=");
      Serial.print(selfState.captainId);
      Serial.print(" myId=");
      Serial.println(selfState.deviceId);
    } else {
      Serial.println("RX: data payload not recognized");
    }

    hasLastSeq = true;
    lastAcceptedSeq = p.seq;
  } else {
    Serial.println("RX: duplicate data, ACK re-send");
  }

  sendAckFor(p);
}

void setup() {
  Serial.begin(9600);

  initDeviceState(selfState, DEVICE_ID, 0, 0, 0);
}

void loop() {
  Packet incoming;
  if (readRawPacket(incoming, 20))
    handleIncomingPacket(incoming);
}