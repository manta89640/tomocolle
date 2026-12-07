#ifndef OV062_WINKPRACTICESCENE_H
#define OV062_WINKPRACTICESCENE_H

#include <nitro.h>

#include "Scene.h"
#include "SpriteButton.h"
#include "character/SceneCharacter.h"
#include "text/MessageFile.h"
#include "text/MessageText.h"
#include "text/SpeechWindow.h"
#include "voice/TtsPlayer.h"

#include "../../scene/SceneCast.h"
#include "../../scene/SceneRoom.h"

class WinkPracticeScene : public Scene {
public:
    WinkPracticeScene(int sceneId);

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
    /* 0x046EC */ char mSpeechText[130];
    /* 0x04770 */ TtsPlayer mTtsPlayer;
    /* 0x190B4 */ SpriteButton mButtons[1];
    /* 0x191A8 */ u8 mUnknown191A8[0xC];
    /* 0x191B4 */ MessageFile mMessageFiles[1];
    /* 0x191CC */ SpeechWindow mSpeechWindow;
    /* 0x197D8 */ u8 mUnknown197D8[0x84];
    /* 0x1985C */ MessageText mText;
    /* 0x19E4C */ SceneRoom mRoom;
    /* 0x1A75C */ int mQuoteIndex;
}; // 0x1A760

#endif // OV062_WINKPRACTICESCENE_H
