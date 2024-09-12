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

#if !defined(__TR181_BUTTON_EVENT_H__)
#define __TR181_BUTTON_EVENT_H__

#ifdef __cplusplus
extern "C"
{
#endif

#include "tr181_button.h"

#define string_is_empty(s) (!s || !*s)
#define WPS_BUTTON_ALIAS_PREFIX "wps"
#define WIFI_BUTTON_ALIAS_PREFIX "wifi"
#define REST_BUTTON_ALIAS_PREFIX "reset"
#define BUTTON_CLICK "click"
#define BUTTON_PRESS "press"
#define BUTTON_LONG_PRESS "long_press"

#define BUTTON_INSTANCE "Buttons.Button.%s_%s."
#define BUTTON_ACTION_REFERENCE "%sActionReference"
#define BUTTON_ACTION_METHOD "Method"
#define BUTTON_ACTION_PARAMETER "Parameter"
#define BUTTON_ACTION_OBJECT "Object"
#define BUTTON_MININTERVAL "MinInterval"
#define BUTTON_MAXINTERVAL "MaxInterval"

#define BUTTON_ACTION_METHOD_CALL "Call"
#define BUTTON_ACTION_METHOD_SET "Set"
int set_handle(const char *action_object,const char *parameter);
int call_handle(const char *action_object, const char *parameter);
void input_read_handle(int fd, UNUSED void *priv);  
void tr181_button_remove_input_event(const char *device);
int tr181_button_add_input_event(const char *device,UNUSED amxd_object_t* instance);


#ifdef __cplusplus
}
#endif

#endif // __TR181_BUTTON_EVENT_H__
