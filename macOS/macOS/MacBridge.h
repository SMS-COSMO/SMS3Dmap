#pragma once

#include "SMS3DBridge.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    SMS3DMacKeyW = 0,
    SMS3DMacKeyA,
    SMS3DMacKeyS,
    SMS3DMacKeyD,
    SMS3DMacKeySpace,
    SMS3DMacKeyShift,
    SMS3DMacKeyT,
    SMS3DMacKeySlash,
};

void SMS3DMacMouseMove(float x, float y);
void SMS3DMacMouseDown(float x, float y, bool rightButton);
void SMS3DMacMouseUp(float x, float y, bool rightButton);
void SMS3DMacScroll(float delta);
void SMS3DMacKey(int key, bool down);
void SMS3DMacReleaseKeys(void);

#ifdef __cplusplus
}
#endif
