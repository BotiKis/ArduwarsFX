#pragma once
// Fog of war, as the side whose turn it is sees it (hot seat). 1 bit per tile, 1 = fogged.
// Fog halves the brightness and keeps the order of the shades. Every other pixel of a fogged tile is
// blanked in layer 0, the pixels between them in layer 1: white turns into a fine checker of dark gray
// and light gray, light gray into light gray and black, dark gray into dark gray and black.
// Blanking one whole layer does not work with 2 layers: without the bright layer, light gray would
// end up darker than dark gray.
// The fogged tiles are filled by screen columns, like the move range: drawTiles in Rules.h.
// Who sees what: computeFog in Rules.h.

uint8_t fogBits[MaxMapSize * MaxMapSize / 8];   // bit r*32 + c

const uint8_t bitOf[8] PROGMEM = { 1, 2, 4, 8, 16, 32, 64, 128 };
// Bit i of a bit array, and setting it. Shared calls (noinline).
static __attribute__((noinline)) bool bitAt(const uint8_t *bits, uint16_t i) { return bits[i >> 3] & pgm_read_byte(bitOf + (i & 7)); }
static __attribute__((noinline)) void setBit(uint8_t *bits, uint16_t i) { bits[i >> 3] |= pgm_read_byte(bitOf + (i & 7)); }
static __attribute__((noinline)) void clearBit(uint8_t *bits, uint16_t i) { bits[i >> 3] &= ~pgm_read_byte(bitOf + (i & 7)); }
// Unit `from` took the place of unit i in a unit list: its bit moves along, its old place is cleared.
static void moveBit(uint8_t *bits, uint8_t i, uint8_t from) {
  clearBit(bits, i);
  if (bitAt(bits, from)) setBit(bits, i);
  clearBit(bits, from);
}
const uint8_t maskFrom[8] PROGMEM = { 0xff, 0xfe, 0xfc, 0xf8, 0xf0, 0xe0, 0xc0, 0x80 };   // from bit i up

// Called a lot per layer: kept small and inline. Off the map counts as fog.
static bool isFog(int8_t c, int8_t r) {
  if (uint8_t(c) >= mapW || uint8_t(r) >= mapH) return true;
  uint8_t i = uint8_t(r << 2) + (uint8_t(c) >> 3);   // at most 127
  return fogBits[i] & pgm_read_byte(bitOf + (uint8_t(c) & 7));
}

// Any tile in the 3x3 tiles behind (c, r) (up the screen) with the given fog state.
static bool behindIs(uint8_t c, uint8_t r, bool fog) {
  for (int8_t dr = -2; dr <= 0; dr++)
    for (int8_t dc = -2; dc <= 0; dc++)
      if ((dr || dc) && isFog(c + dc, r + dr) == fog) return true;
  return false;
}

// The pixels the fog blanks in screen column x of a layer: a checker that sticks to the map.
static uint8_t fogPattern(uint8_t x, uint8_t plane) {
  uint8_t pattern = (x + camX + camY) & 1 ? 0xaa : 0x55;
  return plane ? ~pattern : pattern;
}

// One byte from the FX chip, inline (FX::readPendingUInt8 is a call).
static inline __attribute__((always_inline)) uint8_t fxByte() {
  while (!(SPSR & _BV(SPIF))) {}
  uint8_t v = SPDR;
  SPDR = 0;
  return v;
}
