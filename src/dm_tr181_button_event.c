/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2023 SoftAtHome
**
** Redistribution and use in source and binary forms, with or without modification,
** are permitted provided that the following conditions are met:
**
** 1. Redistributions of source code must retain the above copyright notice,
** this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above copyright notice,
** this list of conditions and the following disclaimer in the documentation
** and/or other materials provided with the distribution.
**
** Subject to the terms and conditions of this license, each copyright holder
** and contributor hereby grants to those receiving rights under this license
** a perpetual, worldwide, non-exclusive, no-charge, royalty-free, irrevocable
** (except for failure to satisfy the conditions of this license) patent license
** to make, have made, use, offer to sell, sell, import, and otherwise transfer
** this software, where such license applies only to those patent claims, already
** acquired or hereafter acquired, licensable by such copyright holder or contributor
** that are necessarily infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright holders and
** non-copyrightable additions of contributors, in source or binary form) alone;
** or
**
** (b) combination of their Contribution(s) with the work of authorship to which
** such Contribution(s) was added by such copyright holder or contributor, if,
** at the time the Contribution is added, such addition causes such combination
** to be necessarily infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any copyright
** holder or contributor is granted under this license, whether expressly, by
** implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
** AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
** IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
** ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR CONTRIBUTORS BE
** LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
** DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
** SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
** CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
** OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
** USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "tr181_button.h"
#include "dm_tr181_button.h"

#define X(a, b, ...) case a: return b;
const char* tr181_button_state_to_string(tr181_button_state_t state) {
    switch(state) {
        BUTTON_STATE_TABLE
    }
    return NULL;
}
#undef X

static uint64_t ts_diff_ms(amxc_ts_t* ts1, amxc_ts_t* ts2) {
    return ((ts1->sec + ts1->nsec / 1000000000.0) - (ts2->sec + ts2->nsec / 1000000000.0)) * 1000.0;
}

void _tr181_button_status_changed(UNUSED const char* const event_name,
                                  const amxc_var_t* const event_data,
                                  UNUSED void* const priv) {
    SAH_TRACEZ_INFO(ME, "_tr181_button_status_changed");
    amxd_object_t* button_object = NULL;
    amxc_ts_t* current_ts = NULL;
    amxc_ts_t* previous_ts = NULL;
    uint64_t ts_diff;
    button_state_t* button_state = NULL;
    // const char* prev_status = GETP_CHAR(event_data, "parameters.Status.from");
    const char* new_status = GETP_CHAR(event_data, "parameters.Status.to");

    when_null(event_data, exit);

    button_object = amxd_dm_signal_get_object(tr181_button_get_dm(), event_data);
    when_null(button_object, exit);

    // TODO Check error state

    // Calculate duration since last time
    button_state = (button_state_t*) button_object->priv;
    when_null(button_state, exit);

    previous_ts = (amxc_ts_t*) button_state->previous_time;
    when_null(previous_ts, exit);

    current_ts = calloc(1, sizeof(amxc_ts_t));
    if(amxc_ts_now(current_ts) != 0) {
        SAH_TRACEZ_ERROR(ME, "Could not set timestamp");
        goto exit;
    }

    ts_diff = ts_diff_ms(current_ts, previous_ts);

    free(button_state->previous_time);
    button_state->previous_time = current_ts;

    tr181_button_emit_button_event(amxd_object_get_name(button_object, AMXD_OBJECT_NAMED),
                                   new_status,
                                   ts_diff);
exit:
    return;
}
