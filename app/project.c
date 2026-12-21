/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 psjostrom */
/* DIMMA project: one flash object (OBJ_PROJ). A project of another format or firmware, or none, gives the defaults.
 * Part of the unity build, after app.h.
 *
 * The moods (their recipes are the engine's, en_piece): each keeps its own settings as you leave it. The player's
 * parameters (the key's root, their own chords, the setup: en_param_global) are kept once and no mood changes them. */
project_t proj;

const char *piece_name(int i) { return en_piece_name(i); }

static void recipe(int i, slot_t *s)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        s->par[p] = en_param_info(p)->def;
    en_piece(i, s->par);
}

static void take(const slot_t *s)                /* a mood's settings into play, the player's kept */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (!en_param_global(p))
            proj.par[p] = s->par[p];
}

static void keep(void)                           /* the mood playing, into its slot */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        proj.slot[proj.piece].par[p] = proj.par[p];
}

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info(i)->def;
    take(&proj.slot[0]);
    proj.leds = 1;
}

static int pars_ok(const int16_t *par)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    return 1;
}

static int project_valid(void)
{
    int i;
    if (proj.magic != PROJ_MAGIC || proj.format != PROJ_FORMAT || proj.piece >= NPIECES || proj.leds > 2u ||
        !pars_ok(proj.par))
        return 0;
    for (i = 0; i < NPIECES; i++)
        if (!pars_ok(proj.slot[i].par))
            return 0;
    return 1;
}

int project_load(void)
{
    int n;
    memset(&proj, 0, sizeof proj);
    n = plat_store_load(OBJ_PROJ, &proj, sizeof proj);
    if (n == (int)sizeof proj && project_valid())
        return 0;
    project_defaults();
    return -1;
}

int project_save(void)
{
    keep();
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj);
}

void project_piece(int i)
{
    keep();
    proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES);
    take(&proj.slot[proj.piece]);
}

void project_piece_reset(void)
{
    slot_t s;
    recipe(proj.piece, &s);
    take(&s);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, proj.par[i]);
}
