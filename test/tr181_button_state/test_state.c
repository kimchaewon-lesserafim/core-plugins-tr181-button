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
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>
#include <string.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>

#include <amxo/amxo.h>

#include "tr181_button.h"
#include "dm_tr181_button.h"
#include "test_state.h"

#define assert_str_attr_equal(o, a, e) { \
        char* _assert_str = amxd_object_get_value(cstring_t, o, a, NULL); \
        _assert_string_equal((_assert_str), (e), __FILE__, __LINE__); \
        free(_assert_str); }
#define GET_UINT64(a, n) amxc_var_dyncast(uint64_t, n == NULL ? a : GET_ARG(a, n))

#define MS 1000
#define INTERVAL_MARGIN_MS 50

static amxd_dm_t dm;
static amxo_parser_t parser;
static const char* odl_defs = "tr181_button_test.odl";

static void handle_events(void) {
    printf("Handling events ");
    while(amxp_signal_read() == 0) {
        printf(".");
    }
    printf("\n");
}

static void read_sigalrm(void) {
    sigset_t mask;
    int sfd;
    struct signalfd_siginfo fdsi;
    ssize_t s;

    sigemptyset(&mask);
    sigaddset(&mask, SIGALRM);

    sigprocmask(SIG_BLOCK, &mask, NULL);

    sfd = signalfd(-1, &mask, 0);
    s = read(sfd, &fdsi, sizeof(struct signalfd_siginfo));
    assert_int_equal(s, sizeof(struct signalfd_siginfo));
    if(fdsi.ssi_signo == SIGALRM) {
        printf("Got SIGALRM\n");
    } else {
        printf("Read unexpected signal\n");
    }
}

typedef struct _test_state {
    uint64_t duration_ms;
    int counter;
    char* button;
    char* state;
} test_state_t;

static void test_button_event(const char* const sig_name,
                              const amxc_var_t* const data,
                              void* const priv) {
    test_state_t* assert_data = (test_state_t*) priv;
    assert_non_null(assert_data);
    int* event_count = &assert_data->counter;

    assert_string_equal(sig_name, "ButtonEvent");

    printf("==================================\n");
    fflush(stdout);
    amxc_var_dump(data, STDOUT_FILENO);
    printf("==================================\n");
    fflush(stdout);

    assert_in_range(GET_UINT64(data, "Duration"),
                    assert_data->duration_ms - INTERVAL_MARGIN_MS,
                    assert_data->duration_ms + INTERVAL_MARGIN_MS);
    assert_string_equal(GETP_CHAR(data, "Alias"), assert_data->button);
    assert_string_equal(GETP_CHAR(data, "NewState"), assert_data->state);
    (*event_count)++;
}

int test_tr181_button_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;
    amxp_signal_t* signal = NULL;

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    assert_int_equal(amxp_signal_new(NULL, &signal, strsignal(SIGCHLD)), 0);

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    assert_int_equal(amxo_resolver_ftab_add(&parser, "Push", AMXO_FUNC(_Push)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "Release", AMXO_FUNC(_Release)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser,
                                            "tr181_button_status_changed",
                                            AMXO_FUNC(_tr181_button_status_changed)),
                     0);

    assert_int_equal(amxo_parser_parse_file(&parser, odl_defs, root_obj), 0);

    _tr181_button_main(0, &dm, &parser);

    handle_events();

    return 0;
}

int test_tr181_button_teardown(UNUSED void** state) {
    _tr181_button_main(1, &dm, &parser);

    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    return 0;
}

static amxd_status_t invoke_release_fn(amxd_object_t* button_obj) {
    amxc_var_t args;
    amxc_var_t ret;
    int retval = amxd_status_unknown_error;
    amxc_var_init(&args);
    amxc_var_init(&ret);

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);

    retval = amxd_object_invoke_function(button_obj,
                                         "Release",
                                         &args,
                                         &ret);

    amxc_var_clean(&args);
    amxc_var_clean(&ret);
    return retval;
}

static amxd_status_t invoke_push_fn(amxd_object_t* button_obj, uint32_t duration) {
    amxc_var_t args;
    amxc_var_t ret;
    int retval = amxd_status_unknown_error;
    amxc_var_init(&args);
    amxc_var_init(&ret);

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);

    if(duration != 0) {
        // Should also work without parameter
        amxc_var_add_key(uint32_t, &args, "duration", duration);
    }

    retval = amxd_object_invoke_function(button_obj,
                                         "Push",
                                         &args,
                                         &ret);

    amxc_var_clean(&args);
    amxc_var_clean(&ret);
    return retval;
}

void test_tr181_button_can_call_push_duration(UNUSED void** state) {
    amxd_object_t* buttons = amxd_dm_findf(&dm, "Buttons.Button");
    amxd_object_t* btn = NULL;
    button_state_t* button_state = NULL;
    test_state_t* assert_data = calloc(1, sizeof(test_state_t));
    assert_non_null(buttons);

    // each event is validated in test_button_event using the values in assert_data
    amxp_slot_connect(&dm.sigmngr, "ButtonEvent", NULL, test_button_event, assert_data);

    btn = amxd_dm_findf(&dm, "Buttons.Button.1.");
    assert_ptr_not_equal(btn, NULL);

    assert_str_attr_equal(btn, "Alias", "cool-btn");
    assert_str_attr_equal(btn, "Status", "Idle");

    assert_data->button = strdup("cool-btn");
    assert_data->state = strdup("Pushed");
    assert_data->counter = 0;
    assert_data->duration_ms = 500;

    // Reset the timestamp of the internal tr181_button_state:
    button_state = (button_state_t*) btn->priv;
    assert_ptr_not_equal(button_state, NULL);
    assert_int_equal(amxc_ts_now(button_state->previous_time), 0);

    usleep(assert_data->duration_ms * MS);

    /* PRESS RELEASE event 200ms */
    assert_int_equal(invoke_push_fn(btn, 200), amxd_status_ok);
    assert_str_attr_equal(btn, "Status", "Pushed");

    handle_events();
    assert_int_equal(assert_data->counter, 1);

    // When timer runs, other State
    free(assert_data->state);
    assert_data->state = strdup("Idle");
    // Duration between Pushed and Idle (Press)
    assert_data->duration_ms = 200;

    read_sigalrm();
    amxp_timers_calculate();
    amxp_timers_check();

    handle_events();
    assert_int_equal(assert_data->counter, 2);

    // Change the duration while timer already running fails
    free(assert_data->state);
    assert_data->state = strdup("Pushed");
    assert_data->counter = 0;
    assert_data->duration_ms = 500;
    usleep(assert_data->duration_ms * MS);

    /* PRESS RELEASE event 200 ms*/
    assert_int_equal(invoke_push_fn(btn, 200), amxd_status_ok);
    assert_str_attr_equal(btn, "Status", "Pushed");

    handle_events();
    assert_int_equal(assert_data->counter, 1);

    // When stopped earlier, other State
    free(assert_data->state);
    assert_data->state = strdup("Idle");
    // Duration between Pushed and Idle (Press)
    assert_data->duration_ms = 200;
    // fails
    assert_int_not_equal(invoke_push_fn(btn, 1000), amxd_status_ok);

    read_sigalrm();
    amxp_timers_calculate();
    amxp_timers_check();
    handle_events();

    // Stopped after 200 ms and not 1 second
    assert_int_equal(assert_data->counter, 2);

    amxp_slot_disconnect(&dm.sigmngr, "ButtonEvent", test_button_event);

    free(assert_data->button);
    free(assert_data->state);
    free(assert_data);
}

void test_tr181_button_can_call_push_release(UNUSED void** state) {
    amxd_object_t* buttons = amxd_dm_findf(&dm, "Buttons.Button");
    amxd_object_t* btn = NULL;
    test_state_t* assert_data = calloc(1, sizeof(test_state_t));
    assert_non_null(buttons);

    // each event is validated in test_button_event using the values in assert_data
    amxp_slot_connect(&dm.sigmngr, "ButtonEvent", NULL, test_button_event, assert_data);

    btn = amxd_dm_findf(&dm, "Buttons.Button.1.");
    assert_ptr_not_equal(btn, NULL);

    assert_str_attr_equal(btn, "Alias", "cool-btn");
    assert_str_attr_equal(btn, "Status", "Idle");

    // Reset the timestamp of the internal tr181_button_state:
    button_state_t* button_state = (button_state_t*) btn->priv;
    assert_ptr_not_equal(button_state, NULL);
    assert_int_equal(amxc_ts_now(button_state->previous_time), 0);

    assert_data->button = strdup("cool-btn");
    assert_data->state = strdup("Pushed");
    assert_data->counter = 0;
    assert_data->duration_ms = 500;
    usleep(assert_data->duration_ms * MS);

    /* PRESS RELEASE event 200ms */
    assert_int_equal(invoke_push_fn(btn, 0), amxd_status_ok);
    assert_str_attr_equal(btn, "Status", "Pushed");

    handle_events();
    assert_int_equal(assert_data->counter, 1);

    // Duration between Pushed and Idle (Press)
    assert_data->duration_ms = 200;
    // When timer runs, other State
    free(assert_data->state);
    assert_data->state = strdup("Idle");
    usleep(assert_data->duration_ms * MS);

    assert_int_equal(invoke_release_fn(btn), amxd_status_ok);
    handle_events();
    assert_int_equal(assert_data->counter, 2);

    assert_data->counter = 0;
    free(assert_data->state);
    assert_data->state = strdup("Pushed");

    // Wait to make sure time between events is around 200ms
    usleep(assert_data->duration_ms * MS);
    /* PRESS RELEASE event 200 ms*/
    assert_int_equal(invoke_push_fn(btn, 200), amxd_status_ok);
    assert_str_attr_equal(btn, "Status", "Pushed");

    handle_events();
    assert_int_equal(assert_data->counter, 1);

    // Duration between Pushed and Idle (Press)
    assert_data->duration_ms = 100;
    // When timer runs, other State
    free(assert_data->state);
    assert_data->state = strdup("Idle");
    usleep(assert_data->duration_ms * MS);

    assert_int_equal(invoke_release_fn(btn), amxd_status_ok);
    handle_events();
    assert_int_equal(assert_data->counter, 2);

    amxp_slot_disconnect(&dm.sigmngr, "ButtonEvent", test_button_event);

    free(assert_data->button);
    free(assert_data->state);
    free(assert_data);
}

void test_tr181_button_cannot_call_invalid_button(UNUSED void** state) {
    amxd_object_t* buttons = amxd_dm_findf(&dm, "Buttons.Button");
    amxd_object_t* btn = NULL;
    test_state_t* assert_data = calloc(1, sizeof(test_state_t));
    assert_non_null(buttons);

    // each event is validated in test_button_event using the values in assert_data
    amxp_slot_connect(&dm.sigmngr, "ButtonEvent", NULL, test_button_event, assert_data);

    btn = amxd_dm_findf(&dm, "Buttons.Button.2.");
    assert_ptr_not_equal(btn, NULL);

    assert_str_attr_equal(btn, "Alias", "faulty");
    assert_str_attr_equal(btn, "Status", "Error");

    // Reset the timestamp of the internal tr181_button_state:
    button_state_t* button_state = (button_state_t*) btn->priv;
    assert_ptr_not_equal(button_state, NULL);
    assert_int_equal(amxc_ts_now(button_state->previous_time), 0);

    assert_data->button = strdup("faulty");
    assert_data->state = strdup("Pushed");
    assert_data->counter = 0;
    assert_data->duration_ms = 500;
    usleep(assert_data->duration_ms * MS);

    assert_int_not_equal(invoke_push_fn(btn, 200), amxd_status_ok);

    assert_str_attr_equal(btn, "Status", "Error");

    handle_events();
    assert_int_equal(assert_data->counter, 0);

    amxp_slot_disconnect(&dm.sigmngr, "ButtonEvent", test_button_event);

    free(assert_data->button);
    free(assert_data->state);
    free(assert_data);
}