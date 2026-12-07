#ifndef OV075_INTERACTIONITEMMODEL_H
#define OV075_INTERACTIONITEMMODEL_H

#include <nitro.h>

#include "item/Item.h"

#include "InteractionPhysics.h"

// The scene's three item models (scene+0x69E54): an item the character is given, holds or throws, which falls and
// bounces (InteractionPhysics). Its constructor (0x020431A0) and D1 (0x020431CC) follow the scene's constructor in the
// main program, for __cxa_vec_ctor; its table (0x02110A7C) is that file's data, its D0 (0x0204ADCC) at that file's
// end.
//
// The name is descriptive: no name of this class survives in the ROM.
class InteractionItemModel : public ItemModel {
public:
    void Load(int resourceId);
    void Hide();
    void ChangeItem(int item);
    VecFx32 GetLookPoint();

    /* 0x12C */ InteractionMotion mMotion;
    /* 0x144 */ BOOL mInUse; // Taken by InteractionPhysics::TakeFreeItem
}; // 0x148

#endif // OV075_INTERACTIONITEMMODEL_H
