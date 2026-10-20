/* Compiled with small Zephyr API stubs by run_tests.py; exercises actual adapter. */
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../src/input_processor_circular_scroll.c"
static int64_t test_now;
int64_t k_uptime_get(void) { return test_now; }
static struct circular_data data;
static const struct circular_config config = {0.2617994f,180,16};
static const struct device device = {&data,&config};
static int send(int type, int code, int value, bool sync, struct input_event *result) {
    struct input_event e = {.type=type,.code=code,.value=value,.sync=sync};
    int ret=circular_api.handle_event(&device,&e,0,0,NULL);
    *result=e; return ret;
}
static void layer(bool active) {
    struct zmk_layer_state_changed e={.layer=2,.state=active}; layer_changed(&e);
}
int main(void) {
    struct input_event e;
    assert(send(INPUT_EV_REL,INPUT_REL_X,10,false,&e)==0 && e.value==10);
    layer(true);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,4,true,&e)==0);
    assert(e.code==INPUT_REL_X && e.value==-10); /* Cancel listener's pending X. */
    for (int i=0;i<20;i++) {
        test_now+=8;
        assert(send(INPUT_EV_REL,INPUT_REL_X,4,false,&e)==1);
        assert(send(INPUT_EV_REL,INPUT_REL_Y,0,true,&e)==1); /* No zero reports. */
    }
    assert(send(INPUT_EV_REL,INPUT_REL_WHEEL,5,true,&e)==1);
    assert(send(INPUT_EV_KEY,INPUT_BTN_0,1,false,&e)==0);
    assert(send(INPUT_EV_REL,INPUT_REL_X,0,false,&e)==1);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,0,true,&e)==0 && e.value==0);
    assert(send(INPUT_EV_KEY,INPUT_BTN_0,0,false,&e)==0);
    assert(send(INPUT_EV_REL,INPUT_REL_X,0,false,&e)==1);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,0,true,&e)==0);
    assert(send(INPUT_EV_REL,INPUT_REL_X,10,false,&e)==1);
    layer(false);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,10,true,&e)==0 && e.value==0);
    assert(send(INPUT_EV_REL,INPUT_REL_X,7,false,&e)==0 && e.value==7);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,9,true,&e)==0 && e.value==9);
    layer(true);
    data.gesture.remainder=50; data.gesture.tracking=true;
    layer(false); layer(true); /* No intervening input: still reset. */
    assert(send(INPUT_EV_REL,INPUT_REL_X,10,false,&e)==1);
    assert(data.gesture.remainder==0);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,0,true,&e)==1);
    int wheel_total=0;
    for (int i=0;i<360;i++) {
        test_now+=8;
        assert(send(INPUT_EV_REL,INPUT_REL_X,(int)round(-10*sin(i*.035)),false,&e)==1);
        int ret=send(INPUT_EV_REL,INPUT_REL_Y,(int)round(10*cos(i*.035)),true,&e);
        if (ret==0) { assert(e.code==INPUT_REL_WHEEL); wheel_total+=e.value; }
    }
    assert(wheel_total < -40);
    puts("PASS: layer boundaries, cursor suppression, native wheel, buttons, passthrough, rapid toggles");
}


