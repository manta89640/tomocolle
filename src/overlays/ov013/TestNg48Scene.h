#ifndef OV013_TESTNG48SCENE_H
#define OV013_TESTNG48SCENE_H

#include <nitro.h>

#include "Scene.h"
#include "SpriteButton.h"
#include "character/SceneCharacter.h"
#include "text/MessageFile.h"
#include "text/MessageText.h"
#include "text/SpeechWindow.h"
#include "voice/TtsPlayer.h"

#include "../../scene/SceneCast.h"

class TestNg48Scene : public Scene {
public:
    TestNg48Scene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void UpdateEffectPosition();
    void Speak(int speaker, u32 message, int mode);

    /* 0x00010 */ SceneCharacter mCharacters[1];
    /* 0x02B28 */ SceneCast mCast;
    /* 0x046E4 */ char mSpeechText[514];
    /* 0x048E8 */ TtsPlayer mTtsPlayer;
    /* 0x1922C */ Sprite mEffects[2];
    /* 0x19384 */ MessageFile mMessageFiles[1];
    /* 0x1939C */ SpeechWindow mSpeechWindow;
    /* 0x199A8 */ u8 mUnknown199A8[0x204];
    /* 0x19BAC */ MessageText mText;
    /* 0x1A19C */ SpriteButton mButtons[1];
    /* 0x1A290 */ u8 mUnknown1A290[0xC];
}; // 0x1A29C

#endif // OV013_TESTNG48SCENE_H
