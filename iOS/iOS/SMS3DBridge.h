#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int32_t id;
    float x;
    float y;
} SMS3DTouchPoint;

enum {
    SMS3DTouchDown = 0,
    SMS3DTouchMove = 1,
    SMS3DTouchUp = 2,
    SMS3DTouchCancel = 3,
};

void SMS3DSetPaths(const char *resourcePath, const char *documentsPath);
bool SMS3DStart(int width, int height);
void SMS3DStop(void);
void SMS3DSetActive(bool active);
void SMS3DResize(int width, int height);
void SMS3DRender(void);
bool SMS3DPhysicalKey(int usage, bool down);
void SMS3DReleaseKeys(void);
bool SMS3DIsReady(void);
bool SMS3DSmoothEdges(void);
void SMS3DFrameTick(double seconds, int thermalFloor);
void SMS3DDisableSmoothEdges(void);
const char *SMS3DLastError(void);
void SMS3DTouch(int action, int changedIndex, const SMS3DTouchPoint *points, int count);

bool SMS3DTextInputActive(void);
uint32_t SMS3DTextInputRevision(void);
uint32_t SMS3DTextInputKeyboardRequest(void);
const char *SMS3DTextInputText(void);
void SMS3DTextInputUpdate(const char *utf8Text, int cursorByteOffset);
void SMS3DTextInputSubmit(void);
void SMS3DTextInputCancel(void);
void SMS3DSetKeyboardHeight(int height);

bool SMS3DCopyTextToClipboard(const char *utf8Text);
const char *SMS3DGetTextFromClipboard(void);
bool SMS3DOpenExternalURL(const char *utf8URL);
bool SMS3DShareFile(const char *utf8Path);
void SMS3DPickTextFiles(void);
int SMS3DImportState(void);
const char *SMS3DImportedText(void);

void SMS3DStartLocationUpdates(void);
bool SMS3DLocationReady(void);
double SMS3DLocationLatitude(void);
double SMS3DLocationLongitude(void);
double SMS3DLocationAccuracy(void);

void SMS3DSetRootViewController(void *viewController);

#ifdef __cplusplus
}
#endif
