#pragma once
// Offline renders of the game's sound (TECH_SPEC 7.7): the same mixer and band, driven by a scripted list of commands, into a
// 16-bit stereo WAV.
//   track    the Track's song through Groove (8 bars), Build (8), Drop (8), Break (4)
//   sfx      every one-shot in the bank's order, a second apart (the order is printed)
//   chain    the song with a four-row burst on a beat and a chain of three on the half beats after
//   danger   the song in danger (the low-pass and the heartbeat), then last call
//   over     the song, then the top's tape stop
//   click    P2's click track (the band's beat alone)
int renderAudio(const char* name, const char* out, float seconds, int track, const char* take);
// Writes 16-bit stereo; false if the file cannot be written.
bool writeWav16(const char* path, const float* stereo, int frames, int rate);
