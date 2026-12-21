/*
 * The screen of a firmware update the application writes itself (editor/wv_fw_msgs.c): what is going on, how far,
 * and not to turn the pedal off. It is a screen of its own, drawn at once by each call: the other screens, their
 * timers and the controls do not run during an update (what they read from the flash is being written).
 */
#pragma once

enum update_phase { UPDATE_RECEIVING, UPDATE_WRITING, UPDATE_DONE, UPDATE_FAILED };

/* Show it (built at the first call) with `phase` and `percent` of it. */
void update_screen_show(int phase, int percent);

/* Take it away; the caller loads another screen. */
void update_screen_close(void);