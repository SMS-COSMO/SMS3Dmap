#pragma once
#include <cstdint>

// UIKit uses USB HID keycodes. Keep the physical key state separate from joystick and touch.
struct IOSControls {
    uint16_t held=0;
    bool jumpEdge=false;
    enum { Space=1, Forward=2, Back=4, Left=8, Right=16, UpArrow=32, DownArrow=64,
           LeftArrow=128, RightArrow=256, LShift=512, RShift=1024 };
    static uint16_t mask(int usage){
        switch(usage){
        case 0x2c:return Space;
        case 0x1a:return Forward;
        case 0x16:return Back;
        case 0x04:return Left;
        case 0x07:return Right;
        case 0x52:return UpArrow;
        case 0x51:return DownArrow;
        case 0x50:return LeftArrow;
        case 0x4f:return RightArrow;
        case 0xe1:return LShift;
        case 0xe5:return RShift;
        default:return 0;
        }
    }
    void reset(){held=0;jumpEdge=false;}
    bool key(int usage,bool down,bool enabled){
        if(!enabled){reset();return false;}
        auto bit=mask(usage);
        if(!bit)return false;
        if(down){
            if(bit==Space && !(held&Space))jumpEdge=true;
            held|=bit;
        }else held&=~bit;
        return true;
    }
    bool takeJump(){bool was=jumpEdge;jumpEdge=false;return was;}
    int advance() const{return !!(held&(Forward|UpArrow))-!!(held&(Back|DownArrow));}
    int strafe() const{return !!(held&(Right|RightArrow))-!!(held&(Left|LeftArrow));}
};
inline IOSControls iosControls;
