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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "tr181_button.h"
#include "dm_tr181_button.h"
#include "tr181_button_event.h"

typedef struct _tr181_button {
    amxd_dm_t* dm;
    amxo_parser_t* parser;
} tr181_button_t;

static tr181_button_t app;

amxd_dm_t* tr181_button_get_dm(void) {
    return app.dm;
}

amxc_var_t* get_config(void) {
    amxc_var_t* config = NULL;
    if(app.parser != NULL) {
        config = &(app.parser->config);
    }
    return config;
}
void tr181_button_timer_release(amxp_timer_t* const timer,
                                void* data) {

    amxd_object_t* button_instance = (amxd_object_t*) data;
    button_state_t* button_state = NULL;
    when_null(button_instance, exit);
    button_state = (button_state_t*) button_instance->priv;
    when_null(button_state, exit);

    if(tr181_button_update_status(button_instance,
                                  tr181_button_state_to_string(TR181_BUTTON_STATE_IDLE))
       != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to handle event in timer callback");
    }

    // Should only executing once
    amxp_timer_stop(timer);

exit:
    return;
}

static int tr181_button_init_button(UNUSED amxd_object_t* templ,
                                    amxd_object_t* instance,
                                    UNUSED void* priv) {
    SAH_TRACEZ_INFO(ME, "tr181_button_init_button %s", amxd_object_get_name(instance, AMXD_OBJECT_NAMED));
    int rv = -1;
    button_state_t* button_state = NULL;
    amxc_ts_t* timestamp = NULL;
    char* device = amxd_object_get_value(cstring_t, instance, "Device", NULL);
    when_null(instance, exit);

    // Set priv data ptr
    instance->priv = calloc(1, sizeof(button_state_t));
    button_state = (button_state_t*) instance->priv;

    if(NULL == button_state) {
        SAH_TRACEZ_ERROR(ME, "Button state is null");
        goto exit;
    }

    amxp_timer_new(&button_state->timer, tr181_button_timer_release, instance);

    timestamp = calloc(1, sizeof(amxc_ts_t));
    button_state->previous_time = timestamp;

    if(amxc_ts_now(button_state->previous_time) != 0) {
        SAH_TRACEZ_ERROR(ME, "Could not set timestamp");
    }

    if((NULL != device) && (strcmp(device, "") == 0)) {
        tr181_button_update_status(instance,
                                   tr181_button_state_to_string(TR181_BUTTON_STATE_ERROR));
    } else {
      rv = tr181_button_add_input_event(device, instance);
    }
    rv = 0;

exit:
    free(device);
    return rv;
}

static int tr181_button_cleanup_button(UNUSED amxd_object_t* templ,
                                       amxd_object_t* instance,
                                       UNUSED void* priv) {
    button_state_t* button_state = (button_state_t*) instance->priv;
    char *device = amxd_object_get_value(cstring_t, instance, "Device", NULL);
    if(NULL != button_state) {
        if ((NULL != device) && (strcmp(device, "") != 0)) {
          tr181_button_remove_input_event(device);
        }
        amxp_timer_delete(&button_state->timer);
        free(button_state->previous_time);
        free(button_state);
        instance->priv = NULL;
    }
    if(device)
    {
        free(device);
    }

    return 0;
}

static int tr181_button_init(amxd_dm_t* dm) {
    app.dm = dm;
    amxd_object_t* buttons_root = amxd_dm_findf(dm, "Buttons");
    amxd_object_t* buttons = amxd_object_get_child(buttons_root, "Button");

    amxd_object_for_all(buttons, "*", tr181_button_init_button, NULL);

    return 0;
}

static int tr181_button_clean(UNUSED amxd_dm_t* dm) {
    amxd_object_t* buttons_root = amxd_dm_findf(dm, "Buttons");
    amxd_object_t* buttons = amxd_object_get_child(buttons_root, "Button");
    amxd_object_for_all(buttons, "*", tr181_button_cleanup_button, NULL);
    app.dm = NULL;

    return 0;
}

int _tr181_button_main(int reason,
                       amxd_dm_t* dm,
                       UNUSED amxo_parser_t* parser) {
    int retval = 0;

    switch(reason) {
    case 0:     // START
        app.parser = parser;
        retval = tr181_button_init(dm);
        break;
    case 1:     // STOP
        retval = tr181_button_clean(dm);
        app.parser = NULL;
        break;
    }

    return retval;
}
