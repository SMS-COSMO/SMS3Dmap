#pragma once
#include <cmath>
#include <algorithm>

// Measure delivered intervals, not the requested refresh rate. Hysteresis avoids oscillating.
struct FrameBudget {
    static constexpr int target=60;
    int level=0, frames=0, missed=0, stable=0, cooldown=0, deviceFloor=0;
    // On the measured 2778x1284 phone, full quality cost 2-6 fps. Keep text native.
    void configure(bool calibrated,bool smooth){
        deviceFloor=calibrated?2:0;
        if(!smooth)level=std::max(level,deviceFloor);
        resetWindow();
    }
    void resetWindow(){frames=missed=stable=0;cooldown=12;}
    void tick(double seconds,int thermalFloor,bool smooth=false){
        if(!smooth)thermalFloor=std::max(thermalFloor,deviceFloor);
        if(level<thermalFloor){level=thermalFloor;resetWindow();}
        if(!(seconds>0) || seconds>.32){resetWindow();return;}
        if(cooldown){--cooldown;return;}
        if(seconds>1.28/target)++missed;
        if(++frames<36)return;
        if(missed>=4 && level<3){++level;resetWindow();return;}
        stable=(missed<=1)?stable+1:0;
        if(stable>=12 && level>thermalFloor){--level;resetWindow();return;}
        frames=missed=0;
    }
    float scale(int w,int h)const{
        constexpr float pixels[]={1944000.f,1440000.f,1060000.f,795000.f};
        constexpr float cap[]={1.f,.90f,.79f,.69f};
        return std::min(cap[level],std::sqrt(pixels[level]/(float(w)*float(h))));
    }
};
inline FrameBudget frameBudget;
