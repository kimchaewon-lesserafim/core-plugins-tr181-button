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

#include <linux/input-event-codes.h>
#include <linux/input.h>
#include <yajl/yajl_gen.h>
#include <yajl/yajl_parse.h>
#include <amxc/amxc.h>
#include <amxc/amxc_string.h>
#include <amxc/amxc_variant.h>
#include <amxj/amxj_variant.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxb/amxb_be_mngr.h>
#include <amxo/amxo.h>

#include "tr181_button_event.h"
#include "tr181_button.h"
#include "test_utils.h"
#include "test_event.h"

#define assert_str_attr_equal(o, a, e) { \
        char* _assert_str = amxd_object_get_value(cstring_t, o, a, NULL); \
        _assert_string_equal((_assert_str), (e), __FILE__, __LINE__); \
        free(_assert_str); }
#define GET_UINT64(a, n) amxc_var_dyncast(uint64_t, n == NULL ? a : GET_ARG(a, n))



ssize_t __wrap_read(int fd, void *buf, size_t count);

// Mock functions
ssize_t __wrap_read(int fd, void *buf, size_t count) {
    check_expected(fd);
    check_expected(count);

    struct input_event *mock_event = mock_type(struct input_event *);
    memcpy(buf, mock_event, sizeof(struct input_event));

    return sizeof(struct input_event);
}

void test_set_handle_valid(void **state) {
    (void) state; // 未使用的参数
    amxd_object_t* btn = NULL;

    const char *action_object = "Buttons.Button.test_set.";
    const char *parameter = "{\"MinInterval\":1,\"Device\":\"test_set\"}";

    btn = amxd_dm_findf(test_get_dm(), "Buttons.Button.test_set.");
    assert_ptr_not_equal(btn, NULL);
    

    int result = set_handle(action_object, parameter);
    assert_int_equal(result, AMXB_STATUS_OK);
    assert_str_attr_equal(btn, "Device", "test_set");
    assert_int_equal(amxd_object_get_value(uint64_t, btn, "MinInterval", NULL),1);
}

void test_set_handle_invalid_action_object(void **state) {
    (void) state; 
    const char *action_object = NULL;
    const char *parameter = "{\"key\":\"value\"}";

    int result = set_handle(action_object, parameter);
    assert_int_not_equal(result, AMXB_STATUS_OK);
}

void test_set_handle_invalid_parameter(void **state) {
    (void) state; 

    const char *action_object = "valid_action";
    const char *parameter = NULL;


    int result = set_handle(action_object, parameter);
    assert_int_not_equal(result, AMXB_STATUS_OK);
}

void test_call_handle_invalid_action_object(void **state) {
    (void) state; 
    const char *action_object = "Device.abcd.";
    const char *parameter = "{\"key\":\"value\"}";

    int result = call_handle(action_object, parameter);
    assert_int_not_equal(result, AMXB_STATUS_OK);
}

void test_call_handle_invalid_parameter(void **state) {
    (void) state; 

    const char *action_object = "valid_action";
    const char *parameter = NULL;


    int result = call_handle(action_object, parameter);
    assert_int_not_equal(result, AMXB_STATUS_OK);
}

void test_click_event_set(UNUSED void **state) {
    amxd_object_t* btn = NULL;
    
    btn = amxd_dm_findf(test_get_dm(), "Buttons.Button.test_set.");
    assert_ptr_not_equal(btn, NULL);
    //push
    struct input_event event = {
        .type = EV_KEY,
        .code = KEY_RESTART,
        .value = 1,
        .time = { .tv_sec = 1, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event));
    will_return(__wrap_read, &event);

    input_read_handle(0, NULL);

    // /release
    struct input_event event2 = {
        .type = EV_KEY,
        .code = KEY_RESTART,
        .value = 0,
        .time = { .tv_sec = 2, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event2));
    will_return(__wrap_read, &event2);

    input_read_handle(0, NULL);

    assert_str_attr_equal(btn, "Device", "reset_click_test_set");
    assert_int_equal(amxd_object_get_value(uint64_t, btn, "MinInterval", NULL),1234);
}

void test_press_event_set(UNUSED void **state) {

    amxd_object_t* btn = NULL;
    
    btn = amxd_dm_findf(test_get_dm(), "Buttons.Button.test_set.");
    assert_ptr_not_equal(btn, NULL);
    //push
    struct input_event event = {
        .type = EV_KEY,
        .code = KEY_RESTART,
        .value = 1,
        .time = { .tv_sec = 1, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event));
    will_return(__wrap_read, &event);

    input_read_handle(0, NULL);

    // /release
    struct input_event event2 = {
        .type = EV_KEY,
        .code = KEY_RESTART,
        .value = 0,
        .time = { .tv_sec = 3, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event2));
    will_return(__wrap_read, &event2);

    input_read_handle(0, NULL);

    assert_str_attr_equal(btn, "Device", "reset_press_test_set");
    assert_int_equal(amxd_object_get_value(uint64_t, btn, "MinInterval", NULL),2222);
}

void test_long_press_event_set(UNUSED void **state) {

    amxd_object_t* btn = NULL;
    
    btn = amxd_dm_findf(test_get_dm(), "Buttons.Button.test_set.");
    assert_ptr_not_equal(btn, NULL);
    //push
    struct input_event event = {
        .type = EV_KEY,
        .code = KEY_RESTART,
        .value = 1,
        .time = { .tv_sec = 1, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event));
    will_return(__wrap_read, &event);

    input_read_handle(0, NULL);

    // /release
    struct input_event event2 = {
        .type = EV_KEY,
        .code = KEY_RESTART,
        .value = 0,
        .time = { .tv_sec = 7, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event2));
    will_return(__wrap_read, &event2);

    input_read_handle(0, NULL);

    assert_str_attr_equal(btn, "Device", "reset_long_press_test_set");
    assert_int_equal(amxd_object_get_value(uint64_t, btn, "MinInterval", NULL),3333);
}

void test_press_event_mult_set(UNUSED void **state) {

    amxd_object_t* btn = NULL;
    amxd_object_t* btn2 = NULL;
    
    btn = amxd_dm_findf(test_get_dm(), "Buttons.Button.test_set.");
    btn2 = amxd_dm_findf(test_get_dm(), "Buttons.Button.test_set2.");
    assert_ptr_not_equal(btn, NULL);
    assert_ptr_not_equal(btn2, NULL);
    //push
    struct input_event event = {
        .type = EV_KEY,
        .code = KEY_WPS_BUTTON,
        .value = 1,
        .time = { .tv_sec = 1, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event));
    will_return(__wrap_read, &event);

    input_read_handle(0, NULL);

    // /release
    struct input_event event2 = {
        .type = EV_KEY,
        .code = KEY_WPS_BUTTON,
        .value = 0,
        .time = { .tv_sec = 3, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event2));
    will_return(__wrap_read, &event2);

    input_read_handle(0, NULL);

    assert_str_attr_equal(btn, "Device", "reset_press_mult_test_set");
    assert_int_equal(amxd_object_get_value(uint64_t, btn, "MinInterval", NULL),1111);
    assert_str_attr_equal(btn2, "Device", "reset_press_mult_test_set2");
    assert_int_equal(amxd_object_get_value(uint64_t, btn2, "MinInterval", NULL),2222);
}

void test_click_event_call(UNUSED void **state) {

    
    //push
    struct input_event event = {
        .type = EV_KEY,
        .code = KEY_WPS_BUTTON,
        .value = 1,
        .time = { .tv_sec = 1, .tv_usec = 1000}
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event));
    will_return(__wrap_read, &event);

    input_read_handle(0, NULL);

    // /release
    struct input_event event2 = {
        .type = EV_KEY,
        .code = KEY_WPS_BUTTON,
        .value = 0,
        .time = { .tv_sec = 2, .tv_usec = 1000}
    };
    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(event2));
    will_return(__wrap_read, &event2);

    input_read_handle(0, NULL);

    // check does value has been set
}

void test_click_event_mult_call(UNUSED void **state) {
    // Simulate WiFi button press event
    struct input_event press_event = {
        .type = EV_KEY,
        .code = KEY_RFKILL, // Assuming KEY_WIFI_BUTTON is defined for WiFi button
        .value = 1,
        .time = { .tv_sec = 1, .tv_usec = 1000 }
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(press_event));
    will_return(__wrap_read, &press_event);

    input_read_handle(0, NULL);

    // Simulate WiFi button release event
    struct input_event release_event = {
        .type = EV_KEY,
        .code = KEY_RFKILL,
        .value = 0,
        .time = { .tv_sec = 2, .tv_usec = 1000 }
    };

    expect_value(__wrap_read, fd, 0);
    expect_value(__wrap_read, count, sizeof(release_event));
    will_return(__wrap_read, &release_event);

    input_read_handle(0, NULL);

    // Check if the WiFi button event has been processed correctly
    // Add your assertions here to verify the state after the button press and release
}












