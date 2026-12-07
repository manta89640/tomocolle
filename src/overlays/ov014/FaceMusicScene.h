#ifndef OV014_FACEMUSICSCENE_H
#define OV014_FACEMUSICSCENE_H

#include <nitro.h>

#include "Scene.h"
#include "SpriteButton.h"
#include "voice/TtsPlayer.h"

#include "../../scene/FaceCast.h"

class TouchMarker {
public:
    void Init(int resource, int firstSequence, int secondSequence);
    void Draw();
    void SetPosition(int x, int y);
    void SetPosition(ScreenPoint position);

    Sprite mSprites[2];
};

class FaceMusicScene : public Scene {
public:
    FaceMusicScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    /* 0x00010 */ FaceCast mCast;
    /* 0x1BE98 */ int mReactionFrames[3];
    /* 0x1BEA4 */ BOOL mReacting[3];
    /* 0x1BEB0 */ u8 mUnknown1BEB0[0x204];
    /* 0x1C0B4 */ TtsPlayer mTtsPlayer;
    /* 0x309F8 */ int mUnknown309F8;
    /* 0x309FC */ TouchMarker mMarker;
    /* 0x30B54 */ SpriteButton mButtons[1];
    /* 0x30C48 */ u8 mUnknown30C48[0xC];
}; // 0x30C54

#endif // OV014_FACEMUSICSCENE_H
