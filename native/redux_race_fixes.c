/* redux_race_fixes.c - native C hooks for NFSMWRaceFixes:
 * Quick Race Mode Select menu hook plus Token Pickup / Cashgrab / Challenge
 * mode icon and label hashes. */
#include "redux_config.h"

#include <stdio.h>

void native_0058fea0(X86 *c);
void native_0056e090(X86 *c);
void native_0056e010(X86 *c);

/* QuickRaceModeSelectMenu constructor/init (thiscall, ret 0).
 * Vanilla fills 11 x 0x18-byte mode records starting at ECX + 0x20. */
void native_0058fea0(X86 *c) {
    uint32_t self = c->r[R_ECX];
    fn_0058fea0(c);

    const ReduxConfig *cfg = redux_config_get();
    if (!cfg->rf_mode_select_hook || self == 0u || self + 0x20u + 11u * 0x18u >= GUEST_SIZE)
        return;

    for (int i = 0; i < REDUX_RF_MODE_COUNT; ++i) {
        uint32_t rec = self + 0x20u + (uint32_t)i * 0x18u;
        int show = cfg->rf_modes[i].show_in_menu;
        if (i <= 5) {
            if (!show)
                wr8(rec, 0u);
        } else {
            wr8(rec, show ? 1u : 0u);
        }
    }
}

/* Mode icon texture hash (stdcall, ret 0x4). */
void native_0056e090(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t mode = rd32(esp + 4u);
    uint32_t hash = 0u;
    int handled = 0;

    if (mode == 6u) {
        hash = 0x97c5b6a0u; /* Token Pickup */
        handled = 1;
    } else if (mode == 7u) {
        hash = 0xce985a7au; /* Cashgrab */
        handled = 1;
    } else if (mode == 8u) {
        hash = 0x9a962438u; /* Challenge */
        handled = 1;
    } else if (mode > 10u) {
        hash = 0u;
        handled = 1;
    }

    if (handled) {
        c->r[R_EAX] = hash;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 8u;
        return;
    }
    fn_0056e090(c);
}

/* Mode label string hash (stdcall, ret 0x4). */
void native_0056e010(X86 *c) {
    uint32_t esp = c->r[R_ESP];
    uint32_t mode = rd32(esp + 4u);
    uint32_t hash = 0u;
    int handled = 0;

    if (mode == 6u) {
        hash = 0x634ba8dau; /* Token Pickup */
        handled = 1;
    } else if (mode == 7u) {
        hash = 0x0d0c9448u; /* Cashgrab */
        handled = 1;
    } else if (mode == 8u) {
        hash = 0x213cc8d1u; /* Challenge */
        handled = 1;
    }

    if (handled) {
        c->r[R_EAX] = hash;
        c->eip = rd32(esp);
        c->r[R_ESP] = esp + 8u;
        return;
    }
    fn_0056e010(c);
}

void redux_race_fixes_apply_startup(void) {
    const ReduxConfig *cfg = redux_config_get();
    int shown = 0;
    for (int i = 0; i < REDUX_RF_MODE_COUNT; ++i) {
        if (cfg->rf_modes[i].show_in_menu)
            ++shown;
    }
    fprintf(stderr,
            "[redux] RaceFixes active: ModeMenu=%d TrackOpts=%d ChallengeFixes=%d LANFixes=%d "
            "ModesShown=%d/%d PursuitCond=%d..%d\n",
            cfg->rf_mode_select_hook, cfg->rf_track_options_hook, cfg->rf_challenge_series_fixes,
            cfg->rf_lan_fixes, shown, REDUX_RF_MODE_COUNT, cfg->rf_min_pursuit_cond,
            cfg->rf_max_pursuit_cond);
}
