#pragma once
// The enemy AI of 1 PLAYER, from Arduwars 1.1 (AWGameAI.cpp): the same scoring, the code rewritten around it.
//
// The AI is simple and greedy. Every unit looks at all tiles it can reach this turn and takes the one with
// the best score: attacking for the most damage, capturing (the enemy HQ most of all), or getting closer to
// its goal along a real route, with cover as a small plus. Then it buys at every free shipyard, airport and
// workshop it owns: units that can fight on land, or that can hit an enemy unit it saw.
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
static __attribute__((noinline)) uint8_t routeAt(uint8_t c, uint8_t r, uint8_t kind, uint8_t b) {
  uint8_t idx = moveClass(kind) * buildingCount + b;
  uint16_t tiles = mapW * mapH, low = uint8_t(tiles) * idx;   // idx * tiles without a 24-bit multiply
  uint16_t high = uint8_t(tiles >> 8) * idx + (low >> 8);
  return gridByte(c, r, mapRoutes + ((uint24_t(high) << 8) | uint8_t(low)));
}

// A story mission with an escort: the escorted unit is player 1's first.
static __attribute__((noinline)) bool isEscort(const AWUnit &e) { return match.goal[0] == GoalEscort && &e == match.units[0]; }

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
// units and ships only within 2 turns: farther ones count less than any building. Ships also go for a shipyard that is
// not theirs, by route: in a straight line they ran into dead ends on the coast. A workshop it can take counts 12 steps closer.
// Infantry skip a building another unit of its own stands on. An enemy on one of its buildings within 2 turns gets 128 more. The escorted unit is always the goal. With no goal it scouts: straight toward the enemy HQ (every second unit: the map center).
// Its own function (noinline), like aiScoreTile: copied into their callers they cost 80 bytes more.
// Ferrying: a soldier that can walk to no building it could take waits for an AIRLIFT or a LANDER (ferry) and boards one in its
// range. A loaded ferry goes to the closest building to take, next to it the soldier gets out onto it.
static uint8_t stranded;   // such soldiers: this turn in the low 4 bits, the turn before in the high ones
static uint8_t role;       // of the selected unit: 1 such a soldier, 2 a ferry with soldiers to carry, 0 all others
static bool isFerry(uint8_t kind) { return kind == Airlift || kind == Lander; }
static __attribute__((noinline)) void aiGoal() {
  AWUnit &u = selected();
  bool loaded = loadOf(selSide, u.c, u.r);
  role = u.kind() < 3 ? 1 : isFerry(u.kind()) && (loaded || stranded) ? 2 : 0;
  uint8_t near = FarAway - 2 * (pgm_read_byte(&unitMove[u.kind()]) + 1), best = 0, enemies = enemyCount();   // near: closeness 2 turns away
  uint8_t count = enemies + buildingCount;
  work.ai.goalC = u.c;
  work.ai.goalR = u.r;
  work.ai.goalB = 255;
  for (uint8_t i = 0; i < count; i++) {
    uint8_t closeness, b, c, r;
    if (i < enemies) {
      AWUnit &e = enemy(i);
      if (role == 2) continue;
      if (hidden(i)) continue;
      c = e.c;
      r = e.r;
      b = buildingAt(c, r);
      if (b == 255) {
        closeness = FarAway - distance(u, e);
        // a land unit or ship hunts by straight distance only nearby: farther off, any building beats it (soldiers waited at the shore of a bay)
        if (uint8_t(u.kind() - FirstPlane) >= FirstShip - FirstPlane && closeness <= near) closeness >>= 2;
      } else {
        closeness = routeAt(u.c, u.r, u.kind(), b);
        if (mine(b) && closeness > near) closeness += 128;
      }
      if (closeness && isEscort(e)) closeness = 255;   // the escort first, if it knows a way
    } else {
      // the enemy HQ, for infantry a building to take, for ships a shipyard
      b = i - enemies;
      readBuilding(b);
      c = bldC;
      r = bldR;
      uint8_t on = unitAt(selSide, c, r), e = unitAt(selSide ^ 1, c, r);
      if (role == 2) {   // loaded: a building to take. Empty: a LANDER goes home to a shipyard
        if (loaded ? mine(b) || on != 255 || (e != 255 && !hidden(e)) : !mine(b) || bldKind != 4) continue;
      } else
      if (mine(b) || (bldKind && u.kind() >= 3 && (bldKind != 4 || u.kind() < FirstShip))) continue;
      if (u.kind() < 3 && on != 255 && on != selUnit) continue;   // another unit of its own is already taking it
      closeness = routeAt(u.c, u.r, u.kind(), b);
      if (closeness) {
        if (role == 1) role = 0;
        if (bldKind == 2) closeness += 12;   // a workshop to take counts 12 steps (4 soldier turns) closer
      }
    }
    if (closeness > best) { best = closeness; work.ai.goalC = c; work.ai.goalR = r; work.ai.goalB = b; }
  }
  if (role == 1) stranded++;
  // An empty AIRLIFT flies to the closest soldier that stands still.
  if (role == 2 && !loaded && u.kind() == Airlift) {
    uint8_t far = 255;
    work.ai.goalB = 255;
    for (uint8_t i = 0; i < match.unitCount[selSide]; i++) {
      AWUnit &o = unitOf(selSide, i);
      uint8_t d = distance(u, o);
      if (o.kind() < 3 && o.fortified && !inside(selSide, i) && d < far) { far = d; best = 1; work.ai.goalC = o.c; work.ai.goalR = o.r; }
    }
  }
  // Scout: no unit in sight and no route (ships, or a map with no buildings): walk straight to the enemy HQ tile, else the map center.
  if (!best) {
    work.ai.goalC = mapW / 2;
    work.ai.goalR = mapH / 2;
    if (!(selUnit & 1) && enemyHQ(selSide) < buildingCount) { work.ai.goalC = bldC; work.ai.goalR = bldR; }   // every second unit: the center
  }
}

// Scores one tile the unit can reach.
static __attribute__((noinline)) void aiScoreTile(uint8_t c, uint8_t r) {
  AWUnit &u = selected();
  uint8_t reach = unitReach(u.kind());
  // a unit it knows about stands there (a hidden enemy's tile looks free)
  uint8_t e = unitAt(selSide ^ 1, c, r);
  if (e != 255 && !hidden(e)) return;
  int16_t score = 0;
  if (unloading && c == u.c && r == u.r) return;   // it gets out, if any tile is free
  if (e == 255 && (c != u.c || r != u.r)) {
    uint8_t o = unitAt(selSide, c, r);
    if (o != 255) {   // only onto a ferry
      if (role != 1 || unloading || !canBoard(o) || unitOf(selSide, o).kind() == Assist) return;
      score = 500;
    }
  }
  // get closer to the goal along a real route (enemy units: straight), prefer cover
  uint8_t closeness = work.ai.goalB == 255 ? FarAway - dist(c, r, work.ai.goalC, work.ai.goalR) : routeAt(c, r, u.kind(), work.ai.goalB);
  uint8_t cover = uint8_t(u.kind() - FirstPlane) < FirstShip - FirstPlane ? 0 : coverAt(c, r);   // planes get no cover
  score += 4 * closeness;
  // Capture, the enemy HQ most of all. New in Arduwars FX: a unit that can not capture stands next to a
  // building that is not the AI's, not on it (in 1.1 a tank parked on the HQ and blocked the infantry),
  // and no unit stays on the AI's own shops (they blocked the buying on ISLANDS). A unit on its own lab stays
  // there: the AI sees the whole map (step 10).
  uint8_t b = buildingAt(c, r);
  if (b != 255 && (!mine(b) ? u.kind() >= 3 : isShop(bldKind))) score -= 16;
  else if (b != 255) score += !mine(b) ? (bldKind ? 200 : 1000) : bldKind == Lab ? 64 : 0;
  // Infantry on a building it can take captures it, an enemy next to it or not (it fought instead), and finishes
  // what it started: leaving the building starts the capture over.
  bool take = b != 255 && !mine(b) && u.kind() < 3;
  if (take && c == startC && r == startR) score += 200;
  // attack (units with reach over 1 only without moving), and how close the nearest enemy it knows is
  uint8_t tileTarget = 255, hit = 0, near = 255;
  uint8_t shot = !unloading && (reach == 1 || (c == startC && r == startR)) ? reach : 0;   // how far it hits from this tile
  for (uint8_t i = 0; i < enemyCount(); i++) {
    AWUnit &e = enemy(i);
    if (hidden(i)) continue;
    uint8_t d = dist(e.c, e.r, c, r);
    if (d < near) near = d;
    if (d > shot || take) continue;
    uint8_t v = aiValue(e);
    if (v > hit) { hit = v; tileTarget = i; }
  }
  // Movement (new in Arduwars FX): with an enemy within 3 tiles cover counts double. No hit from this tile:
  // 4 off within 2 tiles of an enemy (no free hits), and 20 off next to one for a unit with reach over 1.
  score += near <= 3 ? 2 * cover : cover;
  if (hit) score += 100 + 10 * hit;
  else score -= (role == 2 && near <= 10 ? 100 : 0) + (near <= 2 ? 4 : 0) + (reach > 1 && near <= 1 ? 20 : 0);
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
  aiScore();
  // Hold position: the map sets player 2's seen bit (only player 1's units use it). The unit stops holding for good
  // once its plan attacks, else it stays on its tile. reinforce() clears the bit on a release day, see tools/mapconv.py.
  if (u.seen) {
    if (work.ai.target == 255) { aiStay(); aiScore(); }
    else u.seen = 0;
  }
  uint8_t target = work.ai.target, bestC = work.ai.bestC, bestR = work.ai.bestR, carrier = unitAt(selSide, bestC, bestR);
  tracePath(bestC, bestR);
  aiPause();
  // The path follows the AI's knowledge: it may run into a hidden enemy.
  bool ambushed = cutAtAmbush();
  u.moved = 1;   // the walk's end draws it as done
  if (pathLength) {
    if (ambushed || !isFog(startC, startR) || !isFog(bestC, bestR)) {
      aiShow(startC, startR);
      walkPath();
    } else {   // all in the player's fog: no walk to watch
      u.c = bestC;
      u.r = bestR;
      u.fortified = 0;
      setHigh(u);
      if (!unloading) moveCargo(startC, startR);
      refreshMap();
    }
    aiLook();
  }
  if (unloading) {   // out of a carrier: no attack, no capture. It stays inside when it found no tile
    unloading = false;
    if (!pathLength) setBit(match.cargo[selSide], selUnit);
    refreshMap();
    return;
  }
  if (!ambushed && carrier != 255 && carrier != selUnit) {   // it walked onto a ferry
    setBit(match.cargo[selSide], selUnit);
    refreshMap();
    return;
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
  // a ferry next to the building it goes to: the first soldier inside moves next (aiPlay), out onto the building
  uint8_t k = cargoAt(selSide, u.c, u.r, 0);
  if (k != 255 && work.ai.goalB != 255 && dist(u.c, u.r, work.ai.goalC, work.ai.goalR) == 1) {
    clearBit(match.cargo[selSide], k);
    unitOf(selSide, k).moved = 0;
    selUnit = k;
    unloading = true;
    return;
  }
  // it stayed with nothing to attack or capture: a land unit fortifies
  if (!pathLength && u.kind() < FirstPlane) u.fortified = 1;
  if (!pathLength) refreshMap();
}

// What a unit of kind k is worth against the enemy units it saw: the cash one attack on each of them would destroy.
static __attribute__((noinline)) uint16_t shopValue(uint8_t k) {
  AWUnit u;
  u.type = k;
  u.health = FullHealth;
  uint16_t v = 0;
  for (uint8_t i = 0; i < enemyCount(); i++) {
    if (hidden(i)) continue;
    AWUnit &e = enemy(i);
    uint8_t hit = damage(u, e);
    if (hit > e.health) hit = e.health;
    v += hit * pgm_read_byte(&unitPrice[e.kind()]);
  }
  return v;
}

// The AI's turn: its units one by one, then it buys, then it ends the turn.
// Buying: the shipyards first, the airports next, the workshops last, each free shop one unit: the one that is worth the most
// against the enemy units it saw (shopValue). Nothing seen: the cheapest, a ship only when the player can have ships.
// Workshops sell only foot units while these are fewer than 3 or under half the army. One BULWARK for every 6 units.
// A ferry (AIRLIFT, LANDER) when it has none and a soldier is stranded.
// No land unit or plane that has no route to the enemy HQ (but foot units while it has fewer than 3): on ISLANDS it
// filled up on units that could never leave its island.
// With 5 or more ships it buys no ship (it filled its army with them), with 5 or more planes no plane.
// Counted once a turn: several shipyards or airports can go past 5.
// Saving: with 8 or more units and less than 220 (enough for any unit) a coin decides each turn: buy nothing, or buy as usual.
static void aiPlay() {
  selSide = match.side;
  stranded <<= 4;
  for (selUnit = 0; selUnit < match.unitCount[selSide] && !winner;)
    if (selected().moved) selUnit++;
    else {
      aiMove();
      if (!unloading) selUnit = 0;   // a unit may be gone: the last one took its place
    }
  if (winner) return;
  bool yard = false;   // the player can have ships
  uint8_t ferries = 0, planes = 0, ships = 0, infantry = 0, walls = 0, units = match.unitCount[selSide], i;
  for (i = buildingCount; i--;) { readBuilding(i); yard |= bldKind == 4 && ownerOf(i) == uint8_t(2 - selSide); }
  AWUnit *own = &unitOf(selSide, 0);
  for (i = units; i; i--, own++) {
    uint8_t k = own->kind();
    infantry += k < 3;
    ferries += isFerry(k);
    walls += k == Bulwark;
    if (k >= FirstShip) ships++;
    else if (k >= FirstPlane) planes++;
  }
  uint8_t hq = enemyHQ(selSide);
  if (units < 8 || match.money[selSide] >= 220 || nextRandom() & 0x80)
  for (uint8_t top = 4; top > 1; top--) if (top == 2 || (top == 4 ? ships : planes) < 5)   // the building kind of this round: shipyards, airports, workshops
  for (uint8_t b = 0; b < buildingCount && match.unitCount[selSide] < MaxUnits; b++) {
    readBuilding(b);
    if (!mine(b) || bldKind != top || unitOn(bldC, bldR)) continue;
    uint8_t choice = 255;
    bool foot = top == 2 && (infantry < 3 || infantry < units / 2);
    uint16_t best = 0;
    for (uint8_t k = 0; k < KindCount; k++) {
      uint8_t sold = moveClass(k) + 1;   // where it is sold, the building kinds 2 to 4
      if (sold < 2) sold = 2;
      if (sold != top) continue;
      if (!canPay(k) || (foot && k >= 3)) continue;
      if (top < 4 && (k >= 3 || infantry >= 3) && hq < buildingCount && !routeAt(bldC, bldR, k, hq)) continue;   // no enemy HQ: any. Ships have no route to a land HQ
      aiPause();
      uint16_t v = shopValue(k);
      if (k == Bulwark && walls * 6 < units) v = 65535;
      if (isFerry(k) && !ferries && stranded & 15) v = 65535;   // one at a time
      if (v > best || (choice == 255 && !isFerry(k) && (top < 4 || yard))) { best = v; choice = k; }
    }
    if (choice == 255) continue;
    addUnit(selSide, choice, bldC, bldR);
    infantry += choice < 3;
    walls += choice == Bulwark;
    ferries += isFerry(choice);
    aiPause();
  }
  endTurn();   // new units show from the next turn on: a draw list rebuild here would make a layer late
}
