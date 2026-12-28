// Junction estimate of the class E transistors, see paheat.h.
// SPDX-License-Identifier: MIT
#include "paheat.h"

#include <math.h>

#include "boards.h"
#include "util.h"

void paheat_reset(paheat *h) {
    for (int i = 0; i < 3; i++)
        h->lp[i] = 0.0f;
}

void paheat_step(paheat *h, float p_w, float dt_s) {
    for (int i = 0; i < 3; i++) {
        float a = 1.0f - expf(-dt_s / g_brd->lim->tau_s[i]);
        h->lp[i] += a * (p_w - h->lp[i]);
    }
}

float paheat_rise(const paheat *h) {
    float k = 0.0f;
    for (int i = 0; i < 3; i++)
        k += g_brd->lim->k_per_w[i] * h->lp[i];
    return k;
}

float paheat_tj(const paheat *h, float t_sensor_c) {
    return t_sensor_c + paheat_rise(h);
}

// Bilinear in frequency (clamped to the band) and SWR; above SWR 3 the row of an open or shorted line.
static float table(const float tab[LIM_NF][LIM_NSWR], const float *fs, float f_mhz, float swr) {
    float row[LIM_NF];
    for (int k = 0; k < LIM_NF; k++) {
        if (swr > 3.0f)
            row[k] = tab[k][LIM_NSWR - 1];
        else
            row[k] = osw_interp(lim_swr, tab[k], LIM_NSWR - 1, swr);
    }
    return osw_interp(fs, row, LIM_NF, f_mhz);
}

float paheat_loss_w(osw_bank bank, float f_mhz, float swr, float venv_ms) {
    if (bank < 0 || bank >= OSW_BANK_COUNT || !(venv_ms > 0.0f))
        return 0.0f;
    const lim_band *b = &g_brd->lim->band[bank];
    return table(b->p_fet_11v, b->f_mhz, f_mhz, swr) * venv_ms / 121.0f;
}

float paheat_venv_rated(osw_bank bank, float f_mhz) {
    if (bank < 0 || bank >= OSW_BANK_COUNT)
        return 0.0f;
    const lim_band *b = &g_brd->lim->band[bank];
    return osw_interp(b->f_mhz, b->v_env_rated, LIM_NF, f_mhz);
}

float paheat_vds_v(osw_bank bank, float f_mhz, float swr, float venv_peak) {
    if (bank < 0 || bank >= OSW_BANK_COUNT || !(venv_peak > 0.0f))
        return 0.0f;
    const lim_band *b = &g_brd->lim->band[bank];
    return table(b->vds_11v, b->f_mhz, f_mhz, swr) * venv_peak / 11.0f;
}

float paheat_venv_drain(osw_bank bank, float swr) {
    if (bank < 0 || bank >= OSW_BANK_COUNT)
        return 0.0f;
    const lim_band *b = &g_brd->lim->band[bank];
    if (swr > 3.0f)
        return b->v_env_drain[LIM_NSWR - 1];
    return osw_interp(lim_swr, b->v_env_drain, LIM_NSWR - 1, swr);
}
