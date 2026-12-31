#ifndef YOZAKURA_MIXER_H
#define YOZAKURA_MIXER_H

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
   0: looping score; 1..6: concurrent UI effects; 7..79: spoken lines. */
void mix_load(int slot, const unsigned char *data, int len);
void mix_play(int slot);
void mix_stop_voice(void);
void mix_levels(float master, float music, float fx, float voice, int duck, int range);

#ifdef __cplusplus
}
#endif
#endif
