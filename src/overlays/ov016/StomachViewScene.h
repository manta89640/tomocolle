#ifndef OV016_STOMACHVIEWSCENE_H
#define OV016_STOMACHVIEWSCENE_H

#include <nitro.h>

#include "Scene.h"
#include "Model.h"
#include "SpriteButton.h"
#include "character/SceneCharacter.h"
#include "item/Item.h"

#include "voice/TtsPlayer.h"

#include "../../scene/SceneCast.h"
#include "../../scene/SceneRoom.h"

class StomachViewScene : public Scene {
public:
    StomachViewScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    void SetStep(int step);
    void UpdateStomachPosition();

    /* 0x00010 */ SceneCharacter mCharacters[1];
    /* 0x02B28 */ SceneCast mCast;
    /* 0x046E4 */ int mStep;
    /* 0x046E8 */ int mStepFrame;
    /* 0x046EC */ u8 mUnknown046EC[0x84];
    /* 0x04770 */ TtsPlayer mTtsPlayer;
    /* 0x190B4 */ AnimModel mStomach[1];
    /* 0x19194 */ int mItemCount;
    /* 0x19198 */ InventoryItem mItems[255];
    /* 0x1A584 */ ItemModel mFoodModel;
    /* 0x1A6B0 */ BOOL mShowFood;
    /* 0x1A6B4 */ SpriteButton mButtons[1];
    /* 0x1A7A8 */ u8 mUnknown1A7A8[0xC];
    /* 0x1A7B4 */ SceneRoom mRoom;
}; // 0x1B0C4

#endif // OV016_STOMACHVIEWSCENE_H
