#ifndef OV017_INSULTEXCHANGESCENE_H
#define OV017_INSULTEXCHANGESCENE_H

#include <nitro.h>

#include "Model.h"
#include "Scene.h"
#include "SpriteButton.h"
#include "character/SceneCharacter.h"
#include "room/Room.h"
#include "text/MessageFile.h"
#include "text/MessageText.h"
#include "voice/TtsPlayer.h"

// A prop used while two residents trade insults in overlay 17.
class InsultExchangeProp {
public:
    InsultExchangeProp();

    /* 0x000 */ AnimModel mModel;
    /* 0x0E0 */ u8 mUnknown0E0[0x64];
}; // 0x144

class InsultExchangeScene : public Scene {
public:
    InsultExchangeScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    /* 0x00010 */ SceneCharacter mCharacters[2];
    /* 0x05640 */ u8 mUnknown05640[0x1BBC];
    /* 0x071FC */ InsultExchangeProp mProps[30];
    /* 0x097F4 */ u8 mUnknown097F4[0xC0];
    /* 0x098B4 */ TtsPlayer mTtsPlayer;
    /* 0x1E1F8 */ u8 mUnknown1E1F8[0x8];
    /* 0x1E200 */ SpriteButton mButtons[1];
    /* 0x1E2F4 */ u8 mUnknown1E2F4[0xC];
    /* 0x1E300 */ MessageFile mMessageFiles[1];
    /* 0x1E318 */ u8 mUnknown1E318[0x8];
    /* 0x1E320 */ MessageText mTexts[1];
    /* 0x1E910 */ u8 mUnknown1E910[0x98];
    /* 0x1E9A8 */ MessageText mText;
    /* 0x1EF98 */ u8 mUnknown1EF98[0xC];
    /* 0x1EFA4 */ Room mRoom;
    /* 0x1F8AC */ u8 mUnknown1F8AC[0x8];
}; // 0x1F8B4

#endif // OV017_INSULTEXCHANGESCENE_H
