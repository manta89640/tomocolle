#ifndef OV075_INTERACTIONPHYSICS_H
#define OV075_INTERACTIONPHYSICS_H

#include <nitro.h>

class InteractionCharacter;
class InteractionItemModel;

// How a thing that can be thrown moves (InteractionCharacter+0x2B18, InteractionItemModel+0x12C)
struct InteractionMotion {
    void Reset();
    void UpdateAtRest(VecFx32 *pos, VecFx32 *velocity);
    void SetVelocity(VecFx32 velocity) {
        mVelocity.x = velocity.x;
        mVelocity.y = velocity.y;
        mVelocity.z = velocity.z;
    }

    /* 0x00 */ VecFx32 mVelocity;
    /* 0x0C */ BOOL mAtRest; // On the floor and not moving
    /* 0x10 */ BOOL mHeld;   // In a character's hands: it does not fall (InteractionCharacter::PlaceHeldItem sets it)
    /* 0x14 */ BOOL mOffered; // Held out to the character by the player: the character takes it (TakeOfferedItem)
}; // 0x18

// The scene's falling and bouncing (scene+0x69E24): the character and the item models fall back to the floor with
// gravity, bounce off the room's walls and come to rest. ResidentInteractionScene::Init gives it the character and each item model.
//
// The name is descriptive: no name of this class survives in the ROM.
class InteractionPhysics {
public:
    void Init();
    void AddItem(InteractionItemModel *item);
    void Update();
    void UpdateCharacter();
    void UpdateItems();
    int GetItems(InteractionItemModel **items, int *count, BOOL visible);
    int TakeFreeItem(InteractionItemModel **item);
    static int GetFallFrames(fx32 height, fx32 velocity);

    /* 0x00 */ InteractionCharacter *mCharacter;
    /* 0x04 */ InteractionItemModel *mItems[10];
    /* 0x2C */ int mItemCount;
}; // 0x30

#endif // OV075_INTERACTIONPHYSICS_H
