#ifndef OV022_SCENE45_H
#define OV022_SCENE45_H

#include <nitro.h>

#include "Scene.h"
#include "character/SceneCharacter.h"
#include "voice/TtsPlayer.h"

#include "../../scene/SceneCast.h"

class Scene45 : public Scene {
public:
    Scene45(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void SetSpeechStep(int step);

    /* 0x00010 */ SceneCharacter mCharacters[2];
    /* 0x05640 */ SceneCast mCast;
    /* 0x071FC */ int mSpeechStep;
    /* 0x07200 */ int mUnknown07200;
    /* 0x07204 */ int mCorrectionCount;
    /* 0x07208 */ char mSpeechText[130];
    /* 0x0728C */ TtsPlayer mTtsPlayer;
    /* 0x1BBD0 */ BOOL mSpeechStarted;
    /* 0x1BBD4 */ u8 mUnknown1BBD4[0x18];
}; // 0x1BBEC

#endif // OV022_SCENE45_H
