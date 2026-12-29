// The fast checks of the transmitter, see txfast.h.
// SPDX-License-Identifier: MIT
#include "txfast.h"

#include <string.h>

#include "board.h"
#include "boards.h"
#include "coupler.h"
#include "paheat.h"

static uint16_t code_of(float v) {
    float c = v * (ADC_CODES / ADC_VREF);
    return c <= 0.0f ? 0u : c >= 4095.0f ? 4095u : (uint16_t)c;
}

// FWD at the ADC [V] that V_ENV gives into 50 ohm on this bank.
static float fwd_of(osw_bank bank, float f_mhz, float venv, float gain, float zero_v) {
    if (bank < 0 || bank >= OSW_BANK_COUNT || venv <= 0.0f)
        return zero_v;
    float k = venv / paheat_venv_rated(bank, f_mhz);
    return coupler_fwd_v(board_rated_w() * k * k / gain) + zero_v;
}

void txf_build(txf_table *t, cpl_trip_level level, osw_bank bank, float f_mhz, float vin, float fwd_gain,
               float fwd_zero_v) {
    txg_fast_build(&t->ref, level);
    float g = fwd_gain > 0.05f ? fwd_gain : 1.0f;
    for (int i = 0; i <= TXF_NQ; i++) {
        float d = (float)(4 * i) / (float)(ENV_PWM_TOP + 1u);   // the lower edge of the bucket: expects less
        t->fwd_exp[i] = code_of(fwd_of(bank, f_mhz, d * vin, g, fwd_zero_v));
    }
    t->floor = code_of(fwd_of(bank, f_mhz, TXF_VENV_MIN, g, fwd_zero_v));
}

void txf_reset(txf_state *s, const txf_table *t) {
    memset(s, 0, sizeof *s);
    s->tab = t;
}

bool txf_means(const txf_sums *s, float *fwd_v, float *exp_v) {
    if (!s->m)
        return false;
    float k = 16.0f / (float)s->m * (ADC_VREF / ADC_CODES);
    *fwd_v = (float)s->fm * k;
    *exp_v = (float)s->mm * k;
    return true;
}
