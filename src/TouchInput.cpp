#include "TouchInput.h"

#include "LcdPower.h"
#include "PadInput.h"

extern "C" {

TouchInput gTouchInput;

void TouchInput_Init(TouchInput *input) {
    TPCalibrateParam calibration;
    TP_Init();
    if (TP_GetUserInfo(&calibration)) {
        TP_SetCalibrateParam(&calibration);
    }
    while (TP_RequestAutoSamplingStart(0, 3, input->mSamples, 4) != TP_RESULT_SUCCESS) {
    }
    input->mPreviousTp.touch = TP_TOUCH_OFF;
    input->mTp.touch = TP_TOUCH_OFF;
    input->mTouched = FALSE;
    input->mReleased = FALSE;
    input->mMovementThreshold = 0;
}

void TouchInput_Update(TouchInput *input) {
    TPData sample;
    TP_GetLatestCalibratedPointInAuto(&sample);
    if (gPadInput.mFolded || gLcdPower.mLcdOff) {
        input->mReleased = FALSE;
        input->mTouched = FALSE;
        input->mTp.touch = TP_TOUCH_OFF;
        return;
    }
    if (sample.touch == TP_TOUCH_OFF || (sample.touch == TP_TOUCH_ON && sample.validity == TP_VALIDITY_VALID)) {
        input->mPreviousTp = input->mTp;
        input->mTp = sample;
    }
    input->mLastPoint.x = input->mPreviousTp.x;
    input->mLastPoint.y = input->mPreviousTp.y;
    input->mPoint.x = input->mTp.x;
    input->mPoint.y = input->mTp.y;
    input->mTouched = !input->mPreviousTp.touch && input->mTp.touch;
    input->mReleased = input->mPreviousTp.touch && !input->mTp.touch;
    if (input->mTouched) {
        input->mPressPoint = input->mPoint;
        return;
    }
    if (input->mTp.touch && input->mMovementThreshold > 0 &&
        MATH_ABS(input->mLastPoint.x - input->mPoint.x) < input->mMovementThreshold &&
        MATH_ABS(input->mLastPoint.y - input->mPoint.y) < input->mMovementThreshold) {
        input->mTp = input->mPreviousTp;
        input->mPoint = input->mLastPoint;
    }
}

}
