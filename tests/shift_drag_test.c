#include <assert.h>
#include <stdio.h>
#include "../src/shift_drag.c"
static int64_t now=1000;
static int layer, button_refs, middle_refs, right_refs, mouse_reports;
static bool host_shift;
int64_t k_uptime_get(void) {return now;}
int zmk_keymap_highest_layer_active(void) {return layer;}
int raise_zmk_keycode_state_changed_from_encoded(uint32_t key,bool pressed,int64_t time) {
    (void)time;
    assert(key==LSHFT); assert(host_shift!=pressed); host_shift=pressed; return 0;
}
int zmk_hid_mouse_button_press(int button) {
    if (button==0) {button_refs++;}
    else if (button==2) {assert(!host_shift && !middle_refs); middle_refs++;}
    else {assert(button==1 && !right_refs); right_refs++;}
    return 0;
}
int zmk_hid_mouse_button_release(int button) {
    if (button==0) {assert(button_refs>0); button_refs--;}
    else if (button==2) {assert(middle_refs==1 && !host_shift); middle_refs--;}
    else {assert(button==1 && right_refs==1); right_refs--;}
    return 0;
}
int zmk_endpoints_send_mouse_report(void) {mouse_reports++;return 0;}
static void key(bool down) {
    struct zmk_behavior_binding_event e={0};
    if(down) shift_drag_api.binding_pressed(NULL,e); else shift_drag_api.binding_released(NULL,e);
}
static void move(int code,int value) {
    struct input_event e={.type=INPUT_EV_REL,.code=code,.value=value,.sync=true};
    now+=8; assert(!shift_drag_track(&e)); assert(e.code==code && e.value==value);
}
static bool tap(int code, bool down) {
    struct input_event e={.type=INPUT_EV_KEY,.code=code,.value=down,.sync=true};
    return shift_drag_track(&e);
}
static void change_layer(int target) {
    struct zmk_layer_state_changed e={.layer=target ? target : layer,.state=target!=0};
    layer=target; drag_layer_changed(&e);
}
int main(void) {
    change_layer(2); assert(tap(INPUT_BTN_0,true));
    assert(right_refs==1 && !button_refs);
    change_layer(0); assert(right_refs==1);
    assert(tap(INPUT_BTN_0,false)); assert(!right_refs);
    change_layer(2); assert(tap(INPUT_BTN_0,true));
    assert(tap(INPUT_BTN_0,true) && right_refs==1);
    assert(tap(INPUT_BTN_0,false) && !right_refs);
    change_layer(0); key(true); assert(tap(INPUT_BTN_0,true));
    assert(middle_refs==1 && !right_refs && !host_shift);
    assert(tap(INPUT_BTN_0,false)); key(false);
    assert(!middle_refs);
    mouse_reports=0;
    key(true); assert(host_shift && !button_refs); key(false);
    assert(!host_shift && mouse_reports==0); /* No trackpad: ordinary Shift. */
    now+=200; key(true); move(INPUT_REL_X,0); assert(host_shift);
    move(INPUT_REL_X,1); move(INPUT_REL_Y,1); assert(host_shift && !button_refs);
    move(INPUT_REL_X,1); assert(!host_shift && button_refs==1 && mouse_reports==1);
    now+=2000; move(INPUT_REL_Y,8); assert(button_refs==1); /* Reposition freely. */
    button_refs++; /* Native tap holds its own reference. */
    button_refs--; assert(button_refs==1); /* Native release must not end drag. */
    key(false); assert(!host_shift && !button_refs && mouse_reports==2);
    now+=200; key(true); move(INPUT_REL_X,5); assert(dragging);
    change_layer(2); assert(!dragging && !button_refs && host_shift);
    move(INPUT_REL_X,20); assert(!button_refs && host_shift); key(false);
    change_layer(0); now+=200; move(INPUT_REL_X,10); key(true);
    move(INPUT_REL_X,20); assert(!button_refs && host_shift); /* Shift after motion. */
    now+=200; move(INPUT_REL_Y,5); assert(button_refs==1 && !host_shift); key(false);
    for(int l=1;l<=3;l++) {
        change_layer(l); now+=200; key(true); move(INPUT_REL_X,10);
        assert(host_shift && !button_refs); key(false);
    }
    change_layer(0); now+=200; key(true); move(INPUT_REL_Y,5); key(false);
    assert(!host_shift && !button_refs && !held && !dragging);
    /* Ordinary taps, including a press preceding Shift, retain their mapping. */
    assert(!tap(INPUT_BTN_0,true));
    key(true); assert(!tap(INPUT_BTN_0,false)); key(false);
    assert(!middle_refs && !button_refs);
    for (int i=0;i<3;i++) {
        now+=200; key(true); move(INPUT_REL_X,1);
        assert(tap(INPUT_BTN_0,true));
        assert(middle_refs==1 && !host_shift && !button_refs);
        assert(tap(INPUT_BTN_0,true)); /* Duplicate press adds no reference. */
        move(INPUT_REL_Y,8); assert(!dragging && middle_refs==1);
        assert(tap(INPUT_BTN_0,false));
        assert(!middle_refs && host_shift && !button_refs);
        key(false);
    }
    now+=200; key(true); assert(tap(INPUT_BTN_0,true));
    key(false); assert(middle_refs==1 && !host_shift);
    assert(tap(INPUT_BTN_0,false)); assert(!middle_refs && !host_shift);
    /* Repressing Shift during the native pulse must not modify middle-up. */
    key(true); assert(tap(INPUT_BTN_0,true)); key(false); key(true);
    assert(!host_shift); assert(tap(INPUT_BTN_0,false)); assert(host_shift); key(false);
    key(true); assert(tap(INPUT_BTN_0,true)); change_layer(2);
    assert(!host_shift && middle_refs==1);
    assert(tap(INPUT_BTN_0,false)); assert(host_shift && !middle_refs); key(false);
    for (int l=1;l<=3;l++) {
        change_layer(l); key(true);
        assert(tap(INPUT_BTN_0,true)==(l==2));
        assert(tap(INPUT_BTN_0,false)==(l==2));
        assert(host_shift && !middle_refs); key(false);
    }
    change_layer(0); now+=200; key(true);
    assert(!tap(INPUT_BTN_0+1,true)); assert(!tap(INPUT_BTN_0+1,false));
    assert(host_shift && !middle_refs); /* Native secondary tap unchanged. */
    move(INPUT_REL_X,5); assert(dragging);
    assert(!tap(INPUT_BTN_0,true)); assert(!tap(INPUT_BTN_0,false));
    assert(!middle_refs && button_refs==1); key(false);
    assert(!held && !host_shift && !button_refs && !middle_refs && !primary_down);
    puts("PASS: MO0 Shift drag and middle tap, layer 2 right tap, matched releases, duplicate presses, layer changes, normal/secondary taps and gesture ordering");
}
