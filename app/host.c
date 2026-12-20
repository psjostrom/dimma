/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 psjostrom */
/* DIMMA in fm1-base's host simulator (host/plat_host.c, which includes app.c and so this): DIMMA's checks for
 * "expect", its commands and what a reboot forgets.
 *
 * DIMMA's checks: playing view piece dirty sixteenths ext level build phase slot leadnote bassnote chordroot parN
 * battery (fm1-base's own: store_writes clocks_out midi_out peak_db_max peak_db_min).
 * Its commands: battery N (the battery read as N, plat.h's plat_battery: -1..4; "battery off" the simulator's own,
 * full); storeold 1 | amb (an older project in the store: an older DIMMA's format, or AMB-1's magic as an FM-1 updated
 * from AMB-1 has). */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "playing"))
        g = en_playing;
    else if (!strcmp(what, "view"))
        g = ui.view;
    else if (!strcmp(what, "piece"))
        g = proj.piece;
    else if (!strcmp(what, "battery"))
        g = batt();
    else if (!strcmp(what, "dirty"))
        g = ui.dirty;
    else if (!strcmp(what, "sixteenths"))
        g = (int)en_bars;
    else if (!strcmp(what, "ext"))
        g = en_ext;
    else if (!strcmp(what, "level"))
        g = (int)(en_level * 100.0f);
    else if (!strcmp(what, "build"))
        g = (int)(en_build * 100.0f);
    else if (!strcmp(what, "phase"))
        g = en_phase;
    else if (!strcmp(what, "slot"))
        g = en_slot;
    else if (!strcmp(what, "leadnote"))
        g = en_lead_note;
    else if (!strcmp(what, "bassnote"))
        g = en_bass_note;
    else if (!strcmp(what, "chordroot"))
        g = en_chord_root;
    else if (!strncmp(what, "par", 3))            /* parN: parameter N (dimma.h P_*) */
        g = proj.par[atoi(what + 3)];
    else
        return 0;
    *got = g;
    return 1;
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "battery")) {
        batt_host = (int8_t)(strcmp(a, "off") ? atoi(a) : -2);
        return 1;
    }
    if (!strcmp(cmd, "storeold")) {
        static project_t o;
        memcpy(&o, &proj, sizeof o);
        if (!strcmp(a, "amb")) {
            o.magic = 0x314F4E45u;                /* AMB-1's "ENO1" */
            o.format = 4u;
        } else
            o.format = 1u;                        /* an older DIMMA */
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    return 0;
}

void app_host_reboot(void) { memset(&proj, 0, sizeof proj); }
