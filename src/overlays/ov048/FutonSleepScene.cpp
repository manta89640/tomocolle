#include "FutonSleepScene.h"

#include "SceneMemory.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
int MiiData_GetFavoriteColor(CharacterRecord *character);
GXRgb NFL_GetFavoriteColor(int index);
void Light_Reset(Light *light);
void Light_SetRotatedDirection(Light *light, u16 angleX, u16 angleY, u16 angleZ, fx32 x, fx32 y, fx32 z);
}

static const int sSnoreSounds[4] = {10, 11, 12, 13};
static const int sFutonTransitionFrames[1] = {166};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

static inline VecFx32 CopyVector(const VecFx32 &value) {
    return value;
}

static inline FloorPos GetOffsetTo(const Character *character, const FloorPos &target) {
    return target - character->GetFloorPos();
}

static inline void SetScale(Model *model, VecFx32 scale) {
    model->mScale.x = scale.x;
    model->mScale.y = scale.y;
    model->mScale.z = scale.z;
}

static inline void SetCameraPosition(Camera *camera, const VecFx32 &position) {
    camera->mPosition.x = position.x;
    camera->mPosition.y = position.y;
    camera->mPosition.z = position.z;
}

static inline void SetCameraTarget(Camera *camera, const VecFx32 &target) {
    camera->mTarget.x = target.x;
    camera->mTarget.y = target.y;
    camera->mTarget.z = target.z;
}

void FutonSleepScene::StartLoading() {
    if (!mCast.Choose(1)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents_LZ.bin");
    GetReturnButton(mButtons)->MountArchive();
    mRoom.Load(mCharacters[0].mInterior);
    ArchiveManager_MountCompressed(&gArchiveManager, "4HT", "Mdl/Misc/futon_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "5HT", "Mdl/Misc/futon_shadow_3D_LZ.bin", 0);
    gSoundManager.LoadGroup(0x17);
    gSoundManager.LoadGroup(0x68);
}

void FutonSleepScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();
    mCharacters[0].SetAnimation(RESOURCE_BCA0, 0x16);
    mCharacters[0].SetFace(6);
    mCharacters[0].mPos.y = FX32_ONE;
    VecFx32 eye = gSceneMemory.mCameraPosition;
    FloorPos cameraFloor = {CopyVector(eye).x, CopyVector(eye).z};
    u16 angle = Angle(GetOffsetTo(&mCharacters[0], cameraFloor)) - 0x2800;
    VecFx32 bedPosition = gSceneMemory.mCameraTarget;
    bedPosition.y = FX32_ONE;
    mCharacters[0].SetPos(bedPosition);
    mCharacters[0].SetAngle(angle);
    mCharacters[0].Character::Update();
    mCharacters[0].Character::Draw();

    ModelResources_SetModel(gModelResources, 8, "4HT:/futon.imd");
    ModelResources_SetModel(gModelResources, 9, "5HT:/shadow.imd");
    ModelResources_SetModel(gModelResources, 9, "5HT:/shadow.ica");
    static_cast<Model *>(&mFuton)->Load(8, 0);
    static_cast<Model *>(&mFutonShadow)->Load(9, 0);
    mFutonShadow.SetAnimation(RESOURCE_BCA0, 0);
    mFuton.SetPosition(mCharacters[0].mPos);
    NNS_G3dMdlSetMdlDiff(mFuton.mResMdl, 1, NFL_GetFavoriteColor(MiiData_GetFavoriteColor(&mCharacters[0])));
    mFuton.mRotY = 0x4000 - angle;
    SetScale(&mFuton, mCharacters[0].GetHeldItemScale());

    VecFx32 shadowPosition = mCharacters[0].mPos;
    shadowPosition.y = 0x100;
    mFutonShadow.SetPosition(shadowPosition);
    mFutonShadow.mRotY = 0x4000 - angle;
    SetScale(&mFutonShadow, mCharacters[0].GetHeldItemScale());

    mRoom.Init(1, 2, FALSE);
    mRoom.ShowParts(3);
    Camera_Reset(mCast.mCamera);
    SetCameraPosition(mCast.mCamera, CopyVector(gSceneMemory.mCameraPosition));
    SetCameraTarget(mCast.mCamera, CopyVector(gSceneMemory.mCameraTarget));
    Camera *const camera = mCast.mCamera;
    GXRgb color = mRoom.mRoom.GetLightColor();
    Light *const firstLight = &gLights[0];
    Light_Reset(firstLight);
    firstLight->mColor = color;
    Light_SetRotatedDirection(firstLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0x640, -0x258, -0xFA0);
    Light *const secondLight = &gLight1;
    Light_Reset(secondLight);
    secondLight->mColor = color;
    Light_SetRotatedDirection(secondLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0, -0xFA0, 0x5DC);
    ScreenLoader_SetPriority(&gScreenLoader, 0x10, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 1);
    gScreenControl.Set(0x11);
    GetReturnButton(mButtons)->Init(0x40, 0x10, 10);
    mFutonHeight = FX32_ONE;
    mBreathAngle = 0;
    SetStep(2);
    gSoundManager.StartSeqIfNotPlaying(0, 0x22);
    mSnoreFrame = 0;
}

void FutonSleepScene::Update() {
    GetReturnButton(mButtons)->Update();
    if (GetReturnButton(mButtons)->mPressed) {
        SetStep(3);
    }

    switch (mStep) {
    case 0:
    case 1: {
        fx32 progress = (mStepFrame << FX32_SHIFT) / sFutonTransitionFrames[0];
        progress = FX_Mul(progress, progress);
        progress = FX_Mul(progress, progress);
        mFutonHeight += FX_Mul(mTargetHeight - mFutonHeight, progress);
        fx32 height = mFutonHeight + FX_Mul(FX_SinIdx(mBreathAngle) / 10, mFutonHeight);
        mFuton.mPosition.y = mCharacters[0].mPos.y = height;
        switch (mStep) {
        case 0:
            break;
        case 1:
            if (mStepFrame >= sFutonTransitionFrames[0]) {
                SetStep(2);
            }
            break;
        }
        break;
    }
    case 2:
        mFuton.mPosition.y = mCharacters[0].mPos.y = mFutonHeight + FX_SinIdx(mBreathAngle) / 10;
        break;
    }

    mBreathAngle += 0x199;
    mStepFrame++;
    mCast.UpdateCharacters(1);
    mRoom.mRoom.Update();
    if (mSnoreFrame % 80 == 5) {
        int sound = mCharacters[0].RandomFromCreateId(4);
        gSoundManager.StartSeqArc(1, 0x22, sSnoreSounds[sound]);
    }
    mSnoreFrame++;
}

void FutonSleepScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mCast.DrawCharacters();
    mRoom.Draw();
    static_cast<Model *>(&mFuton)->Draw();
    static_cast<Model *>(&mFutonShadow)->Draw();
}

void FutonSleepScene::Exit() {
    ModelResources_ReleaseModel(gModelResources, 8);
    ModelResources_ReleaseModel(gModelResources, 9);
    mCast.Release();
    GetReturnButton(mButtons)->UnmountArchive();
    mRoom.Release();
    ArchiveManager_Unmount(&gArchiveManager, "4HT");
    ArchiveManager_Unmount(&gArchiveManager, "5HT");
}

void FutonSleepScene::SetStep(int step) {
    switch (step) {
    case 0:
        mTargetHeight = 0;
        break;
    case 1:
        mTargetHeight = FX32_ONE;
        break;
    }
    mStepFrame = 0;
    mStep = step;
}
