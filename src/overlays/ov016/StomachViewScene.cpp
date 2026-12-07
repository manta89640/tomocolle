#include "StomachViewScene.h"

#include "SceneManager.h"
#include "SceneMemory.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
extern void *gGameClock;
s64 Clock_GetSeconds(void *clock);
void Light_Reset(Light *light);
void Light_SetRotatedDirection(Light *light, u16 angleX, u16 angleY, u16 angleZ, fx32 x, fx32 y, fx32 z);
void Model_SetDiffuse(Model *model, int color);
void Model_SetAmbient(Model *model, int color);
void Model_SetSpecular(Model *model, int color);
void Model_SetEmission(Model *model, int color);
}

static const VecFx32 sCameraTarget = {0, 0x9A1, -0x9400};
static const VecFx32 sStomachOffset = {0, 0, 0x999};
static const char *sStomachArchiveName = "P01";
static const char *sStomachModelPath = "P01:/stomach.imd";
static const char *sStomachArchivePath = "Mdl/Misc/stomach_3D_LZ.bin";
static const VecFx32 sCameraPosition = {0, 0x9A1, 0x2C00};
static const VecFx32 sFoodOffset = {0x14, 0, 0x9C2};
static const FloorPos sActorPosition = {0, 0};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

static inline void SetSceneScratchFlag(u8 flag) {
    // gSceneScratch follows gSceneMemory in the main program's BSS.
    *reinterpret_cast<u8 *>(reinterpret_cast<u32>(&gSceneMemory) + sizeof(gSceneMemory) + 1) = flag;
}

void StomachViewScene::StartLoading() {
    if (!mCast.Choose(1)) {
        gSceneManager.RequestScene(0x40);
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/body_ICA_OLD_LZ.bin");
    ArchiveManager_MountCompressed(&gArchiveManager, sStomachArchiveName, sStomachArchivePath, 0);
    LoadItems(mItems, 255, &mItemCount);
    int food = mCharacters[0].mEatLastFood;
    mFoodModel.SetItem("3IM", food == 0xFF ? 0 : food);
    ArchiveManager_MountCompressed(&gArchiveManager, mFoodModel.mArchiveName, mFoodModel.mArchivePath, 0);
    GetReturnButton(mButtons)->MountArchive();
    mRoom.Load(mCharacters[0].mInterior);
    gSoundManager.LoadGroup(0x61);
    ArchiveManager_MountCompressed(&gArchiveManager, "SBG", "Scn/Scene/SceneBG_LZ.bin", 0);
}

void StomachViewScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();
    mCharacters[0].mPos.x = sActorPosition.x;
    mCharacters[0].mPos.z = sActorPosition.z;
    mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0);
    mCharacters[0].Character::Update();

    fx32 stomachScale = (mCharacters[0].mScale.y << FX32_SHIFT) / 0x1564;
    ModelResources_SetModel(gModelResources, 1, sStomachModelPath);
    static_cast<Model *>(mStomach)->Load(1, 0);
    mStomach[0].mScale.x = stomachScale;
    mStomach[0].mScale.y = stomachScale;
    mStomach[0].mScale.z = stomachScale;
    fx32 foodScale = ((mCharacters[0].mScale.y * 9) << 10) / 0x1564;
    ModelResources_SetModel(gModelResources, 2, mFoodModel.mModelPath);
    mFoodModel.LoadModel(2);
    mFoodModel.SetScale(foodScale);
    Model_SetEmission(&mFoodModel, 0x7FFF);
    if (mCharacters[0].GetFullness(Clock_GetSeconds(gGameClock)) < 20) {
        mShowFood = FALSE;
    } else {
        mShowFood = TRUE;
    }

    mRoom.Init(3, 4, TRUE);
    Camera *camera = mCast.mCamera;
    Camera_Reset(mCast.mCamera);
    camera->mPosition = sCameraPosition;
    camera->mTarget = sCameraTarget;
    camera->mAngleX = 0;
    camera->mAngleY = 0;
    camera->mAngleZ = 0;
    mCharacters[0].Character::Update();
    mCharacters[0].Character::Draw();

    MtxFx43 matrix;
    MtxFx33 rotation;
    mCharacters[0].GetJointMatrices(CharacterModel::JOINT_BODY, &matrix, &rotation);
    camera->mPosition.y = camera->mTarget.y = matrix._31 + 0x200;
    Light *const firstLight = &gLights[0];
    Light_Reset(firstLight);
    firstLight->mColor = gInteriorTable[mRoom.mRoom.mId].mLightColor;
    Light_SetRotatedDirection(firstLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0x640, -0x258, -0xFA0);
    Light *const secondLight = &gLight1;
    Light_Reset(secondLight);
    secondLight->mColor = gInteriorTable[mRoom.mRoom.mId].mLightColor;
    Light_SetRotatedDirection(secondLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0, -0xFA0, 0x5DC);

    mTtsPlayer.InitEngine();
    PaletteLoader_LoadFile(&gPaletteLoader, "SBG:/BG_up.ncl", 0x100, -1, -1, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "SBG:/BG_up.nsc", 0x100, 0, 0, 0, 0, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SBG:/BG_up.ncg", 0x100, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 1);
    gScreenControl.Set(0x101);
    GetReturnButton(mButtons)->Init(0x40, 0x10, 10);
    SetStep(1);
    SetSceneScratchFlag(1);
}

void StomachViewScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    switch (mStep) {
    case 0:
        if (!GetReturnButton(mButtons)->mHeld && gTouchInput.mTouched) {
            gSoundManager.StartSeqArc(2, 0x2A, 9);
            SetStep(1);
        }
        break;
    case 1:
        if (!GetReturnButton(mButtons)->mHeld && gTouchInput.mTouched) {
            gSoundManager.StartSeqArc(2, 0x2A, 8);
            SetStep(0);
        }
        break;
    }
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
    UpdateStomachPosition();
    mRoom.mRoom.Update();
}

void StomachViewScene::Draw() {
    mRoom.Draw();
    GetReturnButton(mButtons)->Draw();
    mCast.DrawCharacters();
    static_cast<Model *>(mStomach)->Draw();
    static_cast<Model *>(&mFoodModel)->Draw();
}

void StomachViewScene::Exit() {
    mCast.Release();
    ModelResources_ReleaseModel(gModelResources, 1);
    ArchiveManager_Unmount(&gArchiveManager, sStomachArchiveName);
    ModelResources_ReleaseModel(gModelResources, 2);
    ArchiveManager_Unmount(&gArchiveManager, mFoodModel.mArchiveName);
    GetReturnButton(mButtons)->UnmountArchive();
    mRoom.Release();
    ArchiveManager_Unmount(&gArchiveManager, "SBG");
}

void StomachViewScene::SetStep(int step) {
    switch (step) {
    case 0: {
        CharacterModel *actor = &mCharacters[0];
        SetSceneScratchFlag(0);
        mCharacters[0].mFaceDrawParam.diffuse = 0;
        mCharacters[0].mFaceDrawParam.ambient = 0;
        Model_SetDiffuse(&actor->mAnim, 0);
        Model_SetAmbient(&actor->mAnim, 0);
        Model_SetSpecular(&actor->mAnim, 0);
        Model_SetEmission(&actor->mAnim, 0);
        mStomach[0].mVisible = TRUE;
        mFoodModel.mVisible = mShowFood;
        break;
    }
    case 1: {
        CharacterModel *actor = &mCharacters[0];
        mCharacters[0].mFaceDrawParam.diffuse = 0x7FFF;
        mCharacters[0].mFaceDrawParam.ambient = 0x1CE7;
        Model_SetDiffuse(&actor->mAnim, 0x7FFF);
        Model_SetAmbient(&actor->mAnim, 0x2108);
        Model_SetSpecular(&actor->mAnim, 0);
        Model_SetEmission(&actor->mAnim, 0);
        mStomach[0].mVisible = FALSE;
        mFoodModel.mVisible = FALSE;
        break;
    }
    }
    mStepFrame = 0;
    mStep = step;
}

void StomachViewScene::UpdateStomachPosition() {
    MtxFx43 matrix;
    MtxFx33 rotation;
    mCast.mCharacters[0]->GetJointMatrices(CharacterModel::JOINT_BODY, &matrix, &rotation);
    VecFx32 joint = {matrix._30, matrix._31, matrix._32};
    mStomach[0].mPosition.x = joint.x + sStomachOffset.x;
    mStomach[0].mPosition.y = joint.y + sStomachOffset.y;
    mStomach[0].mPosition.z = joint.z + sStomachOffset.z;
    mFoodModel.mPosition.x = joint.x + sFoodOffset.x;
    mFoodModel.mPosition.y = joint.y + sFoodOffset.y;
    mFoodModel.mPosition.z = joint.z + sFoodOffset.z;
}
