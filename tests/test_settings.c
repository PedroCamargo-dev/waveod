/* model/settings.h: the screen the pedal boots on (settings_home_page). */
#include "model/settings.h"
#include "test.h"

void test_settings(void)
{
    struct settings s = { .home_page = SETTINGS_HOME_LAST };

    /* LAST: the page of the mode the pedal was left in */
    CHECK(settings_home_page(&s, 0, 0) == SETTINGS_HOME_PRESET, "left in preset");
    CHECK(settings_home_page(&s, 0, 1) == SETTINGS_HOME_STOMP, "left in stomp");
    CHECK(settings_home_page(&s, 1, 0) == SETTINGS_HOME_SCENES, "left in scenes");
    CHECK(settings_home_page(&s, 1, 1) == SETTINGS_HOME_SCENES, "left in scenes, stomp bit set");

    /* a chosen page ignores what was left */
    for (int i = 0; i < 2; i++) {
        s.home_page = SETTINGS_HOME_PRESET;
        CHECK(settings_home_page(&s, i, i) == SETTINGS_HOME_PRESET, "fixed preset");
        s.home_page = SETTINGS_HOME_STOMP;
        CHECK(settings_home_page(&s, i, i) == SETTINGS_HOME_STOMP, "fixed stomp");
        s.home_page = SETTINGS_HOME_SCENES;
        CHECK(settings_home_page(&s, i, i) == SETTINGS_HOME_SCENES, "fixed scenes");
    }

    /* a value written by another firmware or a damaged record: LAST, never an invalid screen */
    s.home_page = 200;
    CHECK(settings_home_page(&s, 0, 1) == SETTINGS_HOME_STOMP, "unknown value: the last mode");
    CHECK(settings_home_page(&s, 0, 0) == SETTINGS_HOME_PRESET, "unknown value: preset when left there");
}
