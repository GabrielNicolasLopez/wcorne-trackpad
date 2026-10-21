"""Test actual patched packet/button code with mock Zephyr reporting, and DT options.
Usage: python tests/secondary_tap_test.py <west-workspace>
"""
from pathlib import Path
import subprocess
import sys
import tempfile
import re
root = Path(sys.argv[1]) / 'cirque-input-module'
s = (root/'drivers/input/input_pinnacle.c').read_text()
normalize = s[s.index('    uint8_t btn ='):s.index('    static int16_t dx =')]
edges = s[s.index('    if (!config->no_taps &&'):s.index('    data->btn_cache = btn;')+len('    data->btn_cache = btn;')]
expressions = {n: re.search(r'\.'+n+r' = (.*?),\s*\\', s).group(1) for n in ['no_taps','no_secondary_tap','secondary_tap_enable']}
source = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define BIT(n) (1U<<(n))
#define PINNACLE_PACKET0_BTN_PRIM BIT(0)
#define PINNACLE_PACKET0_BTN_SEC BIT(1)
#define PINNACLE_PACKET0_BTN_AUX BIT(2)
#define INPUT_BTN_0 256
#define K_FOREVER 0
struct cfg { bool no_taps, no_secondary_tap, secondary_tap_enable; };
struct data { uint8_t btn_cache; };
struct event { int code,value; bool sync; } events[32];
static int count;
static void input_report_key(void *dev,int code,int value,bool sync,int timeout) {
 (void)dev; (void)timeout; events[count++]=(struct event){code,value,sync};
}
static void packet(const struct cfg *config,struct data *data,uint8_t bits) {
 uint8_t packet[1]={bits}; void *dev=0;
NORMALIZE
EDGES
}
#define DT_INST_PROP(n,p) dt_##p
static void options(void) {
 for(int bits=0;bits<8;bits++) {
  bool dt_no_taps=bits&1,dt_no_secondary_tap=bits&2,dt_secondary_tap_enable=bits&4;
  struct cfg c={.no_taps=NO_TAPS,.no_secondary_tap=NO_SECONDARY,.secondary_tap_enable=ENABLE};
  assert(c.no_taps == (dt_no_taps && !dt_secondary_tap_enable));
  assert(c.no_secondary_tap == (dt_no_secondary_tap && !dt_secondary_tap_enable));
  assert(c.secondary_tap_enable == dt_secondary_tap_enable);
 }
}
int main(void) {
 options(); struct cfg c={0,0,true}; struct data d={0};
 packet(&c,&d,1); packet(&c,&d,1); packet(&c,&d,0);
 assert(count==2 && events[0].code==256 && events[0].value==1 && events[1].value==0);
 count=0; packet(&c,&d,2); packet(&c,&d,0);
 assert(count==2 && events[0].code==257 && events[0].value==1 && events[1].value==0);
 assert(events[0].sync && events[1].sync); /* No motion required to flush. */
 count=0; packet(&c,&d,3); packet(&c,&d,0);
 assert(count==2 && events[0].code==257 && events[1].code==257);
 count=0; for(int i=0;i<5;i++){packet(&c,&d,2);packet(&c,&d,0);}
 assert(count==10 && d.btn_cache==0);
 count=0; c.secondary_tap_enable=false; packet(&c,&d,1);packet(&c,&d,0);
 assert(count==2 && !events[0].sync && !events[1].sync); /* Legacy unchanged. */
 puts("PASS: native primary/secondary, simultaneous bits, releases, repeated taps, legacy and DT options");
}
'''
source = source.replace('NORMALIZE',normalize).replace('EDGES',edges)
source = source.replace('NO_TAPS',expressions['no_taps']).replace('NO_SECONDARY',expressions['no_secondary_tap']).replace('ENABLE',expressions['secondary_tap_enable'])
# Assert button processing cannot be postponed by the existing motion rate limiter.
assert s.index('config->secondary_tap_enable, K_FOREVER)') < s.index('if (now - last_rpt_time <')
with tempfile.TemporaryDirectory(prefix='secondary-tap-') as tmp:
    c=Path(tmp)/'test.c'; exe=Path(tmp)/'test.exe'; c.write_text(source)
    subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror',str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
