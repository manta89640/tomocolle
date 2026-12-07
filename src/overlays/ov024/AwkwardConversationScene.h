#ifndef OV024_AWKWARDCONVERSATIONSCENE_H
#define OV024_AWKWARDCONVERSATIONSCENE_H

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

class AwkwardConversationScene : public Scene {
public:
    AwkwardConversationScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void SetStep(int step);
    void UpdatePromptPosition();
    void Speak(int speaker, u32 message, int mode);

    /* 0x00010 */ SceneCharacter mCharacters[2];
    /* 0x05640 */ SceneCast mCast;
    /* 0x071FC */ int mStep;
    /* 0x07200 */ int mStepFrame;
    /* 0x07204 */ int mPauseFrames;
    /* 0x07208 */ int mRound;
    /* 0x0720C */ char mSpeechText[130];
    /* 0x07290 */ TtsPlayer mTtsPlayer;
    /* 0x1BBD4 */ u32 mReplyMessage;
    /* 0x1BBD8 */ Sprite mPrompt;
    /* 0x1BC84 */ SpriteButton mButtons[1];
    /* 0x1BD78 */ u8 mUnknown1BD78[0xC];
    /* 0x1BD84 */ MessageFile mMessageFiles[1];
    /* 0x1BD9C */ SpeechWindow mSpeechWindow;
    /* 0x1C3A8 */ u8 mUnknown1C3A8[0x84];
    /* 0x1C42C */ MessageText mText;
    /* 0x1CA1C */ SceneRoom mRoom;
}; // 0x1D32C

#endif // OV024_AWKWARDCONVERSATIONSCENE_H
