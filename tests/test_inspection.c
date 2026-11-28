#include "app.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {uint32_t time; Mode mode; const char *name, *level; int value;} Event;
static Event logbook[100];
static unsigned count;
static void note(uint32_t t, Mode m, const char *source, const char *ev, const char *level, int v) {
    (void)source;
    assert(count < 100);
    logbook[count++] = (Event){t,m,ev,level,v};
    printf("%u,%s,%s,%s,%d\n",(unsigned)t,mode_name(m),ev,level,v);
}
static void last(const char *ev, const char *level, int v) {
    assert(count);
    const Event *e=&logbook[count-1];
    assert(!strcmp(e->name,ev) && !strcmp(e->level,level) && e->value==v);
}
static void train(Instrument *m,uint32_t start,int noise) {
    command(m,start,"calibrate");
    for(int j=0;j<=500;++j) {
        ImuSample s={.accel_mg={j%2 ? noise : -noise,0,1000}};
        movement(m,start+20u*j,&s);
    }
}
int main(void) {
    Instrument m={.record=note};
    ImuSample upright={.accel_mg={0,0,1000}}, tilted={.accel_mg={259,0,966}};
    train(&m,0,12); last("reference_mg","INFO",192);
    command(&m,10001,"mode work"); assert(m.mode==WORK && !m.ref[WORK].valid);
    train(&m,10100,88); last("reference_mg","INFO",268);
    /* Replay one accepted work envelope after learning, then introduce movement. */
    unsigned quiet_count=count;
    for (unsigned j=0;j<50;++j) {
        ImuSample cycle={.accel_mg={j%2 ? 83 : -83,0,1000}};
        movement(&m,20101+j,&cycle);
    }
    assert(count==quiet_count);
    ImuSample work_impulse={.accel_mg={340,0,1000}};
    movement(&m,20160,&work_impulse);
    last("impact_mg","ALARM",340);
    train(&m,20200,277); assert(!m.ref[WORK].valid);
    command(&m,30201,"mode idle"); assert(m.ref[IDLE].valid);
    unsigned before=count;
    motion_pin(&m,30300,true); motion_pin(&m,30304,true);
    cover(&m,30300,1300); cover(&m,30499,1371); assert(count==before+1);
    movement(&m,30500,&tilted); last("impact_mg","ALARM",259);
    cover(&m,30500,1449); last("light_enter","ALARM",1449);
    movement(&m,30999,&tilted); assert(count==before+3);
    movement(&m,31000,&tilted); last("instrument_motion","ALARM",500);
    movement(&m,31100,&upright); motion_pin(&m,31100,false);
    command(&m,31200,"mode service");
    cover(&m,31200,2500); cover(&m,31400,2450); last("light_leave","INFO",2450);
    cover(&m,31500,1300); cover(&m,31700,1200); last("light_enter","INFO",1200);
    train(&m,32000,0); movement(&m,42100,&tilted); last("impact_mg","INFO",259);
    command(&m,42200,"mode idle"); assert(!m.ref[IDLE].valid && !m.ref[WORK].valid);
    command(&m,42300,"mode on"); assert(m.mode==IDLE); last("unknown_command","ERROR",0);
    command(&m,42400,"calibrate"); lost_frame(&m,42420); assert(!m.learning);
    train(&m,UINT32_MAX-7000u,5); last("reference_mg","INFO",185);
    ImuSample rotating = {.accel_mg={313,-188,938}, .gyro_mdps={9000,-13000,0}};
    command(&m,5000,"calibrate");
    for (unsigned t=5000;t<=15000;t+=20) movement(&m,t,&rotating);
    assert(!m.ref[IDLE].valid);
    puts("inspection: all assertions passed");
    return 0;
}
