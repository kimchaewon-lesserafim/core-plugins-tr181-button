#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <linux/input.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>

#include <yajl/yajl_gen.h>
#include <yajl/yajl_parse.h>
#include <amxc/amxc.h>
#include <amxc/amxc_string.h>
#include <amxc/amxc_variant.h>
#include <amxj/amxj_variant.h>
#include "dm_tr181_button.h"
#include "tr181_button_event.h"
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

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

static int decompose_string(const char *input, char *object, char *func) {
    char *last_dot = strrchr(input, '.');
    if (last_dot == NULL) {
        return -1;
    }

    size_t object_len = last_dot - input + 1;
    strncpy(object, input, object_len);
    object[object_len] = '\0'; 

    strcpy(func, last_dot + 1);

    return 0;
}


static int json_string_to_var(const char *json_string,amxc_var_t *parsed_var) {


    int ret = -1;
    amxc_var_t json_var;

    if(string_is_empty(json_string)) {
        SAH_TRACEZ_ERROR(ME, "json string is empty, so cannot parse");
        goto exit;
    }

    if(amxc_var_init(&json_var) < 0) {
        SAH_TRACEZ_ERROR(ME, "Failed to init json_var");
        goto exit;
    }

    if(amxc_var_set(jstring_t, &json_var, json_string) < 0) {
        SAH_TRACEZ_ERROR(ME, "Failed to set json_var");
        goto exit;
    }

    if(amxc_var_convert(parsed_var, &json_var, AMXC_VAR_ID_HTABLE) < 0) {
        SAH_TRACEZ_ERROR(ME, "Failed to convert string to json\n%s", json_string);
        goto exit;

    }
    ret = 0;
exit:
    amxc_var_clean(&json_var);
    return ret;
}

int set_handle(const char *action_object,const char *parameter)
{
    int rv = -1;

    amxb_bus_ctx_t *ctx = NULL;
    amxc_var_t ret;
    amxc_var_t args;

    amxc_var_init(&args);
    amxc_var_init(&ret);
    ctx = amxb_be_who_has(action_object);
    when_null_trace(ctx, exit, ERROR,"Can not get bus ctx for %s", action_object);
    when_null_trace(parameter, exit, ERROR,"Invalid parameter  %s", action_object);

    json_string_to_var(parameter,&args);
    rv = amxb_set(ctx, action_object, &args, &ret, 5);

    if(rv != AMXB_STATUS_OK)
    {
        SAH_TRACEZ_INFO(ME, "Button Set %s%s Failed",action_objecto,parameter);
    }
    else
    {
        SAH_TRACEZ_INFO(ME, "Button Set %s%s Done",action_object,parameter);
    }

exit:
    amxc_var_clean(&ret);
    amxc_var_clean(&args);
    return rv;

}
int call_handle(const char *action_object, const char *parameter)
{
    int rv = -1;
    char object[1024] = "";
    char function[1024] = "";
    amxc_var_t args;

    rv = decompose_string(action_object,object,function);
    when_true_trace((rv != 0), exit, ERROR,"Invalid object %s", action_object);
    if (NULL == parameter || (parameter && (strcmp(parameter, "") == 0))) {
        rv = amxb_call(amxb_be_who_has(object), object, function, NULL, NULL, 5);
    }
    else
    {
        amxc_var_init(&args);
        json_string_to_var(parameter,&args);
        rv = amxb_call(amxb_be_who_has(object), object, function, &args, NULL, 5);
        amxc_var_clean(&args);

    }
    if(rv != AMXB_STATUS_OK)
    {
        SAH_TRACEZ_INFO(ME, "Button Call %s%s Failed",action_objecto,parameter);
    }
    else
    {
        SAH_TRACEZ_INFO(ME, "Button Call %s%s Done",action_object,parameter);
    }
exit:
    return rv;
}

static int method_handle(const char* action_method,const char *action_object, const char *parameter)
{
    int rv = -1;
    when_true_trace((action_method == NULL), exit, ERROR,"Can not get action method");
    if (strncmp(action_method, BUTTON_ACTION_METHOD_CALL,
                sizeof(BUTTON_ACTION_METHOD_CALL)) == 0) {
        rv = call_handle(action_object,parameter);
    } else if (strncmp(action_method, BUTTON_ACTION_METHOD_SET,
                       sizeof(BUTTON_ACTION_METHOD_SET)) == 0) {
        rv = set_handle(action_object,parameter);
    } else {
        SAH_TRACEZ_ERROR(ME, "Unknown Action Method %s", action_method);
    }

exit:
    return rv;
}

static int input_event_method_handle(amxd_object_t *action_reference_object )
{
    int rv = -1;
    amxc_llist_t laction_objects;
    amxc_llist_t laction_parameters;
    amxc_llist_it_t *iter = NULL;
    amxc_string_t saction_objects;
    amxc_string_t saction_parameters;
    amxc_string_t *action_parameter = NULL;
    char *action_method = NULL;
    char *button_action_object = NULL;
    char *button_action_parameter = NULL;
    size_t index = 0;
    size_t laction_parameters_size = 0;

    amxc_llist_init(&laction_objects);
    amxc_string_init(&saction_objects, 0);
    amxc_llist_init(&laction_parameters);
    amxc_string_init(&saction_parameters, 0);

    action_method = amxd_object_get_value(cstring_t, action_reference_object,BUTTON_ACTION_METHOD, NULL);
    when_true_trace((action_method == NULL), exit, ERROR,"Can not get action method ");

    button_action_object = amxd_object_get_value(cstring_t, action_reference_object,BUTTON_ACTION_OBJECT, NULL);
    when_true_trace((button_action_object == NULL), exit, ERROR,"Can not get action reference ");
    amxc_string_setf(&saction_objects,"%s",button_action_object);

    when_true_trace((amxc_string_is_empty(&saction_objects)), exit, ERROR,  "can not get objects");
    amxc_string_split_to_llist(&saction_objects,&laction_objects,';');
    when_true_trace((0 == amxc_llist_size(&laction_objects)), exit, ERROR,  "can not get objects");

    button_action_parameter = amxd_object_get_value(cstring_t, action_reference_object,BUTTON_ACTION_PARAMETER, NULL);
    when_true_trace((button_action_parameter == NULL), exit, ERROR,"Can not get action parameter ");
    amxc_string_setf(&saction_parameters,"%s",button_action_parameter);

    amxc_string_split_to_llist(&saction_parameters,&laction_parameters,';');

    laction_parameters_size = amxc_llist_size(&laction_parameters);
    amxc_llist_for_each(it, &laction_objects) {
        amxc_string_t *s = amxc_string_from_llist_it(it);
        const char *action_object  = amxc_string_get(s,0);
        if(index < laction_parameters_size && laction_parameters_size != 0)
        {
            iter = amxc_llist_get_at(&laction_parameters,index);
            if(iter != NULL)
            {
                action_parameter = amxc_container_of(iter,amxc_string_t,it);
                const char *parameter  = amxc_string_get(action_parameter,0);
                rv = method_handle(action_method,action_object,parameter);
                index++;
                continue;

            }
        }
        rv = method_handle(action_method,action_object,NULL);
        index++;
    }
    rv = 0;
exit:
    amxc_llist_clean(&laction_objects,amxc_string_list_it_free);
    amxc_llist_clean(&laction_parameters,amxc_string_list_it_free);
    amxc_string_clean(&saction_parameters);
    amxc_string_clean(&saction_objects);
    if(action_method)
    {
        free(action_method);
    }
    if(button_action_object)
    {
        free(button_action_object);
    }
    if(button_action_parameter)
    {
        free(button_action_parameter);
    }
    return rv;
}

static int input_event_handle( const char *button, uint64_t min_interval,uint64_t max_interval,uint64_t  interval) {
    int rv = -1;
    char *action_reference = NULL;
    amxd_object_t *action_reference_object = NULL;
    amxc_string_t path;
    amxd_object_t* button_object = NULL;
    const char* prefix = NULL;

    amxc_string_init(&path,0);


    if (interval <= min_interval) {
        // click
        amxc_string_setf(&path,BUTTON_INSTANCE, button, BUTTON_CLICK);
    } else if (min_interval < interval && interval < max_interval) {
        // press
        amxc_string_setf(&path,BUTTON_INSTANCE, button, BUTTON_PRESS);

    } else {
        // long press
        amxc_string_setf(&path,BUTTON_INSTANCE, button, BUTTON_LONG_PRESS);
    }
    SAH_TRACEZ_INFO(ME, "Button object is: %s",amxc_string_get(&path,0));
    button_object = amxd_dm_findf(tr181_button_get_dm(),"%s",amxc_string_get(&path,0));
    when_true_trace((button_object == NULL), exit, ERROR,"Can not get Button instance for %s", amxc_string_get(&path,0));

    prefix = GET_CHAR(get_config(), "prefix_");
    if(prefix == NULL) {
        prefix = "";
    }
    amxc_string_setf(&path,BUTTON_ACTION_REFERENCE,prefix);
    action_reference = amxd_object_get_value(cstring_t, button_object,amxc_string_get(&path,0), NULL);
    SAH_TRACEZ_INFO(ME, "Find action reference: %s",action_reference);
    action_reference_object =amxd_dm_findf(tr181_button_get_dm(),"%s", action_reference);
    when_true_trace((action_reference_object == NULL), exit, ERROR,"Can not get action object %s", action_reference);
    rv = input_event_method_handle(action_reference_object);

exit:
    amxc_string_clean(&path);
    if(action_reference)
    {
        free(action_reference);
    }
    return rv;
}

void input_read_handle(int fd, UNUSED void *priv) {

    struct input_event event;
    int len = 0;
    button_state_t* button_state = NULL;
    amxd_object_t* button_object = NULL;
    amxc_string_t path;
    amxc_ts_t* current_ts = NULL;
    amxc_string_t button_alias;
    uint64_t min_interval = 0, max_interval = 0;

    len = read(fd, &event, sizeof(event));
    amxc_string_init(&path,0);
    amxc_string_init(&button_alias,0);

    if (len == sizeof(event)) {
        if (event.type == EV_KEY) {
            SAH_TRACEZ_INFO(ME, "Receice button Event: time %ld.%ld, type %d, code %d,value %d\n",
                event.time.tv_sec, event.time.tv_usec, event.type, event.code,event.value);
            switch (event.code) {
                case KEY_RESTART: {
                    amxc_string_setf(&button_alias,"%s",REST_BUTTON_ALIAS_PREFIX );
                    break;

                }
                case KEY_WPS_BUTTON: {
                    amxc_string_setf(&button_alias,"%s",WPS_BUTTON_ALIAS_PREFIX );
                    break;
                }
                case KEY_RFKILL: {
                    amxc_string_setf(&button_alias,"%s",WIFI_BUTTON_ALIAS_PREFIX );
                    break;
                }
                default:
                {
                    SAH_TRACEZ_ERROR(ME,"Unknown button Event: time %ld.%ld, type %d, code %d,value %d\n",event.time.tv_sec, event.time.tv_usec, event.type, event.code,event.value);
                    goto exit;
                }
            }
            amxc_string_setf(&path,BUTTON_INSTANCE, amxc_string_get(&button_alias,0), BUTTON_CLICK);
            button_object = amxd_dm_findf(tr181_button_get_dm(),"%s",amxc_string_get(&path,0));
            when_true_trace((button_object == NULL), exit, ERROR,  "Can not get button instance for %s",amxc_string_get(&path,0));
            button_state = (button_state_t*) button_object->priv;
            current_ts = calloc(1, sizeof(amxc_ts_t));
            if(NULL == current_ts) {
                SAH_TRACEZ_ERROR(ME, "Could not malloc current_ts");
                goto exit;
            }
            current_ts->sec = event.time.tv_sec;
            current_ts->nsec = event.time.tv_usec * 1000;

            if (event.value) {
                //button push
                if(button_state->previous_time)
                {
                    free(button_state->previous_time);
                    button_state->previous_time = NULL;
                }
                button_state->previous_time = current_ts;
            } else {
                //button release
                if(button_state->previous_time && current_ts)
                {
                    min_interval = amxd_object_get_value(uint64_t, button_object, BUTTON_MININTERVAL, NULL);
                    max_interval = amxd_object_get_value(uint64_t, button_object, BUTTON_MAXINTERVAL, NULL);
                    when_true_trace((max_interval < min_interval), exit, ERROR,  "Instance %s MaxInterval < MinInterval", amxc_string_get(&path,0));
                    input_event_handle(amxc_string_get(&button_alias,0),min_interval,max_interval,ts_diff_ms(current_ts, button_state->previous_time));
                    
                    free(current_ts);
                }
                else
                {
                    if(current_ts)
                        free(current_ts);
                    goto exit;
                }
            }
        }
    }
exit:
    amxc_string_clean(&path);
    amxc_string_clean(&button_alias);
    return;
}

int tr181_button_add_input_event(const char *device,
                                 UNUSED amxd_object_t *instance) {
    int rv = -1;
    int fd = -1;

    when_null(device, exit);
    if (strcmp(device, "") == 0) {
        goto exit;
    }
    amxc_llist_for_each(it, amxp_connection_get_listeners()) {
        amxp_connection_t *con = amxc_llist_it_get_data(it, amxp_connection_t, it);
        if ((con->type == AMXP_CONNECTION_LISTEN) &&
            con->reader == input_read_handle && con->uri &&
            0 == strncmp(con->uri, device, strlen(device))) {
            SAH_TRACEZ_INFO(ME, "button %s event  %s is in loop skip",
                            amxd_object_get_name(instance, AMXD_OBJECT_NAMED),
                            device);
            rv = 0;
            goto exit;
        }
    }
    fd = open(device, O_RDONLY);
    when_true_trace((fd <= 0) || (amxp_connection_get(fd) != NULL), exit, ERROR,"%s Invalid fd %d", device, fd);
    when_failed_trace(amxp_connection_add(fd, input_read_handle, device,AMXP_CONNECTION_LISTEN, NULL),exit, ERROR, "Failed to add fd %d (%s) to event loop", fd,device)
    SAH_TRACEZ_INFO(ME, "button %s add event %s on loop %s",amxd_object_get_name(instance, AMXD_OBJECT_NAMED),device);
    rv = 0;
exit:
    return rv;
}
void tr181_button_remove_input_event(const char *device) {
    when_null(device, exit);
    amxc_llist_for_each(it, amxp_connection_get_listeners()) {
        amxp_connection_t *con = amxc_llist_it_get_data(it, amxp_connection_t, it);

        if ((con->type == AMXP_CONNECTION_LISTEN) &&
            con->reader == input_read_handle && con->uri &&
            0 == strncmp(con->uri, device, strlen(device))) {

            close(con->fd);
            amxp_connection_remove(con->fd);
        }
    }
exit:
    return;
}
