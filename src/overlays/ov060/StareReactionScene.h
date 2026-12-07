#ifndef OV060_STAREREACTIONSCENE_H
#define OV060_STAREREACTIONSCENE_H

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

class StareReactionScene : public Scene {
public:
    StareReactionScene(int sceneId);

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
    /* 0x046F0 */ char mSpeechText[130];
    /* 0x04774 */ TtsPlayer mTtsPlayer;
    /* 0x190B8 */ SpriteButton mButtons[1];
    /* 0x191AC */ u8 mUnknown191AC[0xC];
    /* 0x191B8 */ MessageFile mMessageFiles[1];
    /* 0x191D0 */ SpeechWindow mSpeechWindow;
    /* 0x197DC */ u8 mUnknown197DC[0x84];
    /* 0x19860 */ MessageText mText;
    /* 0x19E50 */ SceneRoom mRoom;
    /* 0x1A760 */ AnimModel mCheekShadow[1];
}; // 0x1A840

#endif // OV060_STAREREACTIONSCENE_H
