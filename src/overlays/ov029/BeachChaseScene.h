#ifndef OV029_BEACHCHASESCENE_H
#define OV029_BEACHCHASESCENE_H

#include <nitro.h>

#include "Scene.h"
#include "Model.h"
#include "SpriteButton.h"
#include "character/SceneCharacter.h"
#include "text/MessageFile.h"
#include "text/MessageText.h"
#include "text/SpeechWindow.h"
#include "voice/TtsPlayer.h"

#include "../../scene/SceneCast.h"

class BeachChaseScene : public Scene {
public:
    BeachChaseScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void SetStep(int step);
    void Speak(int speaker, u32 message, int mode);

    /* 0x00010 */ SceneCharacter mCharacters[2];
    /* 0x05640 */ SceneCast mCast;
    /* 0x071FC */ int mStep;
    /* 0x07200 */ int mStepFrame;
    /* 0x07204 */ int mPauseFrames;
    /* 0x07208 */ int mUnknown7208;
    /* 0x0720C */ int mMessageVariant;
    /* 0x07210 */ int mPreviousVariant;
    /* 0x07214 */ int mRounds;
    /* 0x07218 */ char mSpeechText[130];
    /* 0x0729C */ TtsPlayer mTtsPlayer;
    /* 0x1BBE0 */ AnimModel mBeach;
    /* 0x1BCC0 */ SpriteButton mButtons[1];
    /* 0x1BDB4 */ u8 mUnknown1BDB4[0xC];
    /* 0x1BDC0 */ MessageFile mMessageFiles[1];
    /* 0x1BDD8 */ SpeechWindow mSpeechWindow;
    /* 0x1C3E4 */ u8 mUnknown1C3E4[0x84];
    /* 0x1C468 */ MessageText mText;
}; // 0x1CA58

#endif // OV029_BEACHCHASESCENE_H
