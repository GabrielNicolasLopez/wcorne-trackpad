#include "../src/circular_scroll.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define PI 3.14159265358979323846
static const struct circular_config cfg = {PI / 12, 180, 16, 8};
static int path(double rx, double ry, double growth, double wobble, int direction, int dt,
                int rotation) {
    struct circular_state s = {0};
    double px = rx, py = 0;
    int total = 0, reports = 0;
    for (int i = 1; i <= 720; i++) {
        double a = direction * i * 2 * PI / 180;
        double r = 1 + growth * i / 720.0 + wobble * sin(3 * a);
        double x = round(rx * r * cos(a)), y = round(ry * r * sin(a));
        int dx = x - px, dy = y - py;
        px = x; py = y;
        int step = circular_sample(&s, &cfg, rotation ? -dy : dx,
                                   rotation ? dx : dy, i * dt);
        assert(abs(step) <= 8);
        total += step;
        reports += step != 0;
    }
    printf("path %.0f/%.0f growth %.1f wobble %.1f dir %d dt %d: %d ticks (%d reports)\n",
           rx, ry, growth, wobble, direction, dt, total, reports);
    assert(total * direction < -65 && total * direction > -110);
    return total;
}
int main(void) {
    path(12,12,0,0,1,8,0); path(12,12,0,0,-1,8,0);
    path(120,120,0,0,1,8,0); path(120,30,0,0,1,8,0);
    path(60,60,0,.2,1,8,0); path(30,30,2,0,1,8,0);
    path(90,90,-.8,0,1,8,0); path(60,60,0,0,1,8,1);
    int slow = path(60,60,0,0,1,24,0);
    int fast = path(60,60,0,0,1,4,0);
    assert(abs(slow-fast) <= 2); /* Same angle, different time: no acceleration. */
    struct circular_state s = {0}; int forward=0, reverse=0;
    for (int i=0; i<360; i++) {
        double a=i*2*PI/180;
        forward += circular_sample(&s,&cfg,round(-10*sin(a)),round(10*cos(a)),i*8);
    }
    for (int i=0; i<360; i++) {
        double a=-i*2*PI/180;
        reverse += circular_sample(&s,&cfg,round(10*sin(a)),round(-10*cos(a)),(360+i)*8);
    }
    assert(forward < -40 && reverse > 40);
    assert(circular_sample(&s,&cfg,10,0,10000)==0);
    assert(circular_sample(&s,&cfg,0,0,11000)==0);
    assert(circular_sample(&s,&cfg,-10,0,12000)==0);
    circular_reset(&s);
    for(int i=0;i<1000;i++) assert(circular_sample(&s,&cfg,1,0,13000+i*8)==0);
    struct circular_state full={0}, half={0};
    struct circular_config half_cfg=cfg; half_cfg.radians_per_step*=2;
    int full_ticks=0, half_ticks=0;
    for(int i=0;i<720;i++) {
        int dx=round(-10*sin(i*2*PI/180)),dy=round(10*cos(i*2*PI/180));
        full_ticks+=circular_sample(&full,&cfg,dx,dy,i*8);
        half_ticks+=circular_sample(&half,&half_cfg,dx,dy,i*8);
    }
    assert(abs(full_ticks-2*half_ticks)<=1);
    puts("PASS: directions, reversal, sizes, ellipse, irregular, spirals, speed, rotation, pause, straight line");
}

