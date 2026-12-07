#include "QuietRoomScene.h"

#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
void Light_Reset(Light *light);
void Light_SetRotatedDirection(Light *light, u16 angleX, u16 angleY, u16 angleZ, fx32 x, fx32 y, fx32 z);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int planes, int secondPlanes, int firstAlpha, int secondAlpha);
}

static const u32 sActorAngle[1] = {0x4000};
static const FloorPos sActorPosition = {0, 0};
static const VecFx32 sCameraTarget = {0, 0x800, -0x5000};
static const VecFx32 sCameraPosition = {0, 0x800, 0x5000};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void QuietRoomScene::StartLoading() {
    if (!mCast.Choose(1)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents_LZ.bin");
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(&gArchiveManager, "TBM", "Msg/TmdMiniContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSoundManager.LoadGroup(0x67);
    mRoom.Load(mCharacters[0].mInterior);
    gSoundManager.LoadGroup(0x17);
    gSoundManager.StartSeqIfNotPlaying(0, 0x22);
}

void QuietRoomScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();
    mCharacters[0].mPos.x = sActorPosition.x;
    mCharacters[0].mPos.z = sActorPosition.z;
    mCharacters[0].SetAngle(sActorAngle[0]);
    mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0x15);
    mCharacters[0].Character::Update();
    mRoom.Init(1, 2, TRUE);

    Camera_Reset(mCast.mCamera);
    mCast.mCamera->mPosition = sCameraPosition;
    mCast.mCamera->mTarget = sCameraTarget;
    mCast.mCamera->mAngleX = 0;
    mCast.mCamera->mAngleY = 0;
    mCast.mCamera->mAngleZ = 0;
    mCharacters[0].Character::Update();
    mCharacters[0].Character::Draw();

    MtxFx43 matrix;
    MtxFx33 rotation;
    mCharacters[0].GetJointMatrices(0, &matrix, &rotation);
    {
        Camera *camera = mCast.mCamera;
        camera->mPosition.y = camera->mTarget.y = matrix._31 + 0x7D0;
    }
    Light *const firstLight = &gLights[0];
    Camera *const camera = mCast.mCamera;
    Light_Reset(firstLight);
    firstLight->mColor = gInteriorTable[mRoom.mRoom.mId].mLightColor;
    Light_SetRotatedDirection(firstLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0x640, -0x258, -0xFA0);
    Light *const secondLight = &gLight1;
    Light_Reset(secondLight);
    secondLight->mColor = gInteriorTable[mRoom.mRoom.mId].mLightColor;
    Light_SetRotatedDirection(secondLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0, -0xFA0, 0x5DC);

    mTtsPlayer.InitEngine();
    mMessageFiles[0].Open("TBM:/tmd_minicontents_msg_JP.bmg");
    mText.mMessageFile = &mMessageFiles[0];
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SFL:/caption.ncg", 2, 0, 0, 0, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "SFL:/caption.nsc", 2, 0, 0, 0, 0, -1);
    mSpeechWindow.Init(0x1A9, &mMessageFiles[0], 2, 0x10, &mTtsPlayer, FALSE);
    mSpeechWindow.Hide();
    ScreenLoader_SetPriority(&gScreenLoader, 0x10, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 2);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 0);
    gScreenControl.Set(0x11);
    ScreenControl_SetBlendAlpha(&gScreenControl, 2, 0x1D, 8, 8);
    GetReturnButton(mButtons)->Init(0x40, 0x10, 10);
    SetStep(0);
}

void QuietRoomScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    mSpeechWindow.Update();
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
}

void QuietRoomScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mSpeechWindow.Draw();
    mCast.DrawCharacters();
    mRoom.Draw();
}

void QuietRoomScene::Exit() {
    mCast.Release();
    GetReturnButton(mButtons)->UnmountArchive();
    ArchiveManager_Unmount(&gArchiveManager, "TBM");
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
    mRoom.Release();
}

void QuietRoomScene::SetStep(int step) {
    mStepFrame = 0;
    mStep = step;
}
