// Made by tools/mapconv.py. Do not edit.
// Tops in mapTops on the FX chip: building kinds first, then trees and mountains.
// Place in the 48x48 tile picture (y below 0: above it), size, start in mapTops. 2 frames (one per layer), with mask.
struct AWTop { uint8_t x; int8_t y; uint8_t w, h; uint16_t start; };
const AWTop mapTopTable[] PROGMEM = {
  { 16, -14, 20, 32, 0 },
  { 13, 4, 22, 16, 320 },
  { 13, 4, 22, 16, 496 },
  { 13, 4, 22, 16, 672 },
  { 11, 6, 28, 16, 848 },
  { 13, 4, 23, 16, 1072 },
  { 1, -16, 46, 40, 1256 },
  { 9, 6, 28, 16, 2176 },
  { 8, 7, 31, 16, 2400 },
  { 10, 6, 22, 16, 2648 },
  { 29, 16, 17, 8, 2824 },
  { 2, 8, 36, 16, 2892 },
  { 3, 16, 14, 8, 3180 },
  { 12, 8, 34, 16, 3236 },
};
