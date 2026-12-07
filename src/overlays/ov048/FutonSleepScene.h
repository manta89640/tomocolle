#ifndef OV048_FUTONSLEEPSCENE_H
#define OV048_FUTONSLEEPSCENE_H

#include <nitro.h>

#include "Scene.h"
#include "Model.h"
#include "SpriteButton.h"
#include "character/SceneCharacter.h"
#include "../../scene/SceneCast.h"
#include "../../scene/SceneRoom.h"

class FutonSleepScene : public Scene {
public:
    FutonSleepScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void SetStep(int step);

    /* 0x00010 */ SceneCharacter mCharacters[1];
    /* 0x02B28 */ SceneCast mCast;
    /* 0x046E4 */ int mStep;
    /* 0x046E8 */ int mStepFrame;
    /* 0x046EC */ SpriteButton mButtons[1];
    /* 0x047E0 */ u8 mUnknown047E0[0xC];
    /* 0x047EC */ SceneRoom mRoom;
    /* 0x050FC */ AnimModel mFuton;
    /* 0x051DC */ AnimModel mFutonShadow;
    /* 0x052BC */ fx32 mFutonHeight;
    /* 0x052C0 */ fx32 mTargetHeight;
    /* 0x052C4 */ u16 mBreathAngle;
    /* 0x052C6 */ u8 mUnknown052C6[2];
    /* 0x052C8 */ int mSnoreFrame;
}; // 0x52CC

#endif // OV048_FUTONSLEEPSCENE_H
