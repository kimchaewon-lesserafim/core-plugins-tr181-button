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

static bool has_valid_device(amxd_object_t* button_object) {
    char* device = NULL;
    bool retval = false;

    when_null(button_object, exit);
    device = amxd_object_get_value(cstring_t, button_object, "Device", NULL);
    when_null(device, exit);
    // Error: not mapped to real HW button, what about a dummy button?
    retval = strcmp(device, "") != 0;

exit:
    free(device);
    return retval;
}

amxd_status_t _Push(amxd_object_t* button_object,
                    UNUSED amxd_function_t* func,
                    amxc_var_t* args,
                    amxc_var_t* ret) {

    uint32_t duration = GET_UINT32(args, "duration");
    button_state_t* button_state = NULL;
    amxd_status_t retval = amxd_status_unknown_error;
    amxc_var_init(ret);
    amxc_var_set(int32_t, ret, 1);

    when_null(button_object, exit);

    if(!has_valid_device(button_object)) {
        SAH_TRACEZ_ERROR(ME, "Ignoring button event: No real hardware button mapped!");
        tr181_button_update_status(button_object,
                                   tr181_button_state_to_string(TR181_BUTTON_STATE_ERROR));
        goto exit;
    }

    button_state = (button_state_t*) button_object->priv;
    when_null(button_state, exit);

    retval = tr181_button_update_status(button_object,
                                        tr181_button_state_to_string(TR181_BUTTON_STATE_PUSHED));
    amxc_var_set(int32_t, ret, retval);

    if((retval == amxd_status_ok) && (duration > 0)) {
        if(amxp_timer_get_state(button_state->timer) == amxp_timer_running) {
            amxp_timer_stop(button_state->timer);
        }
        // Do a release after duration ms
        amxp_timer_start(button_state->timer, duration);
    }

exit:
    return retval;
}

amxd_status_t _Release(amxd_object_t* button_object,
                       UNUSED amxd_function_t* func,
                       UNUSED amxc_var_t* args,
                       amxc_var_t* ret) {

    button_state_t* button_state = NULL;
    amxd_status_t retval = amxd_status_unknown_error;
    amxc_var_init(ret);
    amxc_var_set(int32_t, ret, 1);

    when_null(button_object, exit);

    if(!has_valid_device(button_object)) {
        SAH_TRACEZ_ERROR(ME, "Ignoring button event: No real hardware button mapped!");
        tr181_button_update_status(button_object,
                                   tr181_button_state_to_string(TR181_BUTTON_STATE_ERROR));
        goto exit;
    }

    button_state = (button_state_t*) button_object->priv;
    when_null(button_object, exit);

    amxp_timer_stop(button_state->timer);

    retval = tr181_button_update_status(button_object,
                                        tr181_button_state_to_string(TR181_BUTTON_STATE_IDLE));
    amxc_var_set(int32_t, ret, retval);

exit:
    return retval;
}