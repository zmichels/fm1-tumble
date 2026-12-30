#ifndef TUMBLE_VOICES_H
#define TUMBLE_VOICES_H

#ifdef __cplusplus
extern "C" {
#endif

/* Single audio thread, 44100 Hz. Call init once before the first hit.
 * Lanes 0..3 share a polyphonic pool. Sounds 0..15 are independent of lane.
 * Velocity, color and space range from 0 to 1. Render replaces both buffers. */
void voices_init(void);
void voices_hit(int lane, int sound, float velocity, float color);
/* Pitched strike. The root is an absolute MIDI note (24..90). For Reed,
 * third and fifth are absolute MIDI notes (24..100) from the same scale. */
void voices_note(int lane, int sound, float velocity, float color,
                 int midi, int third, int fifth);
void voices_render(float *left, float *right, int n, float space);

#ifdef __cplusplus
}
#endif
#endif
