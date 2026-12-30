// Host input state for the streamer's input display (runtime/overlay.cpp).
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int host_input_last_device(void);
void host_input_mouse_move(float *dx, float *dy);
int host_input_held(int *out, int max);
void host_input_pad_axes(int axes[4]);
void host_input_pad_face_labels(char out[4][8]);
#ifdef __cplusplus
}
#endif
