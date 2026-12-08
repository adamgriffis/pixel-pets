#include "pet_names.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace pet_names {
namespace {

// Short, friendly, max 9 letters so a title still fits the 8 px font.
const char* const kNames[] = {
  "Mochi", "Pip", "Biscuit", "Nova", "Juniper", "Waffles", "Pebble", "Ziggy",
  "Bean", "Pickle", "Noodle", "Peanut", "Maple", "Clover", "Pudding", "Sprout",
  "Taco", "Nugget", "Cookie", "Muffin", "Dumpling", "Pancake", "Toffee", "Sesame",
  "Olive", "Pepper", "Ginger", "Nutmeg", "Cocoa", "Marble", "Button", "Bubbles",
  "Sunny", "Comet", "Pixel", "Rocket", "Twinkle", "Sparky", "Dash", "Echo",
  "Ember", "Flint", "Frost", "Hazel", "Indigo", "Jasper", "Kiwi", "Lemon",
  "Lulu", "Mango", "Miso", "Nacho", "Oreo", "Paprika", "Quinn", "Rosie",
  "Sage", "Sky", "Tango", "Truffle", "Velvet", "Willow", "Yuki", "Zuzu",
  "Acorn", "Banjo", "Blossom", "Bramble", "Bubba", "Cricket", "Daisy", "Dottie",
  "Fig", "Fudge", "Gumdrop", "Honey", "Jelly", "Jinx", "Kip", "Lolly",
  "Marbles", "Nimbus", "Nibbles", "Oatmeal", "Pogo", "Poppy", "Puddle", "Quill",
  "Ripple", "Rusty", "Scout", "Skipper", "Snickers", "Socks", "Sparkle", "Sprinkles",
  "Squeak", "Sugar", "Tater", "Tinker", "Toast", "Tofu", "Turnip", "Wiggles",
  "Wren", "Yoyo", "Zephyr", "Aspen", "Basil", "Birch", "Cedar", "Chai",
  "Cinder", "Cloud", "Coco", "Crumble", "Domino", "Dusty", "Ferny", "Fizz",
  "Flicker", "Gizmo", "Gus", "Hopper", "Iggy", "Jazz", "Juno", "Kobe",
  "Lark", "Lucky", "Luna", "Mittens", "Moss", "Nori", "Nutty", "Orbit",
  "Otis", "Patch", "Peaches", "PipPip", "Plum", "Pocket", "Puffin", "Rascal",
  "Reed", "Ruby", "Saffron", "Scruffy", "Shadow", "Smudge", "Snowball", "Sorbet",
  "Spud", "Starla", "Stormy", "Summit", "Taffy", "Thistle", "Tumble", "Twig",
  "Vanilla", "Waffle", "Whisper", "Wobble", "Yam", "Zoom", "Arlo", "Bingo",
  "Bonnie", "Boots", "Brownie", "Cupcake", "Dot", "Elfie", "Fable", "Freckles",
  "Goober", "Huckle", "Inky", "Jellybean", "Kibble", "Mallow", "Meadow", "Merlin",
  "Mopsy", "Nemo", "Pebbles", "Pippin", "Quincy", "Rolo", "Rufus", "Scamp",
  "Skittles", "Sundae", "Tiki", "Tiny", "Tulip", "Wally", "Waldo", "Zippy",
};
constexpr int kCount = sizeof(kNames) / sizeof(kNames[0]);

const char* const kTitles[] = {"Sir", "Lady", "Captain", "Little", "Professor"};

uint32_t mix(uint32_t v) {
  v ^= v >> 16; v *= 0x7feb352dU; v ^= v >> 15; v *= 0x846ca68bU; v ^= v >> 16;
  return v;
}

bool sameName(const char* a, const char* b) {
  for (; *a && *b; ++a, ++b)
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
  return *a == *b;
}

bool isTaken(const char* n, const char* const* taken, int count) {
  for (int i = 0; i < count; ++i)
    if (taken[i] && sameName(n, taken[i])) return true;
  return false;
}

}  // namespace

int count() { return kCount; }
const char* at(int i) { return i >= 0 && i < kCount ? kNames[i] : ""; }

void pick(uint32_t seed, const char* const* taken, int takenCount, char* out, size_t outLen) {
  const uint32_t h = mix(seed + 0x9e3779b9U);
  const int start = (int)(h % kCount);
  const bool titled = (mix(h) % 20) == 0;
  const char* title = kTitles[mix(h ^ 0x5bd1e995U) % 5];
  char buf[kMaxLen];
  for (int k = 0; k < kCount; ++k) {
    const char* n = kNames[(start + k) % kCount];
    if (titled && strlen(title) + 1 + strlen(n) < kMaxLen) snprintf(buf, sizeof buf, "%s %s", title, n);
    else snprintf(buf, sizeof buf, "%s", n);
    if (!isTaken(buf, taken, takenCount)) { snprintf(out, outLen, "%s", buf); return; }
  }
  snprintf(out, outLen, "%s", kNames[start]);   // every name taken: reuse one
}

}  // namespace pet_names
