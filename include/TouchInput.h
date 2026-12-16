#ifndef TOUCHINPUT_H
#define TOUCHINPUT_H

#include <nitro.h>

#include "Sprite.h"

struct TouchInput {
    TPData mSamples[4];
    TPData mPreviousTp;
    TPData mTp;
    ScreenPoint mLastPoint;
    ScreenPoint mPoint;
    ScreenPoint mPressPoint;
    BOOL mTouched;
    BOOL mReleased;
    int mMovementThreshold;
};

extern "C" {
extern TouchInput gTouchInput;

void TouchInput_Init(TouchInput *input);
void TouchInput_Update(TouchInput *input);
}

#endif // TOUCHINPUT_H
