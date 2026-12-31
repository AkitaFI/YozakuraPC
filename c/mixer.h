#ifndef YOZAKURA_MIXER_H
#define YOZAKURA_MIXER_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Call device functions from the UI thread. Device 0 opens the OS default.
   The remaining devices are numbered 1 through mix_count(), inclusive. */
int mix_count(void);
void mix_name(int device, char *out, int size);
int mix_open(int device);
void mix_close(void);

/* The caller owns the immutable WAV bytes for the lifetime of the mixer.
   A clip keeps its bus for its lifetime, including while fading out.
   Keep the order in sync with Bus in src/ffi.rs. */
enum MixBus { MUSIC, FX, INTERACTION, UI_SOUND, MENU_VOICE, SCENE_VOICE, AMBIENCE, BUS_COUNT };
void mix_load(int slot, int bus, const unsigned char *data, int len);
void mix_play(int slot);
void mix_stop_voice(void);
void mix_stop_effect(int slot);
void mix_render(int16_t *dst, unsigned frames);
void mix_levels(float master, const float gains[BUS_COUNT], int duck, int range);

#ifdef __cplusplus
}
#endif
#endif
