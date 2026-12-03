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

// Map simulator build only (AW_SIM): the player's side plays for the mission goal, as a person would. The
// building to take counts as the enemy HQ, and in DESTROY ALL it hunts enemy units it has not seen yet.
#ifdef AW_SIM
static bool simGoal(uint8_t c, uint8_t r) { return !selSide && match.goal[0] == GoalTake && c == match.goal[1] && r == match.goal[2]; }
#define SIM_HUNT (!selSide && match.goal[0] == GoalDestroy)
#else
#define simGoal(c, r) false
#define SIM_HUNT false
#endif   // closeness on the goal itself, 127 - route length elsewhere, 0 no way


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
static __attribute__((noinline)) uint8_t routeAt(uint8_t kind, uint8_t b, uint8_t c, uint8_t r) {
  uint8_t moveClass = kind < 3 ? 0 : kind < FirstPlane ? 1 : kind < FirstShip ? 2 : 3;
  return gridByte(mapRoutes + uint24_t(moveClass * buildingCount + b) * (mapW * mapH), c, r);
}

// What attacking enemy e is worth to the selected unit (0: it can not hit it): the damage, 5 more when it
// finishes the unit off, 20 more for a unit on one of the AI's buildings, 40 on its HQ.
static uint8_t aiValue(AWUnit &e) {
  uint8_t v = damage(selected(), e);
  if (!v) return 0;
  if (v >= e.health) v += 5;
  uint8_t b = buildingAt(e.c, e.r);
  if (b != 255 && mine(b)) v += bldKind ? 20 : 40;
  return v;
}

// The goal: the closest of the enemy units it knows, the enemy HQ, and for infantry the buildings it can
// capture. Buildings, and enemy units standing on one, by route. Other enemy units by straight distance.
// An enemy on one of its buildings within 2 turns gets 128 more. With no goal the unit keeps its own tile.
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
      if (hidden(i) && !SIM_HUNT) continue;
      c = e.c;
      r = e.r;
      b = buildingAt(c, r);
      closeness = FarAway - distance(u, e);
    } else {
      // the enemy HQ, or for infantry a building to take
      b = i - enemies;
      readBuilding(b);
      c = bldC;
      r = bldR;
      if (mine(b) || (bldKind && !simGoal(c, r) && u.kind() >= 3)) continue;
    }
    if (b != 255) {
      closeness = routeAt(u.kind(), b, u.c, u.r);
      if (i < enemies && mine(b) && closeness > FarAway - twoTurns) closeness += 128;
    }
    if (closeness > best) { best = closeness; work.ai.goalC = c; work.ai.goalR = r; work.ai.goalB = b; }
  }
}


// Scores one tile the unit can reach.
static void aiScoreTile(uint8_t c, uint8_t r) {
  AWUnit &u = selected();
  uint8_t reach = unitReach(u.kind());
  // a unit it knows about stands there (a hidden enemy's tile looks free)
  uint8_t who = unitOn(c, r);
  if (who && (c != u.c || r != u.r) && (who == selSide + 1 || !hidden(unitAt(selSide ^ 1, c, r)))) return;
  // get closer to the goal along a real route (enemy units: straight), prefer cover
  uint8_t closeness = work.ai.goalB == 255 ? FarAway - dist(c, r, work.ai.goalC, work.ai.goalR) : routeAt(u.kind(), work.ai.goalB, c, r);
  int16_t score = 4 * closeness + coverAt(c, r);
  // Capture, the enemy HQ most of all. New in Arduwars FX: a unit that can not capture stands next to a
  // building that is not the AI's, not on it (in 1.1 a tank parked on the HQ and blocked the infantry),
  // and no unit stays on the AI's own shops (they blocked the buying on ISLANDS). A unit on its own lab stays
  // there: the AI sees the whole map (step 10).
  uint8_t b = buildingAt(c, r);
  if (b != 255 && (!mine(b) ? u.kind() >= 3 : isShop(bldKind))) score -= 16;
  else if (b != 255) score += !mine(b) ? (bldKind && !simGoal(c, r) ? 200 : 1000) : bldKind == Lab ? 64 : 0;
  // attack (units with reach over 1 only without moving)
  uint8_t tileTarget = 255, hit = 0;
  for (uint8_t i = 0; (reach == 1 || (c == startC && r == startR)) && i < enemyCount(); i++) {
    AWUnit &e = enemy(i);
    if (hidden(i) || dist(e.c, e.r, c, r) > reach) continue;
    uint8_t v = aiValue(e);
    if (v > hit) { hit = v; tileTarget = i; }
  }
  if (hit) score += 100 + 10 * hit;
  // a random 0-3 on top only decides between tiles that tie
  score = 4 * score + (nextRandom() >> 6);
  if (score > work.ai.best) { work.ai.best = score; work.ai.bestC = c; work.ai.bestR = r; work.ai.target = tileTarget; }
}

// Scores every tile the unit can reach (rangeBits), a layer after every 6 tiles (about 1.7 ms with 16 enemy
// units). The layer is drawn from here, not from aiScoreTile: the stack would get too deep.
static void aiScore() {
  work.ai.best = -32000;
  work.ai.target = 255;
  uint8_t n = 0;
  for (uint16_t i = 0; i < RangeTiles; i++) {
    if (!bitAt(rangeBits, i)) continue;
    aiScoreTile(rangeC + i % RangeSize, rangeR + i / RangeSize);
    if (++n % 6 == 0) aiPause();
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
    memset(rangeBits, 0, sizeof(rangeBits));
    uint16_t i = uint8_t(u.r - rangeR) * RangeSize + uint8_t(u.c - rangeC);
    setBit(rangeBits, i);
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
  for (uint8_t i = 0; i < enemyCount(); i++)
    if (enemy(i).seen) worth |= KindBit >> enemy(i).kind();
  AWUnit *own = &unitOf(selSide, 0);
  for (uint8_t i = match.unitCount[selSide]; i; i--, own++) infantry += own->kind() < 3;
  // New in Arduwars FX: it buys no unit that has no route to the enemy HQ (but infantry while it has fewer than 3).
  // On ISLANDS it filled up on land units that could never leave its island.
  uint8_t hq = enemyHQ(selSide);
  for (uint8_t b = 0; b < buildingCount && match.unitCount[selSide] < MaxUnits; b++) {
    readBuilding(b);
    if (!mine(b) || !isShop(bldKind) || unitOn(bldC, bldR)) continue;
    uint8_t choice = 255, choicePrice = 0, first = shopFirst(bldKind);
    for (uint8_t k = first; k < first + shopCount(bldKind); k++) {
      uint8_t price = pgm_read_byte(&unitPrice[k]);
      if (price > match.money[selSide] || !(pgm_read_word(&attackTable[k]) & worth)) continue;
      if ((k >= 3 || infantry >= 3) && hq < buildingCount && !routeAt(k, hq, bldC, bldR)) continue;   // no enemy HQ: any
      if (choice == 255 || (infantry >= 3 && price > choicePrice)) { choice = k; choicePrice = price; }
    }
    if (choice == 255) continue;
    addUnit(selSide, choice, bldC, bldR);
    infantry += choice < 3;
    aiPause();
  }
  endTurn();   // new units show from the next turn on: a draw list rebuild here would make a layer late
}
