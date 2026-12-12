#pragma once
// The enemy AI of 1 PLAYER, from Arduwars 1.1 (AWGameAI.cpp): the same scoring, the code rewritten around it.
//
// The AI is simple and greedy. Every unit looks at all tiles it can reach this turn and takes the one with
// the best score: attacking for the most damage, capturing (the enemy HQ most of all), or getting closer to
// its goal along a real route, with cover as a small plus. Then it buys at every free workshop, airport and
// shipyard it owns: units that can fight on land, or that can hit an enemy unit it saw.
//
// It plays fair: it only knows the enemy units its own units and buildings see (AWUnit::seen, aiLook).
// When it sees none near, it marches on the enemy HQ. It defends its buildings: an enemy unit on one is its
// first target, on the HQ most of all, and units up to 2 turns away come back for it.
//
// Routes: the goal is an enemy unit, a building, or the unit's own tile. Routes to buildings come from the
// FX chip (one route map per building and move class, tools/mapconv.py), and so do routes to an enemy unit
// on a building. Other enemy units are approached by straight distance (no room for a route flood).
//
// Thinking runs in pieces with a layer drawn between them (aiPause), each piece well under the 8.8 ms of
// a layer, so the grays never flicker. The walk, fights and captures are the ones of a human turn.

constexpr uint8_t FarAway = 127;

// One layer of the map between two pieces of thinking.
static void aiPause() {
  drawMap();
  sendLayer();
}

// The AI's view: marks the enemy units it sees now. Seen stays seen for the rest of its turn.
static void aiLook() {
  labCheck();
  for (uint8_t i = 0; i < enemyCount(); i++) { AWUnit &e = enemy(i); e.seen |= seenBy(selSide, e.c, e.r); }
}

// Closeness of tile (c, r) to building b for a unit of `kind`, from the route maps. Move classes: foot, wheels, air, ship.
// Closeness on the goal itself, 127 - route length elsewhere, 0 no way.
static __attribute__((noinline)) uint8_t routeAt(uint8_t kind, uint8_t b, uint8_t c, uint8_t r) {
  uint8_t moveClass = kind < 3 ? 0 : kind < FirstPlane ? 1 : kind < FirstShip ? 2 : 3;
  uint8_t idx = moveClass * buildingCount + b, lo = mapW * mapH, hi = (mapW * mapH) >> 8;   // idx * (mapW * mapH) without a 24-bit multiply
  return gridByte(mapRoutes + (uint24_t(uint16_t(hi * idx)) << 8) + uint16_t(lo * idx), c, r);
}

// A story mission with an escort: the escorted unit is player 1's first.
static bool isEscort(const AWUnit &e) { return match.goal[0] == GoalEscort && &e == &unitOf(0, 0); }

// What attacking enemy e is worth to the selected unit (0: it can not hit it): the damage, plus the target's
// missing health times 4 (a 2 HP unit +32, so the AI keeps hitting the hurt unit, also before a unit on one of
// its buildings, +20), 40 more for a unit on its HQ, 60 more for the escorted unit.
static uint8_t aiValue(AWUnit &e) {
  uint8_t v = damage(selected(), e);
  if (!v) return 0;
  v += 4 * (FullHealth - e.health) + (isEscort(e) ? 60 : 0);
  uint8_t b = buildingAt(e.c, e.r);
  if (b != 255 && mine(b)) v += bldKind ? 20 : 40;
  return v;
}

// The goal: the closest of the enemy units it knows, the enemy HQ, and for infantry the buildings it can
// capture. Buildings, and enemy units standing on one, by route. Other enemy units by straight distance, for land
// units only within 2 turns: farther ones count less than any building.
// Infantry skip a building another unit of its own stands on. An enemy on one of its buildings within 2 turns gets 128 more. The escorted unit is always the goal. With no goal it scouts: straight toward the enemy HQ (every second unit: the map center).
static void aiGoal() {
  AWUnit &u = selected();
  uint8_t twoTurns = 2 * (pgm_read_byte(&unitMove[u.kind()]) + 1), best = 0, enemies = enemyCount();
  work.ai.goalC = u.c;
  work.ai.goalR = u.r;
  work.ai.goalB = 255;
  for (uint8_t i = 0; i < enemies + buildingCount; i++) {
    uint8_t closeness, b, c, r;
    if (i < enemies) {
      AWUnit &e = enemy(i);
      if (hidden(i)) continue;
      c = e.c;
      r = e.r;
      b = buildingAt(c, r);
      closeness = FarAway - distance(u, e);
      // a land unit hunts by straight distance only nearby: farther off, any building beats it (soldiers waited at the shore of a bay)
      if (b == 255 && u.kind() < FirstPlane && closeness <= FarAway - twoTurns) closeness >>= 2;
    } else {
      // the enemy HQ, or for infantry a building to take
      b = i - enemies;
      readBuilding(b);
      c = bldC;
      r = bldR;
      if (mine(b) || (bldKind && u.kind() >= 3)) continue;
      uint8_t on = unitAt(selSide, c, r);
      if (u.kind() < 3 && on != 255 && on != selUnit) continue;   // another unit of its own is already taking it
    }
    if (b != 255) {
      closeness = routeAt(u.kind(), b, u.c, u.r);
      if (i < enemies && mine(b) && closeness > FarAway - twoTurns) closeness += 128;
    }
    if (i < enemies && closeness && isEscort(enemy(i))) closeness = 255;   // the escort first, if it knows a way
    if (closeness > best) { best = closeness; work.ai.goalC = c; work.ai.goalR = r; work.ai.goalB = b; }
  }
  // Scout: no unit in sight and no route (ships, or a map with no buildings): walk straight to the enemy HQ tile, else the map center.
  if (!best) {
    work.ai.goalC = mapW / 2;
    work.ai.goalR = mapH / 2;
    if (!(selUnit & 1) && enemyHQ(selSide) < buildingCount) { work.ai.goalC = bldC; work.ai.goalR = bldR; }   // every second unit: the center
  }
}


// Scores one tile the unit can reach.
static void aiScoreTile(uint8_t c, uint8_t r) {
  AWUnit &u = selected();
  uint8_t reach = unitReach(u.kind());
  // a unit it knows about stands there (a hidden enemy's tile looks free)
  uint8_t e = unitAt(selSide ^ 1, c, r);
  if (e != 255 ? !hidden(e) : (c != u.c || r != u.r) && unitAt(selSide, c, r) != 255) return;
  // get closer to the goal along a real route (enemy units: straight), prefer cover
  uint8_t closeness = work.ai.goalB == 255 ? FarAway - dist(c, r, work.ai.goalC, work.ai.goalR) : routeAt(u.kind(), work.ai.goalB, c, r);
  uint8_t cover = uint8_t(u.kind() - FirstPlane) < FirstShip - FirstPlane ? 0 : coverAt(c, r);   // planes get no cover
  int16_t score = 4 * closeness;
  // Capture, the enemy HQ most of all. New in Arduwars FX: a unit that can not capture stands next to a
  // building that is not the AI's, not on it (in 1.1 a tank parked on the HQ and blocked the infantry),
  // and no unit stays on the AI's own shops (they blocked the buying on ISLANDS). A unit on its own lab stays
  // there: the AI sees the whole map (step 10).
  uint8_t b = buildingAt(c, r);
  if (b != 255 && (!mine(b) ? u.kind() >= 3 : isShop(bldKind))) score -= 16;
  else if (b != 255) score += !mine(b) ? (bldKind ? 200 : 1000) : bldKind == Lab ? 64 : 0;
  // attack (units with reach over 1 only without moving), and how close the nearest enemy it knows is
  uint8_t tileTarget = 255, hit = 0, near = 255;
  bool canShoot = reach == 1 || (c == startC && r == startR);
  for (uint8_t i = 0; i < enemyCount(); i++) {
    AWUnit &e = enemy(i);
    if (hidden(i)) continue;
    uint8_t d = dist(e.c, e.r, c, r);
    if (d < near) near = d;
    if (!canShoot || d > reach) continue;
    uint8_t v = aiValue(e);
    if (v > hit) { hit = v; tileTarget = i; }
  }
  // Movement (new in Arduwars FX): with an enemy within 3 tiles cover counts double. No hit from this tile:
  // 4 off within 2 tiles of an enemy (no free hits), and 20 off next to one for a unit with reach over 1.
  score += near <= 3 ? 2 * cover : cover;
  if (hit) score += 100 + 10 * hit;
  else score -= (near <= 2 ? 4 : 0) + (reach > 1 && near <= 1 ? 20 : 0);
  // a random 0-3 on top only decides between tiles that tie
  score = 4 * score + (nextRandom() >> 6);
  if (score > work.ai.best) { work.ai.best = score; work.ai.bestC = c; work.ai.bestR = r; work.ai.target = tileTarget; }
}

// Scores every tile the unit can reach (rangeBits), a layer after every 6 tiles (about 1.7 ms with 16 enemy
// units). The layer is drawn from here, not from aiScoreTile: the stack would get too deep.
static void aiScore() {
  work.ai.best = -32000;
  work.ai.target = 255;
  uint8_t n = 6;
  uint16_t i = 0;
  for (uint8_t wr = 0; wr < RangeSize; wr++)
    for (uint8_t wc = 0; wc < RangeSize; wc++, i++) {
      if (!bitAt(rangeBits, i)) continue;
      aiScoreTile(rangeC + wc, rangeR + wr);
      if (!--n) { n = 6; aiPause(); }
    }
}

// The camera glides to tile (c, r) when the player can see it.
static void aiShow(uint8_t c, uint8_t r) {
  if (isFog(c, r)) return;
  while (true) {
    int16_t x = camX, y = camY;
    glideTo(c, r);
    if (x == camX && y == camY) return;
    do drawMap(); while (!sendLayer());
  }
}

// Only the tile the unit stands on can be chosen: a held or ambushed unit attacks from where it stands.
static void aiStay() {
  memset(rangeBits, 0, sizeof(rangeBits));
  setBit(rangeBits, uint8_t(selected().r - rangeR) * RangeSize + uint8_t(selected().c - rangeC));
}

// One unit's move: plan in pieces, walk (hidden in the player's fog), then attack, capture or fortify.
static void aiMove() {
  AWUnit &u = selected();
  aiPause();   // the last unit's draw list rebuild and the range flood each get their own layer
  floodRange();
  rangeOn = false;
  aiPause();
  aiGoal();
  aiPause();
  if (u.seen) aiStay();   // hold position: the map sets player 2's seen bit (only player 1's units use it), see tools/mapconv.py
  aiScore();
  uint8_t target = work.ai.target;
  tracePath(work.ai.bestC, work.ai.bestR);
  aiPause();
  // The path follows the AI's knowledge: it may run into a hidden enemy.
  bool ambushed = cutAtAmbush();
  u.moved = 1;   // the walk's end draws it as done
  if (pathLength) {
    if (ambushed || !isFog(startC, startR) || !isFog(work.ai.bestC, work.ai.bestR)) {
      aiShow(startC, startR);
      walkPath();
    } else {   // all in the player's fog: no walk to watch
      u.c = work.ai.bestC;
      u.r = work.ai.bestR;
      u.fortified = 0;
      setHigh(u);
      refreshMap();
    }
    aiLook();
  }
  // Ambushed: the plan is off. It attacks from where it stands (reach 1 only, it has moved), no capture.
  if (ambushed) {
    dialog(TX(LOCA_ambush));
    aiStay();
    aiScore();
    target = work.ai.target;
    aiPause();
  }
  if (target != 255) {
    AWUnit &e = enemy(target);
    aiShow(e.c, e.r);
    fight(target);   // the unit may be gone after this
    return;
  }
  uint8_t b = buildingAt(u.c, u.r);
  if (!ambushed && u.kind() < 3 && b != 255 && !mine(b)) {
    aiShow(u.c, u.r);
    capture(b);
    return;
  }
  // it stayed with nothing to attack or capture: a land unit fortifies
  if (!pathLength && u.kind() < FirstPlane) u.fortified = 1;
  if (!pathLength) refreshMap();
}

// The AI's turn: its units one by one, then it buys at every free shop it owns: the cheapest unit while it
// has fewer than 3 infantry, else the most expensive one that can hit a Soldier (it can fight on land) or an
// enemy unit it saw this turn. Then it ends the turn.
static void aiPlay() {
  selSide = match.side;
  for (selUnit = 0; selUnit < match.unitCount[selSide] && !winner;)
    if (selected().moved) selUnit++;
    else {
      aiMove();
      selUnit = 0;   // a unit may be gone: the last one took its place
    }
  if (winner) return;
  uint8_t infantry = 0;
  uint16_t worth = KindBit;   // one bit per kind, as in attackTable: the Soldier, and every kind it saw
  uint16_t sighted = 0;   // one bit per kind the AI saw
  bool navy = false;   // ships are worth buying once the player has a shipyard or the AI saw a player ship, or one of them can hit a unit it saw
  for (uint8_t b = 0; b < buildingCount; b++) { readBuilding(b); navy |= bldKind == 4 && ownerOf(b) == (selSide ^ 1) + 1; }
  for (uint8_t i = 0; i < enemyCount(); i++)
    if (enemy(i).seen) { sighted |= KindBit >> enemy(i).kind(); navy |= enemy(i).kind() >= FirstShip; }
  worth |= sighted;
  AWUnit *own = &unitOf(selSide, 0);
  for (uint8_t i = match.unitCount[selSide]; i; i--, own++) infantry += own->kind() < 3;
  // New in Arduwars FX: it buys no unit that has no route to the enemy HQ (but infantry while it has fewer than 3). Ships need a player shipyard, a seen player ship, or a seen unit they can hit instead (the "can hit a unit it saw" test is dropped for them while the player has a shipyard).
  // On ISLANDS it filled up on land units that could never leave its island.
  uint8_t hq = enemyHQ(selSide);
  // Saving: with 8 or more units it buys nothing until it has 220, enough for any unit. Then the shipyards buy
  // first, the airports next, the workshops last, shipyards and airports their most expensive unit. top: the
  // building kind of this round, 0 (under 8 units) is one round over all shops in map order.
  uint8_t top = match.unitCount[selSide] < 8 ? 0 : 4;
  if (!top || match.money[selSide] >= 220)
  do for (uint8_t b = 0; b < buildingCount && match.unitCount[selSide] < MaxUnits; b++) {
    readBuilding(b);
    if (!mine(b) || (top ? bldKind != top : !isShop(bldKind)) || unitOn(bldC, bldR)) continue;
    uint8_t choice = 255, choicePrice = 0, first = shopFirst(bldKind);
    for (uint8_t k = first; k < first + shopCount(bldKind); k++) {
      uint8_t price = pgm_read_byte(&unitPrice[k]);
      if (price > match.money[selSide]) continue;
      if (k >= FirstShip ? !(navy || pgm_read_word(&attackTable[k]) & sighted) : !(pgm_read_word(&attackTable[k]) & worth) || (k >= 3 || infantry >= 3) && hq < buildingCount && !routeAt(k, hq, bldC, bldR)) continue;   // no enemy HQ: any. Ships have no route to a land HQ
      if (choice == 255 || ((infantry >= 3 || top > 2) && price > choicePrice)) { choice = k; choicePrice = price; }
    }
    if (choice == 255) continue;
    addUnit(selSide, choice, bldC, bldR);
    infantry += choice < 3;
    aiPause();
  } while (top > 2 && top--);
  endTurn();   // new units show from the next turn on: a draw list rebuild here would make a layer late
}
