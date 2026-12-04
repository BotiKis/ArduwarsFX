// Made by tools/mapconv.py. Do not edit.
// Tops in mapTops on the FX chip: building kinds first, then trees and mountains.
// Place in the 48x48 tile picture (y below 0: above it), size, start in mapTops. 2 frames (one per layer), with mask.
struct AWTop { uint8_t x; int8_t y; uint8_t w, h; uint16_t start; };
const AWTop mapTopTable[] PROGMEM = {
  { 16, -14, 20, 32, 0 },
  { 13, 4, 22, 16, 320 },
  { 14, 4, 14, 16, 496 },
  { 13, 4, 22, 16, 608 },
  { 9, 6, 30, 16, 784 },
  { 16, 12, 19, 8, 1024 },
  { 1, -16, 46, 40, 1100 },
  { 9, 6, 30, 16, 2020 },
  { 8, 7, 31, 16, 2260 },
  { 6, 8, 38, 16, 2508 },
  { 29, 16, 17, 8, 2812 },
  { 2, 8, 36, 16, 2880 },
  { 3, 16, 14, 8, 3168 },
  { 12, 8, 34, 16, 3224 },
  { 7, 0, 35, 24, 3496 },
  { 3, 0, 41, 24, 3916 },
};
