/* MT-2-inspired Open Stomp high-gain distortion, v2.
 * Original behavioral DSP, not physical circuit reconstruction.
 */
#pragma once
#include "os/osfx.h"
#include <cmath>

struct MetalZoneMT2 : os::Effect<MetalZoneMT2> {
    static constexpr os::Info info = os::Info{"MT-2", os::Kind::Drive}
        .id("lib.mt-2").author("Open Stomp").version(2);

    os::Knob level{"Level", 0.0f, 1.0f, 0.40f};
    os::Knob dist{"Dist", 0.0f, 1.0f, 0.60f};
    os::Knob low{"Low", 0.0f, 1.0f, 0.50f};
    os::Knob high{"High", 0.0f, 1.0f, 0.50f};
    os::Knob middle{"Middle", 0.0f, 1.0f, 0.50f};
    os::Knob mid_freq{"Mid Freq", 0.0f, 1.0f, 0.50f};

    struct LP {
        float a=0.0f, z=0.0f;
        void set(float hz,float sr){const float w=6.28318530718f*hz;a=w/(sr+w);}
        void reset(){z=0.0f;}
        float tick(float x){z+=a*(x-z);return z;}
    };
    struct EQ {
        float b0=1.0f,b1=0.0f,b2=0.0f,a1=0.0f,a2=0.0f,z1=0.0f,z2=0.0f;
        void reset(){z1=z2=0.0f;}
        void set(float B0,float B1,float B2,float A0,float A1,float A2){
            float k=1.0f/A0;b0=B0*k;b1=B1*k;b2=B2*k;a1=A1*k;a2=A2*k;
        }
        float tick(float x){float y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
        void peak(float fs,float hz,float db,float q){
            float w=6.28318530718f*hz/fs,c=std::cos(w),s=std::sin(w);
            float A=std::pow(10.0f,db/40.0f),a=s/(2.0f*q);
            set(1.0f+a*A,-2.0f*c,1.0f-a*A,1.0f+a/A,-2.0f*c,1.0f-a/A);
        }
        void shelf(float fs,float hz,float db,bool hi){
            float w=6.28318530718f*hz/fs,c=std::cos(w),s=std::sin(w);
            float A=std::pow(10.0f,db/40.0f),t=2.0f*std::sqrt(A)*(s/1.41421356237f);
            float p=A+1.0f,m=A-1.0f;
            if(!hi)set(A*(p-m*c+t),2.0f*A*(m-p*c),A*(p-m*c-t),
                        p+m*c+t,-2.0f*(m+p*c),p+m*c-t);
            else set(A*(p+m*c+t),-2.0f*A*(m+p*c),A*(p+m*c-t),
                     p-m*c+t,2.0f*(m-p*c),p-m*c-t);
        }
    };
    LP prebass,stage1lp,interbass,stage2lp,postlp;
    EQ loweq,mideq,higheq;
    os::Smooth out;
    float g1=1.0f,g2=1.0f,dcx=0.0f,dcy=0.0f;
    float prev[6]={-1.0f,-1.0f,-1.0f,-1.0f,-1.0f,-1.0f};

    static float clip(float x,float ceiling){
        float a=x<0.0f?-x:x;
        return x/(1.0f+a/ceiling);
    }
    void init(os::Host &){
        float sr=fs();if(sr<=0.0f)return;
        prebass.set(90.0f,sr);stage1lp.set(6000.0f,sr);
        interbass.set(135.0f,sr);stage2lp.set(5200.0f,sr);
        postlp.set(7500.0f,sr);
        knobs_changed();
    }
    void reset(){
        prebass.reset();stage1lp.reset();interbass.reset();stage2lp.reset();postlp.reset();
        loweq.reset();mideq.reset();higheq.reset();dcx=dcy=0.0f;out.reset();
    }
    void knobs_changed(){
        float sr=fs();if(sr<=0.0f)return;
        float d=os::clamp(float(dist),0.0f,1.0f);
        float f=os::clamp(float(mid_freq),0.0f,1.0f);
        // The prior revision barely clipped low-amplitude guitar DI signals.
        g1=10.0f+220.0f*d*d;
        g2=3.0f+45.0f*d*d;
        float maxhz=0.45f*sr;
        loweq.shelf(sr,os::clamp(115.0f,20.0f,maxhz),
                    30.0f*(float(low)-0.5f),false);
        mideq.peak(sr,os::clamp(200.0f*std::pow(25.0f,f),20.0f,maxhz),
                   30.0f*(float(middle)-0.5f),1.05f);
        higheq.shelf(sr,os::clamp(3200.0f,20.0f,maxhz),
                     30.0f*(float(high)-0.5f),true);
        float l=os::clamp(float(level),0.0f,1.0f);
        out.to(5.0f*l*l);
    }
    void block(){
        // Poll all knobs at each block: refresh DSP even when the runtime does
        // not automatically invoke a custom knobs_changed() callback.
        const float now[6]={float(level),float(dist),float(low),
                            float(high),float(middle),float(mid_freq)};
        bool changed=false;
        for(int i=0;i<6;++i){if(now[i]!=prev[i])changed=true;prev[i]=now[i];}
        if(changed)knobs_changed();
        out.glide(glide_k());
    }
    void run(const float *x,float *y,int n){
        for(int i=0;i<n;++i){
            float a=x[i]-prebass.tick(x[i]);
            float v=stage1lp.tick(clip(g1*a,0.45f));
            a=v-interbass.tick(v);
            v=stage2lp.tick(clip(g2*a,0.35f));
            v=postlp.tick(v);
            v=loweq.tick(v);v=mideq.tick(v);v=higheq.tick(v);
            float dc=v-dcx+0.999f*dcy;dcx=v;dcy=dc;
            y[i]=dc*out.at(frac(i));
        }
    }
};
OS_EFFECT(MetalZoneMT2)
