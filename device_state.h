#ifndef DEVICE_STATE_H
#define DEVICE_STATE_H

#include <stdint.h>

const uint8_t MAX_TEAM_MEMBERS = 16;
const uint8_t TEAM_SYNC_KIND = 1;
const uint8_t TEAM_SYNC_PAYLOAD_LEN = 6;

struct DeviceState {
  uint8_t deviceId;
  uint8_t teamId;
  uint8_t captainId;
  bool isCaptain;
  uint8_t teamSize;
  float posX;
  float posY;
  uint8_t teamMemberIds[MAX_TEAM_MEMBERS];
  bool teamMemberOnline[MAX_TEAM_MEMBERS];
  float currentSpeed;
  float targetSpeed;
};

inline void initDeviceState(DeviceState &state, uint8_t id, uint8_t teamId, uint8_t size, uint8_t captainId) {
  state.deviceId = id;
  state.teamId = teamId;
  state.captainId = captainId;
  state.isCaptain = (id == captainId);
  state.teamSize = (size > MAX_TEAM_MEMBERS) ? MAX_TEAM_MEMBERS : size;
  state.posX = 0.0f;
  state.posY = 0.0f;
  state.currentSpeed = 0.0f;
  state.targetSpeed = 0.0f;

  for (uint8_t i = 0; i < MAX_TEAM_MEMBERS; i++) {
    state.teamMemberIds[i] = 0;
    state.teamMemberOnline[i] = false;
  }
}

inline void setTeamMember(DeviceState &state, uint8_t index, uint8_t memberId, bool isOnline) {
  if (index >= state.teamSize)
    return;

  state.teamMemberIds[index] = memberId;
  state.teamMemberOnline[index] = isOnline;
}

inline void setPosition(DeviceState &state, float x, float y) {
  state.posX = x;
  state.posY = y;
}

inline void setSpeeds(DeviceState &state, float current, float target) {
  state.currentSpeed = current;
  state.targetSpeed = target;
}

inline int8_t findTeamMemberIndex(const DeviceState &state, uint8_t memberId) {
  for (uint8_t i = 0; i < state.teamSize; i++) {
    if (state.teamMemberIds[i] == memberId)
      return (int8_t)i;
  }
  return -1;
}

inline void upsertTeamMember(DeviceState &state, uint8_t memberId, bool isOnline) {
  int8_t index = findTeamMemberIndex(state, memberId);
  if (index >= 0) {
    state.teamMemberOnline[(uint8_t)index] = isOnline;
    return;
  }

  if (state.teamSize >= MAX_TEAM_MEMBERS)
    return;

  state.teamMemberIds[state.teamSize] = memberId;
  state.teamMemberOnline[state.teamSize] = isOnline;
  state.teamSize++;
}

inline void buildTeamSyncPayload(uint8_t payload[TEAM_SYNC_PAYLOAD_LEN], uint8_t teamId, uint8_t captainId, uint8_t teamSize, uint8_t memberId, bool isOnline) {
  payload[0] = TEAM_SYNC_KIND;
  payload[1] = teamId;
  payload[2] = captainId;
  payload[3] = memberId;
  payload[4] = isOnline ? 1 : 0;
  payload[5] = teamSize;
}

inline bool parseTeamSyncPayload(const uint8_t *payload, uint8_t len, uint8_t &teamId, uint8_t &captainId, uint8_t &memberId, bool &isOnline, uint8_t &teamSize) {
  if (len != TEAM_SYNC_PAYLOAD_LEN || payload[0] != TEAM_SYNC_KIND)
    return false;

  teamId = payload[1];
  captainId = payload[2];
  memberId = payload[3];
  isOnline = (payload[4] != 0);
  teamSize = payload[5];
  if (teamSize > MAX_TEAM_MEMBERS)
    teamSize = MAX_TEAM_MEMBERS;
  return true;
}

inline bool applyTeamSyncPayload(DeviceState &state, const uint8_t *payload, uint8_t len) {
  uint8_t teamId = 0;
  uint8_t captainId = 0;
  uint8_t memberId = 0;
  bool isOnline = false;
  uint8_t teamSize = 0;

  if (!parseTeamSyncPayload(payload, len, teamId, captainId, memberId, isOnline, teamSize))
    return false;

  state.teamId = teamId;
  state.captainId = captainId;
  state.isCaptain = (state.deviceId == captainId);
  if (state.teamSize > teamSize)
    state.teamSize = teamSize;

  upsertTeamMember(state, memberId, isOnline);
  return true;
}

#endif