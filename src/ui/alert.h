/*
 * A message on top of every screen that stays until it is answered (the original's "CAUTION!" screen 0x0F): a
 * title, the text and OK in a box over the dimmed screen. While it is shown it takes every control event; any
 * button press or a tap anywhere closes it. A note (something done on purpose, or a choice to think about) is
 * a grey box; a problem (a fault, the overclock taken away) is amber with a warning sign.
 */
#pragma once

#include "input/input.h"

enum alert_kind { ALERT_NOTE, ALERT_PROBLEM };

void alert_show(enum alert_kind kind, const char *title, const char *text);
int alert_shown(void);

/* Something else was put on the top layer (a notice): the alert stays above it. */
void alert_keep_on_top(void);

/* Give a control event to the alert; 1 = taken (always while it is shown). */
int alert_input(const struct input_event *ev);
