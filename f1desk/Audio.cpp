/* ============================================================================
 *  Audio - stub. The ESP32-S3-Touch-LCD-7 has no speaker, so every sound call
 *  in the original code becomes a no-op. Kept so Notify and WebConfig compile
 *  unchanged; the sound API can be removed entirely later.
 * ========================================================================== */
#include "Audio.h"

static uint8_t s_volume = 0;

bool        audioBegin()                    { return false; }
void        audioPlay(SoundEvent event)     { (void)event; }
bool        audioReady()                    { return false; }
void        audioSetVolume(uint8_t percent) { s_volume = percent; }
uint8_t     audioGetVolume()                { return s_volume; }
const char *audioStatus()                   { return "no speaker on this board"; }
