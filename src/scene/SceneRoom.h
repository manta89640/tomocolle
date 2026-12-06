#ifndef SCENE_SCENEROOM_H
#define SCENE_SCENEROOM_H

#include "room/Room.h"

class SceneRoom {
public:
    void Load(u16 style);
    void Init(int slot, int slot2, BOOL doorTurned);
    void Draw();
    void Release();
    void ShowParts(int mode);

    Room mRoom;
    int mState;
    int mFrame;
};

#endif // SCENE_SCENEROOM_H
