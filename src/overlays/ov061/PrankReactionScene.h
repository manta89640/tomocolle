#ifndef OV061_PRANKREACTIONSCENE_H
#define OV061_PRANKREACTIONSCENE_H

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
#include "../../scene/SceneRoom.h"

class PrankReactionScene : public Scene {
public:
    PrankReactionScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void SetStep(int step);
    void Speak(int speaker, u32 message, int mode);

    /* 0x00010 */ SceneCharacter mCharacters[1];
    /* 0x02B28 */ SceneCast mCast;
    /* 0x046E4 */ int mStep;
    /* 0x046E8 */ int mStepFrame;
    /* 0x046EC */ int mPauseFrames;
    /* 0x046F0 */ int mResponse;
    /* 0x046F4 */ char mSpeechText[130];
    /* 0x04778 */ TtsPlayer mTtsPlayer;
    /* 0x190BC */ SpriteButton mButtons[1];
    /* 0x191B0 */ u8 mUnknown191AC[0xC];
    /* 0x191BC */ MessageFile mMessageFiles[1];
    /* 0x191D4 */ SpeechWindow mSpeechWindow;
    /* 0x197E0 */ u8 mUnknown197DC[0x84];
    /* 0x19864 */ MessageText mText;
    /* 0x19E54 */ SceneRoom mRoom;
    /* 0x1A764 */ Sprite mPromptSprites[2];
    /* 0x1A8BC */ AnimModel mCheekShadow[1];
}; // 0x1A99C

#endif // OV061_PRANKREACTIONSCENE_H
