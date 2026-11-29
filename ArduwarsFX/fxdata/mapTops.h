// Made by tools/mapconv.py. Do not edit.
// Tops in mapTops on the FX chip: building kinds first, then trees and mountains.
// Place in the 48x48 tile picture (y below 0: above it), size, start in mapTops. 2 frames (one per layer), with mask.
struct AWTop { uint8_t x; int8_t y; uint8_t w, h; uint16_t start; };
const AWTop mapTopTable[] PROGMEM = {
  { 16, -14, 20, 32, 0 },
  { 13, 4, 22, 16, 320 },
  { 13, 4, 22, 16, 496 },
  { 13, 4, 22, 16, 672 },
  { 8, 7, 32, 16, 848 },
  { 13, 4, 23, 16, 1104 },
  { 13, -4, 22, 24, 1288 },
  { 1, -16, 46, 40, 1552 },
  { 8, 7, 31, 16, 2472 },
  { 10, 6, 22, 16, 2720 },
  { 35, 16, 11, 8, 2896 },
  { 2, 8, 32, 16, 2940 },
  { 3, 16, 9, 8, 3196 },
  { 17, 8, 29, 16, 3232 },
};
