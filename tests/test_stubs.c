/* model/settings.c and model/globals.c are not in the tests: what model/drum_user.c and model/eq_profile.c
   call of them */
static int touched;
void settings_touch(void) { touched++; }
void globals_touch(void) { touched++; }
