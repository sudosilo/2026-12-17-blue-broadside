// Broadside v1
// Artillery duel for Waveshare ESP32-C6-Touch-LCD-1.47 boards.
// Every board runs this same firmware. The first board on becomes the host,
// the rest join over ESP-NOW broadcast with flood relay (each board repeats
// every message once), so no router, pairing or typing is needed.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_mac.h>
#include <Arduino_GFX_Library.h>
#include "esp_lcd_touch_axs5106l.h"
#include "broadside-v1-net.h"

// ---------------- hardware ----------------
#define PIN_BL 23
#define PIN_TP_SDA 18
#define PIN_TP_SCL 19
#define PIN_TP_RST 20
#define PIN_TP_INT 21

#define SW 172
#define SEA_Y 250
#define SH 320

Arduino_DataBus *bus = new Arduino_HWSPI(15, 14, 1, 2);
Arduino_GFX *panel = new Arduino_ST7789(bus, 22, 0, false, SW, SH, 34, 0, 34, 0);
Arduino_Canvas *cv = new Arduino_Canvas(SW, SH, panel);

static void lcdInit() {
  static const uint8_t ops[] = {
    BEGIN_WRITE, WRITE_COMMAND_8, 0x11, END_WRITE, DELAY, 120,
    BEGIN_WRITE,
    WRITE_C8_D16, 0xDF, 0x98, 0x53,
    WRITE_C8_D8, 0xB2, 0x23,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 4, 0x00, 0x47, 0x00, 0x6F,
    WRITE_COMMAND_8, 0xBB, WRITE_BYTES, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
    WRITE_C8_D16, 0xC0, 0x44, 0xA4,
    WRITE_C8_D8, 0xC1, 0x16,
    WRITE_COMMAND_8, 0xC3, WRITE_BYTES, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
    WRITE_COMMAND_8, 0xC4, WRITE_BYTES, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
    WRITE_COMMAND_8, 0xC8, WRITE_BYTES, 32,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    WRITE_COMMAND_8, 0xD0, WRITE_BYTES, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
    WRITE_C8_D16, 0xD7, 0x00, 0x30,
    WRITE_C8_D8, 0xE6, 0x14,
    WRITE_C8_D8, 0xDE, 0x01,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
    WRITE_COMMAND_8, 0xC1, WRITE_BYTES, 3, 0x14, 0x15, 0xC0,
    WRITE_C8_D16, 0xC2, 0x06, 0x3A,
    WRITE_C8_D16, 0xC4, 0x72, 0x12,
    WRITE_C8_D8, 0xBE, 0x00,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x01, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x35, 0x00,
    WRITE_C8_D8, 0x3A, 0x05,
    WRITE_COMMAND_8, 0x2A, WRITE_BYTES, 4, 0x00, 0x22, 0x00, 0xCD,
    WRITE_COMMAND_8, 0x2B, WRITE_BYTES, 4, 0x00, 0x00, 0x01, 0x3F,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x36, 0x00,
    WRITE_COMMAND_8, 0x21,
    END_WRITE, DELAY, 10,
    BEGIN_WRITE, WRITE_COMMAND_8, 0x29, END_WRITE
  };
  bus->batchOperation(ops, sizeof(ops));
}

// ---------------- colors ----------------
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static const uint8_t PAL[][3] = {
  {242, 59, 59}, {255, 140, 26}, {255, 210, 31}, {46, 200, 74},
  {142, 77, 255}, {255, 95, 176}, {25, 195, 179}, {160, 102, 45}
};
#define NCOL 8
uint16_t colOf(uint8_t i) { i %= NCOL; return rgb(PAL[i][0], PAL[i][1], PAL[i][2]); }
uint16_t tintOf(uint8_t i) { i %= NCOL; return rgb((PAL[i][0] + 255 * 2) / 3, (PAL[i][1] + 255 * 2) / 3, (PAL[i][2] + 255 * 2) / 3); }
uint16_t C_BLUE, C_SKY, C_SEA, C_SEA2, C_WHITE, C_BLACK, C_GREY, C_DARK, C_RED;

// ---------------- protocol ----------------
#define MAGIC 0xB5
#define TTL 4
enum : uint8_t { P_JOIN = 1, P_STATE = 2, P_ROSTER = 3, P_FIRE = 4, P_START = 5 };
enum : uint8_t { PH_LOBBY = 0, PH_AIM = 1, PH_FLIGHT = 2, PH_RESULT = 3, PH_OVER = 4 };

// ---------------- game model ----------------
#define MAXS 64
#define SPACING 100
#define HP_MAX 3
#define HIT_R 16.0f
#define GRAV 60.0f
#define VMAX 175.0f
#define DECK 6.0f
#define TURN_MS 25000
#define RESULT_MS 1800

struct Ship { uint8_t mac[6]; uint8_t color; uint8_t hp; int16_t pos; uint32_t seen; };

Ship ships[MAXS];
int nShips = 0;
uint8_t myMac[6];
uint8_t hostMac[6];

// mirrored state (every board, host included)
uint8_t phase = PH_LOBBY, gameId = 0;
int turn = -1; int8_t wind = 0; uint16_t turnLeft = 0;
uint16_t shotId = 0; int shooter = -1; float shotSx = 0, shotAng = 90, shotPow = 0; int8_t shotWind = 0;
uint32_t flightStart = 0; uint16_t seenShot = 0;
uint16_t resId = 0, seenRes = 0; int resHit = -1, resShooter = -1; float resLand = 0; uint8_t resFlag = 0;

// host-only bookkeeping
enum Role { R_SEARCH, R_CLIENT, R_HOST } role = R_SEARCH;
uint32_t searchUntil = 0, lastStateRx = 0, phaseStart = 0, lastStateTx = 0, lastRosterTx = 0;
uint32_t lockedSince[MAXS];
bool lockedFlag[MAXS];

// local player
uint8_t myColor = 0; bool myLocked = false;
int myIdx = -1;
struct Ghost { float ang, pow; uint8_t flag; };
Ghost ghosts[5]; int nGhost = 0; uint8_t ghostGame = 255;
uint32_t shakeUntil = 0; uint32_t resAt = 0; uint32_t aimStartAt = 0;

// ---------------- radio ----------------
struct RxItem { uint8_t len; uint8_t d[250]; };
QueueHandle_t rxq;
struct Seen { uint8_t o[6]; uint32_t id; };
Seen seen[128]; int seenHead = 0;
struct Pend { uint32_t due; uint8_t len; uint8_t d[250]; bool used; };
Pend pend[12];
uint32_t idBase, idCtr = 0;
const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

bool wasSeen(const uint8_t *o, uint32_t id) {
  for (int i = 0; i < 128; i++) if (seen[i].id == id && memcmp(seen[i].o, o, 6) == 0) return true;
  return false;
}
void markSeen(const uint8_t *o, uint32_t id) {
  memcpy(seen[seenHead].o, o, 6); seen[seenHead].id = id; seenHead = (seenHead + 1) % 128;
}
void onRecv(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len < (int)sizeof(Hdr) || len > 250 || d[0] != MAGIC) return;
  RxItem it; it.len = len; memcpy(it.d, d, len);
  xQueueSend(rxq, &it, 0);
}
void rawSend(const uint8_t *d, int len) { esp_now_send(BCAST, d, len); }

void handle(const uint8_t *d, int len);

void sendPkt(void *p, int len, uint8_t type) {
  Hdr *h = (Hdr *)p;
  h->magic = MAGIC; h->type = type; h->ttl = TTL;
  memcpy(h->origin, myMac, 6); h->id = idBase + (++idCtr);
  markSeen(h->origin, h->id);
  rawSend((uint8_t *)p, len);
  handle((uint8_t *)p, len);  // deliver to self
}
void queueRelay(const uint8_t *d, int len) {
  for (int i = 0; i < 12; i++) if (!pend[i].used) {
    pend[i].used = true; pend[i].len = len; memcpy(pend[i].d, d, len);
    ((Hdr *)pend[i].d)->ttl--;
    pend[i].due = millis() + 3 + (esp_random() % 18);
    return;
  }
}
void pumpRadio() {
  RxItem it;
  while (xQueueReceive(rxq, &it, 0) == pdTRUE) {
    Hdr *h = (Hdr *)it.d;
    if (memcmp(h->origin, myMac, 6) == 0) continue;
    if (wasSeen(h->origin, h->id)) continue;
    markSeen(h->origin, h->id);
    if (h->ttl > 1) queueRelay(it.d, it.len);
    handle(it.d, it.len);
  }
  uint32_t now = millis();
  for (int i = 0; i < 12; i++) if (pend[i].used && (int32_t)(now - pend[i].due) >= 0) {
    rawSend(pend[i].d, pend[i].len); pend[i].used = false;
  }
}

// ---------------- physics ----------------
float flightTime(float ang, float pow) {
  float v = VMAX * pow, vs = v * sinf(ang * DEG_TO_RAD);
  return (vs + sqrtf(vs * vs + 2 * GRAV * DECK)) / GRAV;
}
void shellAt(float sx, float ang, float pow, int8_t w, float t, float &x, float &y) {
  float v = VMAX * pow, a = ang * DEG_TO_RAD;
  x = sx + v * cosf(a) * t + 0.5f * (w * 1.5f) * t * t;
  y = DECK + v * sinf(a) * t - 0.5f * GRAV * t * t;
}

// ---------------- roster helpers ----------------
int findShip(const uint8_t *mac) {
  for (int i = 0; i < nShips; i++) if (memcmp(ships[i].mac, mac, 6) == 0) return i;
  return -1;
}
int aliveColors(int *winner) {
  bool c[NCOL] = {0}; int n = 0;
  for (int i = 0; i < nShips; i++) if (ships[i].hp > 0 && !c[ships[i].color % NCOL]) { c[ships[i].color % NCOL] = true; n++; if (winner) *winner = ships[i].color; }
  return n;
}
int worldMax() { return nShips * SPACING; }

// ---------------- host logic ----------------
void hostBecome(bool fromCache) {
  role = R_HOST; memcpy(hostMac, myMac, 6);
  phaseStart = millis();
  if (!fromCache) { phase = PH_LOBBY; nShips = 0; gameId = esp_random() & 0xFF; }
  else if (phase == PH_FLIGHT || phase == PH_RESULT) { phase = PH_AIM; }
  for (int i = 0; i < nShips; i++) ships[i].seen = millis();
  if (fromCache && phase == PH_AIM && (turn < 0 || turn >= nShips || ships[turn].hp == 0)) hostNextTurn();
}
void hostNextTurn() {
  if (nShips == 0) return;
  int t = turn;
  for (int k = 0; k < nShips; k++) { t = (t + 1) % nShips; if (ships[t].hp > 0) break; }
  turn = t; wind = (int8_t)((int)(esp_random() % 21) - 10);
  phase = PH_AIM; phaseStart = millis();
}
void hostStartGame() {
  // keep locked boards, interleave colors so turns alternate players
  Ship pool[MAXS]; int np = 0;
  for (int i = 0; i < nShips; i++) if (lockedFlag[i]) pool[np++] = ships[i];
  if (np < 2) return;
  Ship ord[MAXS]; int no = 0; bool used[MAXS] = {0};
  int lastC = -1;
  while (no < np) {
    bool placed = false;
    for (int c = 0; c < NCOL && no < np; c++) {
      int cc = (lastC + 1 + c) % NCOL;
      for (int i = 0; i < np; i++) if (!used[i] && pool[i].color == cc) {
        used[i] = true; ord[no++] = pool[i]; lastC = cc; placed = true; break;
      }
      if (placed) break;
    }
    if (!placed) break;
  }
  nShips = no;
  for (int i = 0; i < nShips; i++) { ships[i] = ord[i]; ships[i].hp = HP_MAX; ships[i].pos = i * SPACING + SPACING / 2; lockedFlag[i] = true; }
  gameId++; turn = -1; resId = 0; shotId = 0;
  hostNextTurn();
}
void hostOnJoin(JoinP *p) {
  int i = findShip(p->h.origin);
  if (phase != PH_LOBBY) { if (i >= 0) ships[i].seen = millis(); return; }
  if (i < 0) {
    if (nShips >= MAXS) return;
    i = nShips++; memcpy(ships[i].mac, p->h.origin, 6); ships[i].pos = 0;
  }
  ships[i].color = p->color % NCOL; ships[i].hp = p->locked ? 1 : 0;
  lockedFlag[i] = p->locked; ships[i].seen = millis();
}
void hostOnFire(FireP *p) {
  if (phase != PH_AIM || turn < 0) return;
  if (memcmp(ships[turn].mac, p->h.origin, 6) != 0) return;
  Ship &s = ships[turn];
  int np = s.pos + (p->step > 0 ? 25 : p->step < 0 ? -25 : 0);
  s.pos = constrain(np, 10, worldMax() - 10);
  shotId++; shooter = turn; shotSx = s.pos; shotAng = p->ang10 / 10.0f;
  shotPow = p->pow1000 / 1000.0f; shotWind = wind;
  phase = PH_FLIGHT; phaseStart = millis();
}
void hostResolve() {
  float lx, ly; float T = flightTime(shotAng, shotPow);
  shellAt(shotSx, shotAng, shotPow, shotWind, T, lx, ly);
  int hit = -1; float best = HIT_R;
  for (int i = 0; i < nShips; i++) if (ships[i].hp > 0) {
    float d = fabsf(ships[i].pos - lx); if (d < best) { best = d; hit = i; }
  }
  uint8_t flag = 0;
  if (hit >= 0) { ships[hit].hp--; flag = 3; }
  else {
    // short or long against the nearest enemy in the direction of the shot
    int dir = cosf(shotAng * DEG_TO_RAD) >= 0 ? 1 : -1; float tgt = 1e9;
    for (int i = 0; i < nShips; i++) if (ships[i].hp > 0 && ships[i].color != ships[shooter].color) {
      float d = (ships[i].pos - shotSx) * dir; if (d > 0 && d < tgt) tgt = d;
    }
    if (tgt < 1e8) flag = ((lx - shotSx) * dir < tgt) ? 1 : 2;
  }
  resId++; resLand = lx; resHit = hit; resShooter = shooter; resFlag = flag;
  phase = PH_RESULT; phaseStart = millis();
}
void hostBroadcast() {
  uint32_t now = millis();
  if (now - lastStateTx >= 250) {
    lastStateTx = now;
    StateP s; memset(&s, 0, sizeof(s));
    s.phase = phase; s.nShips = nShips; s.gameId = gameId; s.turn = turn; s.wind = wind;
    s.turnLeft = (phase == PH_AIM) ? (uint16_t)max(0, (int)TURN_MS - (int)(now - phaseStart)) : 0;
    s.shotId = shotId; s.shooter = shooter; s.sx = (int16_t)shotSx; s.ang10 = (int16_t)(shotAng * 10);
    s.pow1000 = (uint16_t)(shotPow * 1000); s.swind = shotWind;
    s.elapsed = (phase == PH_FLIGHT) ? (uint16_t)min((uint32_t)65000, now - phaseStart) : 0;
    s.resId = resId; s.landX = (int16_t)resLand; s.hitIdx = resHit; s.resShooter = resShooter;
    s.resAng10 = (int16_t)(shotAng * 10); s.resPow = (uint16_t)(shotPow * 1000); s.resFlag = resFlag;
    sendPkt(&s, sizeof(s), P_STATE);
  }
  if (now - lastRosterTx >= 600) {
    lastRosterTx = now;
    for (int st = 0; st < max(nShips, 1); st += ROSTER_PAGE) {
      RosterP r; memset(&r, 0, sizeof(r));
      r.gameId = gameId; r.start = st; r.total = nShips; r.count = min(ROSTER_PAGE, nShips - st);
      for (int k = 0; k < r.count; k++) {
        Ship &s = ships[st + k];
        memcpy(r.s[k].mac, s.mac, 6); r.s[k].color = s.color; r.s[k].hp = s.hp; r.s[k].pos = s.pos;
      }
      sendPkt(&r, sizeof(Hdr) + 4 + r.count * sizeof(ShipRec), P_ROSTER);
    }
  }
}
void hostTick() {
  uint32_t now = millis();
  if (phase == PH_LOBBY) {
    for (int i = 0; i < nShips; i++) if (now - ships[i].seen > 5000 && memcmp(ships[i].mac, myMac, 6) != 0) {
      ships[i] = ships[nShips - 1]; lockedFlag[i] = lockedFlag[nShips - 1]; nShips--; i--;
    }
  } else if (phase == PH_AIM) {
    if (now - phaseStart > TURN_MS) hostNextTurn();
  } else if (phase == PH_FLIGHT) {
    if (now - phaseStart >= (uint32_t)(flightTime(shotAng, shotPow) * 1000)) hostResolve();
  } else if (phase == PH_RESULT) {
    if (now - phaseStart > RESULT_MS) {
      if (aliveColors(nullptr) <= 1) { phase = PH_OVER; phaseStart = now; }
      else hostNextTurn();
    }
  }
  hostBroadcast();
}

// ---------------- packet handling ----------------
void handle(const uint8_t *d, int len) {
  Hdr *h = (Hdr *)d;
  switch (h->type) {
    case P_JOIN: if (role == R_HOST && len >= (int)sizeof(JoinP)) hostOnJoin((JoinP *)d); break;
    case P_FIRE: if (role == R_HOST && len >= (int)sizeof(FireP)) hostOnFire((FireP *)d); break;
    case P_START:
      if (role == R_HOST) {
        if (phase == PH_LOBBY) hostStartGame();
        else if (phase == PH_OVER) { phase = PH_LOBBY; phaseStart = millis(); for (int i = 0; i < nShips; i++) ships[i].seen = millis(); }
      }
      break;
    case P_STATE: {
      if (len < (int)sizeof(StateP)) break;
      StateP *s = (StateP *)d;
      bool fromOther = memcmp(h->origin, myMac, 6) != 0;
      if (fromOther) {
        if (role == R_HOST) {
          if (memcmp(h->origin, myMac, 6) < 0) role = R_CLIENT; else break;  // lower MAC keeps the host job
        } else role = R_CLIENT;
        memcpy(hostMac, h->origin, 6);
        lastStateRx = millis();
      }
      if (role == R_HOST && fromOther) break;
      if (!fromOther && role != R_HOST) break;
      phase = s->phase; turn = s->turn; wind = s->wind; turnLeft = s->turnLeft;
      if (fromOther) { gameId = s->gameId; nShips = s->nShips; phaseStart = millis(); }
      if (s->phase == PH_FLIGHT && s->shotId != seenShot) {
        seenShot = s->shotId; shotId = s->shotId; shooter = s->shooter; shotSx = s->sx;
        shotAng = s->ang10 / 10.0f; shotPow = s->pow1000 / 1000.0f; shotWind = s->swind;
        flightStart = millis() - s->elapsed;
      }
      if (s->resId != seenRes && s->resId != 0) {
        seenRes = s->resId; resAt = millis(); resId = s->resId; resHit = s->hitIdx; resLand = s->landX; resShooter = s->resShooter; resFlag = s->resFlag;
        if (ghostGame != s->gameId) { nGhost = 0; ghostGame = s->gameId; }
        if (myIdx >= 0 && resShooter == myIdx) {
          if (nGhost == 5) { for (int i = 1; i < 5; i++) ghosts[i - 1] = ghosts[i]; nGhost = 4; }
          ghosts[nGhost++] = {s->resAng10 / 10.0f, s->resPow / 1000.0f, s->resFlag};
        }
        if (myIdx >= 0 && resHit == myIdx) shakeUntil = millis() + 700;
      }
      if (ghostGame != s->gameId) { nGhost = 0; ghostGame = s->gameId; }
      break;
    }
    case P_ROSTER: {
      if (role == R_HOST) break;
      RosterP *r = (RosterP *)d;
      if (r->start + r->count > MAXS) break;
      nShips = r->total;
      for (int k = 0; k < r->count; k++) {
        Ship &s = ships[r->start + k];
        memcpy(s.mac, r->s[k].mac, 6); s.color = r->s[k].color; s.hp = r->s[k].hp; s.pos = r->s[k].pos;
      }
      break;
    }
  }
}

// ---------------- input ----------------
bool touching = false; uint32_t touchStart = 0, lastTouchSeen = 0;
int tx0 = 0, ty0 = 0, tx = 0, ty = 0;
bool tapEvent = false; uint32_t tapLen = 0;

void readTouch() {
  bsp_touch_read();
  touch_data_t td;
  uint32_t now = millis();
  if (bsp_touch_get_coordinates(&td)) {
    tx = td.coords[0].x; ty = td.coords[0].y;
    if (!touching) { touching = true; touchStart = now; tx0 = tx; ty0 = ty; }
    lastTouchSeen = now;
  } else if (touching && now - lastTouchSeen > 90) {
    touching = false; tapEvent = true; tapLen = lastTouchSeen - touchStart;
  }
}
// aim: the barrel points at your finger, clamped so it never goes flat or straight up
float tiltAngle = 45;
void readTilt() {
  if (!touching) return;
  float dx = tx - SW / 2, dy = (SEA_Y - 14) - ty;
  bool left = dx < 0;
  float a = atan2f(fabsf(dy) < 1 ? 1 : fabsf(dy), fabsf(dx) < 1 ? 1 : fabsf(dx)) * RAD_TO_DEG;
  a = constrain(a, 15.0f, 75.0f);
  tiltAngle = left ? 180.0f - a : a;
}

// ---------------- drawing ----------------
int shakeX() { return millis() < shakeUntil ? (int)(esp_random() % 13) - 6 : 0; }
void thickLine(int x0, int y0, int x1, int y1, int w, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy); if (L < 1) return;
  float nx = -dy / L * w / 2, ny = dx / L * w / 2;
  cv->fillTriangle(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
  cv->fillTriangle(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
  cv->fillCircle(x0, y0, w / 2, c); cv->fillCircle(x1, y1, w / 2, c);
}
void blueBorder(int w) { for (int i = 0; i < w; i++) cv->drawRect(i, i, SW - 2 * i, SH - 2 * i, C_BLUE); }

// ship hull of three segments; segments past hp go dark
void drawShip(int cx, int cy, uint8_t color, int hp, bool facingLeft, float s = 1.0f) {
  int segW = (int)(18 * s), hH = (int)(14 * s);
  int left = cx - (int)(27 * s);
  for (int k = 0; k < 3; k++) {
    uint16_t c = (k < hp) ? colOf(color) : C_DARK;
    cv->fillRect(left + k * segW, cy - hH, segW - 1, hH, c);
  }
  int bowX = facingLeft ? left : left + 3 * segW;
  int dir = facingLeft ? -1 : 1;
  cv->fillTriangle(bowX, cy - hH, bowX, cy, bowX + dir * (int)(10 * s), cy - hH, hp > 0 ? colOf(color) : C_DARK);
  cv->fillRect(cx - (int)(8 * s), cy - hH - (int)(9 * s), (int)(16 * s), (int)(9 * s), C_BLUE);
  cv->drawRect(left, cy - hH, 3 * segW, hH, C_BLACK);
}
void drawSea(int top, float worldLeft) {
  cv->fillRect(0, top, SW, SH - top, C_SEA);
  // wave marks fixed to the world so moving the ship shows
  for (int w = ((int)worldLeft / 20) * 20 - 20; w < worldLeft + 120; w += 20) {
    int px = (int)((w - worldLeft) * (SW / 100.0f));
    cv->fillRect(px, top + 8, 10, 3, C_SEA2);
    cv->fillRect(px + 10, top + 22, 10, 3, C_SEA2);
  }
}
void drawWind(int8_t w) {
  int cx = SW / 2, y = 18, L = abs(w) * 6;
  if (L == 0) { cv->fillCircle(cx, y, 4, C_BLUE); return; }
  int d = w > 0 ? 1 : -1;
  thickLine(cx - d * L / 2, y, cx + d * L / 2, y, 5, C_BLUE);
  cv->fillTriangle(cx + d * (L / 2 + 10), y, cx + d * L / 2, y - 8, cx + d * L / 2, y + 8, C_BLUE);
}

float viewLeft() { return (myIdx >= 0 ? ships[myIdx].pos : 0) - 50.0f; }
int wx(float x) { return (int)((x - viewLeft()) * (SW / 100.0f)); }
int wy(float y) { return SEA_Y - (int)(y * 1.72f); }

void drawShipsInView(int ox) {
  float L = viewLeft();
  for (int i = 0; i < nShips; i++) {
    if (ships[i].pos < L - 20 || ships[i].pos > L + 120) continue;
    bool faceL = ships[i].pos > worldMax() / 2;
    if (ships[i].hp == 0) {
      int x = wx(ships[i].pos) + ox;
      cv->drawRect(x - 27, SEA_Y - 6, 54, 8, C_BLUE);
      continue;
    }
    drawShip(wx(ships[i].pos) + ox, SEA_Y + 4, ships[i].color, ships[i].hp, faceL, 0.9f);
  }
}
void drawShell(uint32_t now) {
  float T = flightTime(shotAng, shotPow);
  float t = (now - flightStart) / 1000.0f;
  if (t < 0 || t > T) return;
  float x, y; shellAt(shotSx, shotAng, shotPow, shotWind, t, x, y);
  // trail
  for (int k = 1; k <= 6; k++) {
    float tt = t - k * 0.06f; if (tt < 0) break;
    float px, py; shellAt(shotSx, shotAng, shotPow, shotWind, tt, px, py);
    int sx = wx(px), sy = wy(py);
    if (sx > -10 && sx < SW + 10 && sy > 0) cv->fillCircle(sx, sy, 2, C_GREY);
  }
  int sx = wx(x), sy = wy(y);
  if (sx < -10 || sx > SW + 10) return;
  if (sy < 30) cv->fillTriangle(sx, 32, sx - 7, 44, sx + 7, 44, C_BLACK);
  else { cv->fillCircle(sx, sy, 6, C_BLACK); cv->fillCircle(sx, sy, 3, C_BLUE); }
}

// ---------------- screens ----------------
uint32_t holdStartPress = 0;

void screenSearch(uint32_t now) {
  cv->fillScreen(C_WHITE);
  int r = 20 + (now / 20) % 50;
  cv->drawCircle(SW / 2, SH / 2, r, C_BLUE); cv->drawCircle(SW / 2, SH / 2, r + 1, C_BLUE);
  cv->fillCircle(SW / 2, SH / 2, 10, C_BLUE);
}

void screenLobby(uint32_t now) {
  cv->fillScreen(colOf(myColor));
  if (myLocked) {
    for (int i = 0; i < 10; i++) cv->drawRect(10 + i, 10 + i, SW - 20 - 2 * i, SH - 20 - 2 * i, C_WHITE);
    blueBorder(10);
    cv->fillCircle(SW / 2, SH / 2 - 20, 30, C_WHITE);
    thickLine(SW / 2 - 14, SH / 2 - 20, SW / 2 - 3, SH / 2 - 8, 7, C_BLUE);
    thickLine(SW / 2 - 3, SH / 2 - 8, SW / 2 + 16, SH / 2 - 34, 7, C_BLUE);
  } else blueBorder(4);
  // every board in the room as a dot, filled once locked
  int n = min(nShips, 24);
  for (int i = 0; i < n; i++) {
    int x = 26 + (i % 6) * 24, y = SH - 70 + (i / 6) * 16;
    cv->fillCircle(x, y, 8, C_WHITE);
    if (ships[i].hp) cv->fillCircle(x, y, 6, colOf(ships[i].color));
    else cv->drawCircle(x, y, 6, colOf(ships[i].color));
  }
  // hold progress bar along the bottom
  if (touching) {
    uint32_t need = myLocked ? 2000 : 900;
    float p = min(1.0f, (now - touchStart) / (float)need);
    cv->fillRect(0, SH - 14, (int)(SW * p), 14, C_BLUE);
  }
}

void screenWait(uint32_t now, int ox) {
  uint8_t tc = (turn >= 0 && turn < nShips) ? ships[turn].color : 0;
  cv->fillScreen(colOf(tc));
  blueBorder(6);
  if (turn >= 0 && turn < nShips && turnLeft > 0) {
    int w = (int)((SW - 24) * (turnLeft / (float)TURN_MS));
    cv->fillRect(12, 14, w, 8, C_WHITE);
  }
  if (myIdx >= 0) {
    cv->fillRoundRect(16, SH - 90, SW - 32, 70, 14, C_WHITE);
    drawShip(SW / 2 + ox, SH - 34, ships[myIdx].color, ships[myIdx].hp, false, 1.0f);
  }
}

void screenScene(uint32_t now, int ox) {
  cv->fillScreen(C_SKY);
  drawWind(phase == PH_FLIGHT ? shotWind : wind);
  drawSea(SEA_Y, viewLeft());
  drawShipsInView(ox);
  if (phase == PH_FLIGHT) drawShell(now);
  if (phase == PH_RESULT && resId) {
    int sx = wx(resLand);
    if (sx > -20 && sx < SW + 20) {
      uint32_t t = now - resAt;
      int h = max(0, 50 - (int)(t / 25));
      uint16_t c = resHit >= 0 ? C_RED : C_WHITE;
      cv->fillTriangle(sx - 10, SEA_Y, sx + 10, SEA_Y, sx, SEA_Y - h, c);
      cv->fillCircle(sx, SEA_Y - h, 6, c);
    }
  }
  blueBorder(3);
}

// my turn
int8_t pendingStep = 0; bool stepUsed = false; bool swiped = false;
bool fireSent = false; uint32_t lastFireTx = 0; FireP lastFire;
uint16_t aimTurnKey = 0xFFFF;

float chargeOf(uint32_t held) {
  float c = fmodf(held / 1600.0f, 2.0f);
  return c <= 1.0f ? c : 2.0f - c;
}
void screenAim(uint32_t now, int ox) {
  Ship &me = ships[myIdx];
  cv->fillScreen(C_SKY);
  if (touching && !swiped) {
    float p = chargeOf(now - touchStart);
    cv->fillRect(0, SEA_Y - (int)(p * (SEA_Y - 40)), SW, (int)(p * (SEA_Y - 40)), tintOf(me.color));
  }
  // flashing frame in my color
  bool flash = ((now / 300) % 2) == 0;
  for (int i = 0; i < 8; i++) cv->drawRect(i, i, SW - 2 * i, SH - 2 * i, flash ? colOf(me.color) : C_BLUE);
  drawWind(wind);
  if (turnLeft > 0) cv->fillRect(12, 30, (int)((SW - 24) * (turnLeft / (float)TURN_MS)), 5, C_BLUE);
  drawSea(SEA_Y, viewLeft());
  int bx = SW / 2 + ox, by = SEA_Y - 14;
  // splash history ladder
  for (int i = 0; i < nGhost; i++) {
    float a = ghosts[i].ang * DEG_TO_RAD; int L = 24 + (int)(ghosts[i].pow * 90);
    int ex = bx + (int)(cosf(a) * L), ey = by - (int)(sinf(a) * L);
    cv->drawLine(bx, by, ex, ey, C_GREY);
    uint16_t dc = ghosts[i].flag == 1 ? C_RED : ghosts[i].flag == 3 ? colOf(3) : C_WHITE;
    cv->fillCircle(ex, ey, 6, C_BLACK); cv->fillCircle(ex, ey, 4, dc);
  }
  drawShipsInView(ox);
  float a = tiltAngle * DEG_TO_RAD;
  thickLine(bx, by, bx + (int)(cosf(a) * 64), by - (int)(sinf(a) * 64), 8, C_BLACK);
  thickLine(bx, by, bx + (int)(cosf(a) * 62), by - (int)(sinf(a) * 62), 4, C_BLUE);
}

void screenSunk() {
  cv->fillScreen(C_GREY);
  int cx = SW / 2, cy = SH / 2;
  for (int i = 0; i < 3; i++) {
    cv->drawLine(cx - 50, cy + i, cx - 8, cy + 18 + i, C_BLUE);
    cv->drawLine(cx - 8, cy + 18 + i, cx + 10, cy - 4 + i, C_BLUE);
    cv->drawLine(cx + 10, cy - 4 + i, cx + 50, cy + 22 + i, C_BLUE);
  }
  cv->drawRect(cx - 52, cy - 30, 104, 64, C_BLUE);
  cv->drawRect(cx - 51, cy - 29, 102, 62, C_BLUE);
}

void screenOver(uint32_t now) {
  int winner = 0; aliveColors(&winner);
  bool iWon = myIdx >= 0 && ships[myIdx].color == winner;
  if (!iWon) { screenSunk(); cv->fillCircle(SW / 2, 60, 22, colOf(winner)); }
  else {
    cv->fillScreen(colOf(winner));
    float spin = now / 900.0f;
    for (int k = 0; k < 12; k++) {
      float a = spin + k * (TWO_PI / 12);
      thickLine(SW / 2, SH / 2, SW / 2 + (int)(cosf(a) * 120), SH / 2 + (int)(sinf(a) * 120), 6, (k % 2) ? C_BLUE : C_WHITE);
    }
    cv->fillCircle(SW / 2, SH / 2, 26, C_WHITE);
    cv->fillCircle(SW / 2, SH / 2, 18, C_BLUE);
  }
  if (touching) cv->fillRect(0, SH - 14, (int)(SW * min(1.0f, (now - touchStart) / 1500.0f)), 14, C_BLUE);
}

// ---------------- setup / loop ----------------
uint32_t lastJoinTx = 0, lastFrame = 0;

void setup() {
  Serial.begin(115200);
  C_BLUE = rgb(30, 107, 255); C_SKY = rgb(234, 244, 255); C_SEA = rgb(61, 139, 255); C_SEA2 = rgb(150, 195, 255);
  C_WHITE = rgb(255, 255, 255); C_BLACK = rgb(20, 20, 30); C_GREY = rgb(170, 176, 186); C_DARK = rgb(70, 74, 84); C_RED = rgb(230, 40, 40);

  panel->begin(); lcdInit();
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  pinMode(PIN_BL, OUTPUT); digitalWrite(PIN_BL, HIGH);

  Wire.begin(PIN_TP_SDA, PIN_TP_SCL); Wire.setClock(400000);
  bsp_touch_init(&Wire, PIN_TP_RST, PIN_TP_INT, 0, SW, SH);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_read_mac(myMac, ESP_MAC_WIFI_STA);
  rxq = xQueueCreate(24, sizeof(RxItem));
  esp_now_init();
  esp_now_register_recv_cb(onRecv);
  esp_now_peer_info_t peer = {}; memcpy(peer.peer_addr, BCAST, 6); peer.channel = 1; peer.encrypt = false;
  esp_now_add_peer(&peer);

  idBase = esp_random() & 0xFFFF0000;
  myColor = myMac[5] % NCOL;
  searchUntil = millis() + 1500 + esp_random() % 1200;
}

void loop() {
  uint32_t now = millis();
  pumpRadio();
  readTouch();
  readTilt();

  if (role == R_SEARCH && now > searchUntil) hostBecome(false);

  // failover: if the host goes quiet, boards take over in MAC order
  if (role == R_CLIENT && nShips > 0) {
    int rank = 0;
    for (int i = 0; i < nShips; i++)
      if (memcmp(ships[i].mac, hostMac, 6) != 0 && memcmp(ships[i].mac, myMac, 6) < 0) rank++;
    if (now - lastStateRx > 4000 + (uint32_t)rank * 2500) {
      int h = findShip(hostMac);
      if (h >= 0 && phase != PH_LOBBY) { ships[h].hp = 0; }
      if (h >= 0 && phase == PH_LOBBY) { ships[h] = ships[nShips - 1]; nShips--; }
      hostBecome(true);
    }
  }

  myIdx = findShip(myMac);

  // join heartbeat
  if (role != R_SEARCH && now - lastJoinTx > (phase == PH_LOBBY ? 700 : 2000)) {
    lastJoinTx = now;
    JoinP j; j.color = myColor; j.locked = myLocked;
    sendPkt(&j, sizeof(j), P_JOIN);
  }

  // ---- input by phase ----
  bool myTurn = (phase == PH_AIM && myIdx >= 0 && turn == myIdx && ships[myIdx].hp > 0);
  uint16_t key = (uint16_t)(gameId << 8) ^ (uint16_t)turn ^ (uint16_t)(shotId << 4);
  if (myTurn && key != aimTurnKey) { aimTurnKey = key; aimStartAt = now; stepUsed = false; fireSent = false; swiped = false; }

  if (phase == PH_LOBBY) {
    if (touching) {
      if (myLocked && now - touchStart > 2000 && !holdStartPress) { holdStartPress = now; StartP sp; sendPkt(&sp, sizeof(sp), P_START); }
      if (!myLocked && now - touchStart > 900) { myLocked = true; lastJoinTx = 0; }
    }
    if (tapEvent) {
      if (tapLen < 500) {
        if (myLocked) myLocked = false; else myColor = (myColor + 1) % NCOL;
        lastJoinTx = 0;
      }
      holdStartPress = 0;
    }
  } else if (phase == PH_OVER) {
    if (touching && now - touchStart > 1500 && !holdStartPress) { holdStartPress = now; StartP sp; sendPkt(&sp, sizeof(sp), P_START); }
    if (tapEvent) holdStartPress = 0;
  } else if (myTurn && !fireSent) {
    if (tapEvent && (int32_t)(touchStart - aimStartAt) < 0) { tapEvent = false; swiped = false; }
    if (tapEvent) {
      if (!swiped) {
        float p = chargeOf(tapLen);
        if (p > 0.05f) {
          lastFire.ang10 = (int16_t)(tiltAngle * 10); lastFire.pow1000 = (uint16_t)(p * 1000); lastFire.step = pendingStep;
          fireSent = true; lastFireTx = 0;
        }
      }
      swiped = false;
    }
  }
  tapEvent = false;
  if (fireSent && myTurn && now - lastFireTx > 200) {
    lastFireTx = now; FireP f = lastFire; sendPkt(&f, sizeof(f), P_FIRE);
  }
  if (!myTurn) pendingStep = 0;

  if (role == R_HOST) hostTick();

  // ---- draw ----
  if (now - lastFrame < 33) return;
  lastFrame = now;
  int ox = shakeX();
  if (role == R_SEARCH) screenSearch(now);
  else if (phase == PH_LOBBY) screenLobby(now);
  else if (phase == PH_OVER) screenOver(now);
  else if (myIdx < 0) screenWait(now, ox);
  else if (ships[myIdx].hp == 0 && phase != PH_FLIGHT && phase != PH_RESULT) screenSunk();
  else if (myTurn && !fireSent) screenAim(now, ox);
  else if (phase == PH_FLIGHT || phase == PH_RESULT) screenScene(now, ox);
  else screenWait(now, ox);
  if (millis() < shakeUntil && ((now / 80) % 2)) cv->fillRect(0, 0, SW, 8, C_RED);
  cv->flush();
}
