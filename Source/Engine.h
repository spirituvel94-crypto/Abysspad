#pragma once
#include <cmath>
#include <algorithm>
#include <vector>

enum P { Texture,Drone,Detune,Noise,Shimmer,Motion,Speed,Cutoff,Reso,Attack,Release,Grit,Echo,Space,Width,Volume,NumP };

struct AbyssLine { std::vector<float> d; size_t i=0; float z=0;
    void size(float n){ d.assign((size_t)n+1,0.f); i=0; z=0; }
    float read() const { return d[i]; }
    void write(float x){ d[i]=x; i=(i+1)%d.size(); } };

struct Engine {
    static constexpr float TAU=6.2831853f;
    float p[NumP]={}, sr=48000, lfoPh=0, noiseBp=0, noiseLp=0, f1[2]={}, f2[2]={};
    unsigned seed=1;
    struct Voice { int note=-1; bool held=false; float amp=0; float ph[3]={}, sub=0, fifth=0, hi=0, mod=0; } v[8];
    double beat=0; int next=0; AbyssLine echo[2], comb[2][4], all[2][2];

    void prepare(double rate){ sr=(float)rate; reset(); }
    void reset(){ for(auto&x:v)x={}; lfoPh=noiseBp=noiseLp=0; f1[0]=f1[1]=f2[0]=f2[1]=0;
        const float c[]={0.0297f,0.0371f,0.0411f,0.0437f}, a[]={0.005f,0.0017f};
        for(int s=0;s<2;++s){ echo[s].size(sr*2); for(int k=0;k<4;++k)comb[s][k].size(sr*c[k]*(1.3f+s*0.07f)); for(int k=0;k<2;++k)all[s][k].size(sr*a[k]*(1+s*0.1f)); } }
    void noteOn(int n){ auto*t=&v[next]; for(auto&x:v)if(!x.held&&x.amp<0.001f){t=&x;break;}
        next=(next+1)%8; float keep=t->amp; *t={}; t->note=n; t->held=true; t->amp=keep; t->ph[1]=0.33f; t->ph[2]=0.67f; }
    void noteOff(int n){ for(auto&x:v)if(x.note==n)x.held=false; }

    static int step(float x,int n){ return (int)std::lround(x*(n-1)); }
    static float wrap(float& ph,float inc){ ph+=inc; ph-=std::floor(ph); return ph; }
    float wave(float ph,float mod) const {
        float s=std::sin(TAU*ph);
        switch(step(p[Texture],5)){
            case 0: return 0.6f*s+0.3f*std::sin(TAU*3*ph+mod*3)+0.2f*std::sin(TAU*5*ph-mod*2);   // choir
            case 1: return std::sin(TAU*ph+1.6f*std::sin(TAU*4*ph+mod*2));                        // glass
            case 2: return 2*ph-1;                                                                // saw cloud
            case 3: return std::sin(TAU*ph+2.5f*(0.5f+0.5f*mod)*std::sin(TAU*1.41f*ph));          // dark bell
            default: return std::tanh(3*s)-0.5f*std::sin(TAU*2*ph);                               // hollow
        }
    }
    void process(float bpm,float& outL,float& outR){
        wrap(lfoPh,(0.02f+p[Speed]*p[Speed]*4)/sr);
        float lfo=std::sin(TAU*lfoPh);
        float att=1/(sr*(0.01f+p[Attack]*p[Attack]*8)), rel=std::exp(-1/(sr*(0.05f+p[Release]*p[Release]*5)));
        float L=0,R=0, det=p[Detune]*0.015f;
        seed=seed*1664525u+1013904223u; float white=(seed>>8)/8388608.f-1;
        float env=0;
        for(auto&x:v){
            if(!x.held&&x.amp<0.0001f) continue;
            x.amp=x.held?std::min(1.f,x.amp+att):x.amp*rel;
            float inc=440*std::pow(2.f,(x.note-69)/12.f)/sr;
            float a=wave(wrap(x.ph[0],inc*(1-det)),lfo), b=wave(wrap(x.ph[1],inc),-lfo), c=wave(wrap(x.ph[2],inc*(1+det)),lfo*0.5f);
            float low=(std::sin(TAU*wrap(x.sub,inc*0.5f))+0.6f*std::sin(TAU*wrap(x.fifth,inc*1.4983f)))*p[Drone];
            float hi=std::sin(TAU*wrap(x.hi,std::min(inc*2.003f,0.45f))+2*std::sin(TAU*wrap(x.mod,inc*0.01f)))*p[Shimmer]*(0.5f+0.5f*lfo);
            float w=p[Width];
            L+=x.amp*((a*(1+w)+b+c*(1-w))/3+low*0.6f+hi*0.4f*(1-w*0.5f));
            R+=x.amp*((a*(1-w)+b+c*(1+w))/3+low*0.6f+hi*0.4f);
            env=std::max(env,x.amp);
        }
        // wind: band-passed noise that sweeps with the motion LFO
        float nf=0.02f+0.08f*(0.5f+0.5f*lfo);
        noiseLp+=nf*noiseBp; noiseBp+=nf*(white-noiseLp-0.3f*noiseBp);
        L+=noiseBp*p[Noise]*env*0.3f; R+=noiseLp*p[Noise]*env*0.3f;
        float k=0.5f+p[Grit]*8;
        float fc=std::clamp(80*std::pow(150.f,p[Cutoff])*std::pow(2.f,lfo*p[Motion]*2),40.f,sr*0.16f);
        float g=2*std::sin(3.14159265f*fc/sr), q=1.6f-p[Reso]*1.45f;
        float* io[2]={&L,&R};
        for(int s=0;s<2;++s){
            float x=std::tanh(*io[s]*0.4f*k)/std::tanh(k);
            f2[s]+=g*f1[s]; f1[s]+=g*(x-f2[s]-q*f1[s]); *io[s]=f2[s];
        }
        // ping-pong echo, dotted eighth
        size_t len=echo[0].d.size(), dl=std::min(len-1,(size_t)(sr*45.f/bpm));
        float e[2]; for(int s=0;s<2;++s) e[s]=echo[s].d[(echo[s].i+len-dl)%len];
        echo[0].write(L+e[1]*0.55f); echo[1].write(R*0.3f+e[0]*0.55f);
        L+=e[0]*p[Echo]; R+=e[1]*p[Echo];
        // reverb
        for(int s=0;s<2;++s){
            float in=*io[s], wet=0, fb=0.8f+p[Space]*0.17f;
            for(auto&c:comb[s]){ float y=c.read(); c.z+=0.5f*(y-c.z); c.write(in+c.z*fb); wet+=y; }
            wet*=0.18f;
            for(auto&a:all[s]){ float y=a.read(); a.write(wet+y*0.5f); wet=y-wet; }
            *io[s]=std::tanh(in*(1-p[Space]*0.6f)+wet*p[Space]*1.2f)*p[Volume];
        }
        outL=L; outR=R;
    }
};
