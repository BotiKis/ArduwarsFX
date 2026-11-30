#ifndef AWSOUNDS_H
#define AWSOUNDS_H

// Music and beeps on the Arduboy's built-in beeper. See AWSounds.cpp.

// Call once after arduboy.audio.begin().
void soundBegin();

// Call once per screen layer: moves the music on.
void soundStep();

// The music, in the order of the THEME lines in Assets/Music/tunes.txt: the title and menus, a match,
// then per story chapter its scenes and its battles (the battle theme is always the scene theme + 1),
// and the tunes at the end of a match. All loop, the end tunes end on 6 minutes of rest.
enum : uint8_t {
  ThemeMenu, ThemeGame, ThemeScene1, ThemeBattle1, ThemeScene2, ThemeBattle2,
  ThemeScene3, ThemeBattle3, ThemeScene4, ThemeBattle4, ThemeWin, ThemeLose
};
// Does nothing if that theme already plays. Never while an FX read is open.
void playTheme(uint8_t theme);

// Short sounds. They cut into the tune for a moment.
enum : uint8_t { SoundConfirm, SoundBack, SoundHit, SoundDestroyed, SoundThump, SoundCaptured };
void playSound(uint8_t sound);

#endif
