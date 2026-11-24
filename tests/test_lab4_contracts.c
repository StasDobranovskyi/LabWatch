#include "support.h"
#include "flash_fake.h"
#include <stdio.h>

static void prepare(Instrument *s,Trace *trace,LwMode mode) {
    memset(trace,0,sizeof *trace);instrument_init(s,capture,trace);
    light_ready(s,0);reference(s,250,false);
    if(mode==LW_WORK) {
        assert(instrument_command(s,"mode work",11000));reference(s,11020,true);
    } else if(mode==LW_SERVICE)assert(instrument_command(s,"mode service",11000));
    trace->count=0;
}
static void combined(LwMode mode,bool orientation) {
    Instrument s;Trace trace;prepare(&s,&trace,mode);
    uint32_t now=30000;
    for(unsigned trial=0;trial<32;++trial) {
        unsigned begin=trace.count;
        instrument_pir(&s,true,now);instrument_pir(&s,true,now+1);
        ImuSample sample=upright();sample.accel_mg[0]=orientation?200:1600;
        sample.accel_mg[2]=orientation?980:1000;
        for(unsigned n=0;n<14;++n) {
            instrument_imu(&s,&sample,now+n*50);
            instrument_adc(&s,2200,now+n*50);
        }
        bool seen_pir=false,seen_motion=false,seen_light=false;
        for(unsigned n=begin;n<trace.count;++n) {
            LwRecord *r=&trace.rows[n];
            assert(r->mode==mode);
            if(r->event==LW_OPERATOR){assert(!seen_pir&&r->level==LW_INFO);seen_pir=true;}
            if(r->event==(orientation?LW_ORIENTATION:LW_SHOCK)) {
                assert(r->level==(mode==LW_SERVICE?LW_INFO:LW_ALARM));seen_motion=true;
            }
            if(r->event==LW_COVER) {
                assert(r->level==(mode==LW_SERVICE?LW_INFO:LW_ALARM));seen_light=true;
            }
        }
        assert(seen_pir&&seen_motion&&seen_light);
        instrument_pir(&s,false,now+700);
        sample=upright();
        for(unsigned n=0;n<14;++n) {
            instrument_imu(&s,&sample,now+700+n*50);
            instrument_adc(&s,1000,now+700+n*50);
        }
        now+=2000;
    }
    if(mode==LW_SERVICE) {
        assert(!s.alarm);
        assert(instrument_command(&s,"mode idle",now));
        assert(!s.reference[0].valid&&!s.reference[1].valid);
    }
    printf("COMBO mode=%s signals=PIR+%s+light trials=32 distinct_records=verified\n",instrument_mode(mode),orientation?"orientation":"shock");
}
static void incomplete_control(LwMode mode) {
    Instrument s;Trace trace;prepare(&s,&trace,mode);
    uint32_t now=30000;
    instrument_fault(&s,true,true,now);
    instrument_pir(&s,true,now);
    for(unsigned n=0;n<20;++n)instrument_adc(&s,2200,now+n*50);
    assert(s.light==2200&&events(&trace,LW_OPERATOR)==1&&events(&trace,LW_IMU_FAULT)==1);
    assert(events(&trace,LW_SHOCK)==0&&events(&trace,LW_ORIENTATION)==0);
    instrument_fault(&s,true,false,now+1100);
    ImuSample sample=upright();instrument_imu(&s,&sample,now+1120);
    assert(events(&trace,LW_IMU_RECOVER)==1&&events(&trace,LW_CAL_REQUIRED)==1);
    /* Raw ADC continues; classification waits for a valid reference by design. */
    assert(events(&trace,LW_COVER)==0);
    printf("COMBO mode=%s signals=PIR+IMUfault+light raw_adc=2200 classified_light=paused calibration_required=verified\n",instrument_mode(mode));
}
int main(void) {
    for(LwMode mode=LW_IDLE;mode<=LW_SERVICE;++mode) {
        combined(mode,false);combined(mode,true);incomplete_control(mode);
    }
    puts("Lab4 product contracts: 192 simultaneous event groups, 3 fault/recovery combinations passed (HOST)");
    return 0;
}
