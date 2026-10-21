/* Compiled with small Zephyr API stubs by run_tests.py; exercises actual adapter. */
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../src/input_processor_circular_scroll.c"
static bool consume_tap;
bool shift_drag_track(struct input_event *event) { (void)event; return consume_tap; }
static int64_t test_now;
static int ups, downs, held;
static int64_t last_volume_press=-1000;
int raise_zmk_keycode_state_changed_from_encoded(uint32_t key,bool pressed,int64_t time) {
    if(pressed) {
        assert(!held && time-last_volume_press>=80); held=key; last_volume_press=time;
        if(key==C_VOLUME_UP) ups++; else {assert(key==C_VOLUME_DOWN);downs++;}
    } else {assert(held==(int)key); held=0;}
    return 0;
}
int64_t k_uptime_get(void) { return test_now; }
static struct circular_data data;
static const struct circular_device_config config = {
    .scroll={0.5235988f,180,16,8}, .volume={0.7853982f,180,80,1}
};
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
    consume_tap=true;
    assert(send(INPUT_EV_KEY,INPUT_BTN_0,1,true,&e)==ZMK_INPUT_PROC_STOP);
    assert(send(INPUT_EV_KEY,INPUT_BTN_0,0,true,&e)==ZMK_INPUT_PROC_STOP);
    consume_tap=false;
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
    test_now+=200; // Start an independent gesture after the transition tests.
    int wheel_total=0;
    for (int i=0;i<360;i++) {
        test_now+=8;
        assert(send(INPUT_EV_REL,INPUT_REL_X,(int)round(-10*sin(i*.035)),false,&e)==1);
        int ret=send(INPUT_EV_REL,INPUT_REL_Y,(int)round(10*cos(i*.035)),true,&e);
        if (ret==0) { assert(e.code==INPUT_REL_WHEEL); wheel_total+=e.value; }
    }

    assert(wheel_total < -20 && wheel_total > -26);
    struct zmk_layer_state_changed e1={.layer=1,.state=true}; layer_changed(&e1);
    /* Layer 2 takes precedence even with layer 1 held. */
    test_now+=200;
    send(INPUT_EV_REL,INPUT_REL_X,10,false,&e);
    send(INPUT_EV_REL,INPUT_REL_Y,0,true,&e);
    int priority_wheel=0;
    test_now+=200;
    for(int i=0;i<180;i++) {
        test_now+=8;
        assert(send(INPUT_EV_REL,INPUT_REL_X,(int)round(-10*sin(i*.035)),false,&e)==1);
        if(send(INPUT_EV_REL,INPUT_REL_Y,(int)round(10*cos(i*.035)),true,&e)==0) {
            assert(e.code==INPUT_REL_WHEEL); priority_wheel+=e.value;
        }
    }
    assert(priority_wheel < -9 && ups==0 && downs==0);
    layer(false);
    for(int dir=1;dir>=-1;dir-=2) {
        test_now+=200;
        for(int i=0;i<360;i++) {
            test_now+=8;
            assert(send(INPUT_EV_REL,INPUT_REL_X,(int)round(-dir*10*sin(dir*i*.035)),false,&e)==1);
            assert(send(INPUT_EV_REL,INPUT_REL_Y,(int)round(dir*10*cos(dir*i*.035)),true,&e)==1);
        }
    }
    assert(ups>=14 && ups<=16 && downs>=14 && downs<=16 && held==0);
    assert(send(INPUT_EV_KEY,INPUT_BTN_0,1,true,&e)==0 && e.value==1);
    assert(send(INPUT_EV_KEY,INPUT_BTN_0,0,true,&e)==0 && e.value==0);
    e1.state=false; layer_changed(&e1);
    assert(send(INPUT_EV_REL,INPUT_REL_X,7,false,&e)==0 && e.value==7);
    assert(send(INPUT_EV_REL,INPUT_REL_Y,9,true,&e)==0 && e.value==9);
    puts("PASS: volume directions, paired taps, rate limit, mode priority, half sensitivity;");
    puts("PASS: layer boundaries, cursor suppression, native wheel, buttons, passthrough, rapid toggles");
}
