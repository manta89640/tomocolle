#include "TestNg48Scene.h"

#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
void Light_Reset(Light *light);
void ModelResources_Reset(void *resources);
void ObjResourceManager_Load(CellLoader *loader, const char *cellPath, const char *charPath, int plane, int resource, int slot);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int planes, int secondPlanes, int firstAlpha, int secondAlpha);
}

static GXRgb sNg48LightColors[2] = {0x7FFF, 0x7FFF};

struct SceneSetup {
    u16 actorAngle;
    u16 dragTurnBase;
    u16 clothes;
    int dragVolumeScale;
    VecFx16 lightDirections[2];
    FloorPos actorPosition;
    VecFx32 cameraPosition;
    VecFx32 cameraTarget;
};

static const SceneSetup sSceneSetup = {
    0x4000,
    0x300,
    0x118,
    16,
    {{0, -0xFA0, 0x5DC}, {0x320, -0x258, -0xFA0}},
    {0x2000, 0},
    {0x3000, 0x1800, 0xAA00},
    {0x3000, 0x1800, -0x1600},
};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

static inline void SetLight(Light *light, GXRgb color, VecFx16 direction) {
    light->mColor = color;
    light->mDirection.x = direction.x;
    light->mDirection.y = direction.y;
    light->mDirection.z = direction.z;
}

void TestNg48Scene::StartLoading() {
    if (!mCast.Choose(1)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.mCharacters[0]->mClothesId = sSceneSetup.clothes;
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents_LZ.bin");
    ArchiveManager_MountCompressed(&gArchiveManager, "M00", "Scn/Scene/SceneTestNg48_LZ.bin", 0);
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(&gArchiveManager, "TBM", "Msg/TmdMiniContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSoundManager.LoadGroup(0x17);
    gSoundManager.StartSeqIfNotPlaying(0, 0x22);
    gSoundManager.LoadGroup(0x60);
}

void TestNg48Scene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    gScreenControl.mUnknown48 = 1;
    gScreenControl.mUnknown48Changed = TRUE;
    ModelResources_Reset(gModelResources);
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();
    mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0x41);
    mCharacters[0].SetAnimSpeed(FX32_ONE);
    mCharacters[0].SetAngle(sSceneSetup.actorAngle);
    mCharacters[0].mPos.x = sSceneSetup.actorPosition.x;
    mCharacters[0].mPos.z = sSceneSetup.actorPosition.z;
    mCharacters[0].SetFace(1);
    mCharacters[0].Character::Update();

    Light *const firstLight = &gLights[0];
    Light_Reset(firstLight);
    SetLight(firstLight, sNg48LightColors[0], sSceneSetup.lightDirections[1]);
    Light *const secondLight = &gLight1;
    Light_Reset(secondLight);
    SetLight(secondLight, sNg48LightColors[1], sSceneSetup.lightDirections[0]);

    Camera_Reset(mCast.mCamera);
    mCast.mCamera->mPosition = sSceneSetup.cameraPosition;
    mCast.mCamera->mTarget = sSceneSetup.cameraTarget;
    mCast.mCamera->mAngleX = 0x400;
    mCast.mCamera->mAngleY = 0;
    mCast.mCamera->mAngleZ = 0;
    mTtsPlayer.InitEngine();

    ObjResourceManager_Load(&gObjResourceManager, "M00:/Obj_down.nsc", "M00:/Obj_down.ncg", 0x10, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "M00:/Obj_down.ncl", 0x10, -1, -1, -1);
    Sprite_Init(&mEffects[0], 0, 0, 128, 96, TRUE);
    Sprite_Init(&mEffects[1], 0, 1, 128, 96, TRUE);
    mMessageFiles[0].Open("TBM:/tmd_minicontents_msg_JP.bmg");
    mText.mMessageFile = &mMessageFiles[0];
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SFL:/caption.ncg", 2, 0, 0, 0, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "SFL:/caption.nsc", 2, 0, 0, 0, 0, -1);
    mSpeechWindow.Init(300, &mMessageFiles[0], 2, 0x10, &mTtsPlayer, FALSE);
    ScreenLoader_SetPriority(&gScreenLoader, 0x10, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 2);
    gScreenControl.Set(0x11);
    ScreenControl_SetBlendAlpha(&gScreenControl, 2, 0x1D, 8, 8);
    GetReturnButton(mButtons)->Init(0x40, 0x10, 1);
    mCast.DrawCharacters();
    UpdateEffectPosition();
    gSoundManager.StartSeqArc(2, 0x29, 14);
    gSoundManager.SetSeqArcVolume(2, 0);
}

void TestNg48Scene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    mSpeechWindow.Update();
    if (!GetReturnButton(mButtons)->mHeld) {
        if (gTouchInput.mTouched) {
            if (MATH_Rand16(&gRandom, 3) == 0) {
                if (mTtsPlayer.IsEngineIdle() == TRUE) {
                    Speak(0, 0x169, SpeechWindow::MODE_UNTIL_SPOKEN);
                }
            } else {
                mCharacters[0].SetFace(5);
                mCast.mSpeaker = -1;
                mCast.mSpeakerFace = 1;
            }
            gSoundManager.StartSeqArc(1, 0x29, 13);
        } else {
            int dx = gTouchInput.mPoint.x - gTouchInput.mLastPoint.x;
            if (dx > 0) {
                mEffects[0].mAnim.animCtrl.speed = dx << FX32_SHIFT;
                mCharacters[0].Turn(-(dx * 0x100 + sSceneSetup.dragTurnBase));
                int volume;
                if (dx > 10) {
                    volume = 127;
                } else if (dx > 8) {
                    volume = dx * 8 + 40;
                } else {
                    volume = dx > 1 ? dx * sSceneSetup.dragVolumeScale : 0;
                }
                gSoundManager.SetSeqArcVolume(2, MATH_CLAMP(volume, 0, 127));
            } else {
                mEffects[0].mAnim.animCtrl.speed = 0;
                gSoundManager.SetSeqArcVolume(2, 0);
            }
        }
    } else {
        mEffects[0].mAnim.animCtrl.speed = 0;
        gSoundManager.SetSeqArcVolume(2, 0);
    }

    if (!GetReturnButton(mButtons)->mHeld && gTouchInput.mTp.touch) {
        mCharacters[0].SetFace(5);
        mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0x40);
    } else {
        mCharacters[0].SetFace(1);
        mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0x41);
    }
    UpdateEffectPosition();
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
}

void TestNg48Scene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mSpeechWindow.Draw();
    mCast.DrawCharacters();
    Sprite_Draw(&mEffects[1]);
    Sprite_Draw(&mEffects[0]);
}

void TestNg48Scene::Exit() {
    mCast.Release();
    ArchiveManager_Unmount(&gArchiveManager, "M00");
    ArchiveManager_Unmount(&gArchiveManager, "TBM");
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
    GetReturnButton(mButtons)->UnmountArchive();
}

void TestNg48Scene::UpdateEffectPosition() {
    MtxFx43 matrix;
    MtxFx33 rotation;
    mCharacters[0].GetJointMatrices(CharacterModel::JOINT_BODY, &matrix, &rotation);
    VecFx32 joint = {matrix._30, matrix._31, matrix._32};
    int x;
    int y;
    NNS_G3dWorldPosToScrPos(&joint, &x, &y);
    u32 build = mCharacters[0].GetParameter(PARAM_BUILD);
    u32 height = mCharacters[0].GetParameter(PARAM_HEIGHT);
    x -= 10 + build * 24 * height / 127 / 256;
    y -= 2 + height * 20 / 256;
    mEffects[0].SetPositionFromVec(x << FX32_SHIFT, y << FX32_SHIFT);
}

void TestNg48Scene::Speak(int speaker, u32 message, int mode) {
    mSpeechWindow.Show(message, mode, 120);
    mCast.mSpeaker = speaker;
    mCast.mSpeakerFace = 1;
    if (speaker != -1) {
        mCast.mCharacters[mCast.mSpeaker]->SetVoiceOf(&mTtsPlayer);
    }
    MI_CpuFill8(mSpeechText, 0, sizeof(mSpeechText));
    mText.mMessage = message + 1;
    mText.ExpandMessage();
    int length = sizeof(mSpeechText);
    STD_ConvertStringUnicodeToSjis(mSpeechText, &length, (const u16 *)mText.mText, NULL, NULL);
    mTtsPlayer.Speak(mSpeechText, 0);
}
