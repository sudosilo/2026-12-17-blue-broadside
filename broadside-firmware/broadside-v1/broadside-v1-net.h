#pragma once
#include <stdint.h>
struct __attribute__((packed)) Hdr { uint8_t magic, type, ttl; uint8_t origin[6]; uint32_t id; };
struct __attribute__((packed)) JoinP { Hdr h; uint8_t color; uint8_t locked; };
struct __attribute__((packed)) ShipRec { uint8_t mac[6]; uint8_t color; uint8_t hp; int16_t pos; };
#define ROSTER_PAGE 20
struct __attribute__((packed)) RosterP { Hdr h; uint8_t gameId, start, count, total; ShipRec s[ROSTER_PAGE]; };
struct __attribute__((packed)) StateP {
  Hdr h;
  uint8_t phase, nShips, gameId; int16_t turn; int8_t wind; uint16_t turnLeft;
  uint16_t shotId; int16_t shooter, sx, ang10; uint16_t pow1000; int8_t swind; uint16_t elapsed;
  uint16_t resId; int16_t landX, hitIdx, resShooter, resAng10; uint16_t resPow; uint8_t resFlag;
};
struct __attribute__((packed)) FireP { Hdr h; int16_t ang10; uint16_t pow1000; int8_t step; };
struct __attribute__((packed)) StartP { Hdr h; };

