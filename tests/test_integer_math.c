#include "../firmware/App/instrument.c"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static uint32_t rng=0x12345678;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void check_root(uint64_t n) {
    uint64_t r=root64(n);
    assert(r*r<=n);
    assert(r==UINT32_MAX || (r+1)*(r+1)>n);
}
int main(void) {
    for(uint64_t n=0;n<100000;++n)check_root(n);
    for(unsigned i=0;i<100000;++i){
        uint64_t n=((uint64_t)next()<<32)|next(); check_root(n);
    }
    check_root(UINT64_MAX);
    /* All raw signed gyro words, with all three axes nonzero. */
    for(int32_t raw=-32768;raw<=32767;++raw){
        int32_t v[3]={raw*1000/131, (32767-raw)*1000/262, raw*1000/340};
        uint64_t q=squared(v);int32_t n=length(v);
        assert((uint64_t)n*n<=q && (uint64_t)(n+1)*(n+1)>q);
    }
    unsigned checked=0,near=0;
    long double max_boundary_offset=0;
    for(unsigned i=0;i<100000;++i){
        Instrument s;instrument_init(&s,0,0); s.reference[0].valid=true;
        ImuSample p={0}; int64_t dot=0;
        for(unsigned a=0;a<3;++a){
            p.accel_mg[a]=(int32_t)(next()%4000)-2000;
            s.reference[0].center[a]=(int32_t)(next()%4000)-2000;
            dot+=(int64_t)p.accel_mg[a]*s.reference[0].center[a];
        }
        uint64_t aa=squared(p.accel_mg),bb=squared(s.reference[0].center);
        instrument_imu(&s,&p,0);
        if(aa<=250000||bb<=250000){assert(!s.tilt_wait);continue;}
        long double angle=acosl((long double)dot/sqrtl((long double)aa*bb))*180/acosl(-1);
        bool expected=angle>10;
        if(s.tilt_wait!=expected){
            long double offset=fabsl(angle-10);
            if(offset>max_boundary_offset)max_boundary_offset=offset;
            assert(offset<0.001L);++near;
        } else ++checked;
    }
    /* Sweep both sides of the 10 degree boundary at all supported magnitudes. */
    for(int mag=501;mag<=2000;mag+=17)for(int step=9000;step<=11000;++step){
        long double a=step*acosl(-1)/180000;
        ImuSample p={{(int32_t)llroundl(mag*sinl(a)),0,(int32_t)llroundl(mag*cosl(a))},{0},0};
        Instrument s;instrument_init(&s,0,0);s.reference[0].valid=true;s.reference[0].center[2]=mag;
        uint64_t aa=squared(p.accel_mg),bb=squared(s.reference[0].center);
        instrument_imu(&s,&p,0);
        long double actual=acosl((long double)p.accel_mg[2]*mag/sqrtl((long double)aa*bb))*180/acosl(-1);
        if(aa<=250000)assert(!s.tilt_wait);
        else if(s.tilt_wait!=(actual>10)){assert(fabsl(actual-10)<0.001L);++near;}
        else ++checked;
    }
    printf("integer_math: 200001 root cases; 65536 gyro vectors; %u angle agreements, %u differences within 0.001 degree; random max offset %.9Lf degree\n",checked,near,max_boundary_offset);
    return 0;
}
