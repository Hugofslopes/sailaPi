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
unsigned long millis();
void delay(unsigned long);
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

const uint8_t DEVICE_ID = 1;
const uint8_t PEER_ID = 2;

const uint8_t PACKET_TYPE_DATA = 1;
const uint8_t PACKET_TYPE_ACK = 2;

const uint8_t MAX_RETRIES = 3;
const uint16_t ACK_TIMEOUT_MS = 300;

uint8_t nextSeq = 0;
DeviceState selfState;
uint8_t syncMemberIndex = 0;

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
  Serial.println("TX: packet sent");
  return true;
}

bool readRawPacket(Packet &p, uint16_t timeoutMs) {
  // Replace this with your real radio receive call with timeout.
  // Example: if (radio.available()) { radio.read(&p, sizeof(Packet)); return true; }
  (void)p;
  (void)timeoutMs;
  return false;
}

bool waitForAck(uint8_t expectedSeq) {
  unsigned long start = millis();

  while ((millis() - start) < ACK_TIMEOUT_MS) {
    Packet incoming;
    if (!readRawPacket(incoming, 10))
      continue;

    if (!isPacketValid(incoming))
      continue;

    if (incoming.type == PACKET_TYPE_ACK &&
        incoming.seq == expectedSeq &&
        incoming.src == PEER_ID &&
        incoming.dst == DEVICE_ID)
      return true;
  }

  return false;
}

bool sendDataWithAck(const uint8_t *payload, uint8_t len) {
  if (len > 6)
    return false;

  Packet p;
  p.src = DEVICE_ID;
  p.dst = PEER_ID;
  p.type = PACKET_TYPE_DATA;
  p.seq = nextSeq;
  p.len = len;

  for (uint8_t i = 0; i < len; i++) {
    p.payload[i] = payload[i];
  }

  computePacketCrc(p);

  for (uint8_t attempt = 1; attempt <= MAX_RETRIES; attempt++) {
    if (!sendRawPacket(p)) {
      Serial.println("TX: radio send failed");
      continue;
    }

    Serial.print("TX: waiting ACK, attempt ");
    Serial.println(attempt);

    if (waitForAck(nextSeq)) {
      Serial.println("TX: ACK received");
      nextSeq ^= 1;
      return true;
    }

    Serial.println("TX: ACK timeout");
  }

  Serial.println("TX: failed after retries");
  return false;
}

bool sendCaptainTeamSync() {
  if (!selfState.isCaptain || selfState.teamSize == 0)
    return false;

  if (syncMemberIndex >= selfState.teamSize)
    syncMemberIndex = 0;

  uint8_t memberId = selfState.teamMemberIds[syncMemberIndex];
  bool isOnline = selfState.teamMemberOnline[syncMemberIndex];
  uint8_t payload[TEAM_SYNC_PAYLOAD_LEN];

  buildTeamSyncPayload(payload, selfState.teamId, selfState.captainId, selfState.teamSize, memberId, isOnline);

  bool sent = sendDataWithAck(payload, TEAM_SYNC_PAYLOAD_LEN);
  if (sent) {
    Serial.print("TX: sync member id ");
    Serial.println(memberId);
    syncMemberIndex++;
  }

  return sent;
}

void setup() {
  Serial.begin(9600);

  initDeviceState(selfState, DEVICE_ID, 1, 4, DEVICE_ID);
  setTeamMember(selfState, 0, 1, true);
  setTeamMember(selfState, 1, 2, true);
  setTeamMember(selfState, 2, 3, false);
  setTeamMember(selfState, 3, 4, true);
  setPosition(selfState, 12.5f, 8.2f);
  setSpeeds(selfState, 1.4f, 2.0f);
}

void loop() {
  sendCaptainTeamSync();
  delay(1000);
}