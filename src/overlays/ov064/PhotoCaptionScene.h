#ifndef OV064_PHOTOCAPTIONSCENE_H
#define OV064_PHOTOCAPTIONSCENE_H

#include <nitro.h>

#include "Scene.h"
#include "SpriteButton.h"
#include "text/MessageFile.h"

class PhotoCaptionScene : public Scene {
public:
    PhotoCaptionScene(int sceneId);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    /* 0x00010 */ SpriteButton mButtons[1];
    /* 0x00104 */ u8 mUnknown00104[0xC];
    /* 0x00110 */ MessageFile mMessageFiles[1];
}; // 0x128

#endif // OV064_PHOTOCAPTIONSCENE_H
