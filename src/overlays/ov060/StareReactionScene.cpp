#include "StareReactionScene.h"

#include "SceneManager.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
extern const int gPersonalityKinds[16];
void Light_Reset(Light *light);
void Light_SetRotatedDirection(Light *light, u16 angleX, u16 angleY, u16 angleZ, fx32 x, fx32 y, fx32 z);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int planes, int secondPlanes, int firstAlpha, int secondAlpha);
}

static const u32 sActorAngle[1] = {0x4000};
static const FloorPos sActorPosition = {0, 0};
static const VecFx32 sCameraTarget = {0, 0x800, -0x5000};
static const VecFx32 sCameraPosition = {0, 0x800, 0x5000};
static const VecFx32 sCheekShadowOffset = {-0x11E, 0x385, 0x10CC};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void StareReactionScene::StartLoading() {
    if (!mCast.Choose(1)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents2_LZ.bin");
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(&gArchiveManager, "TBM", "Msg/TmdMiniContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSceneManager.SetSoundGroup(-2);
    mRoom.Load(mCharacters[0].mInterior);
    ArchiveManager_MountCompressed(&gArchiveManager, "M03", "Mdl/Misc/fureai_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SBG", "Scn/Scene/SceneBG_LZ.bin", 0);
}

void StareReactionScene::Init() {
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
    ModelResources_SetModel(gModelResources, 8, "M03:/cheek_shadow_c0.imd");
    Model *shadow = mCheekShadow;
    shadow->Load(8, 6);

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
    PaletteLoader_LoadFile(&gPaletteLoader, "SBG:/BG_up.ncl", 0x100, -1, -1, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "SBG:/BG_up.nsc", 0x100, 0, 0, 0, 0, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SBG:/BG_up.ncg", 0x100, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 0x10, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 2);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 0);
    gScreenControl.Set(0x111);
    ScreenControl_SetBlendAlpha(&gScreenControl, 2, 0x1D, 8, 8);
    GetReturnButton(mButtons)->Init(0x40, 0x10, 10);
    SetStep(0);
}

void StareReactionScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    mSpeechWindow.Update();
    switch (mStep) {
    case 0:
        if (mStepFrame++ > mPauseFrames) {
            SetStep(mStep + 1);
        }
        break;
    case 1:
        if (mStepFrame++ == 45) {
            mCheekShadow[0].mVisible = TRUE;
        }
        if (mTtsPlayer.IsEngineIdle()) {
            SetStep(mStep + 1);
        }
        break;
    case 2:
        if (mStepFrame++ > 300) {
            gSceneManager.RequestScene(0x40);
            gSoundManager.StartSeqArc(1, 1, 12);
        }
        break;
    }
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);

    const MtxFx43 &joint = mCharacters[0].mJointMatrices[0];
    VecFx32 position = {joint._30 + sCheekShadowOffset.x,
                        joint._31 + sCheekShadowOffset.y,
                        joint._32 + sCheekShadowOffset.z};
    mCheekShadow[0].SetPosition(position);
    MI_Copy36B(&mCharacters[0].mJointRotations[0], &mCheekShadow[0].mRotation);
    mCheekShadow[0].mRotX = 0;
    mCheekShadow[0].mRotY = 0;
    mCheekShadow[0].mRotZ = 0xC000;
}

void StareReactionScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mSpeechWindow.Draw();
    mCast.DrawCharacters();
    mRoom.Draw();
    Model *shadow = mCheekShadow;
    shadow->Draw();
}

void StareReactionScene::Exit() {
    mCast.Release();
    GetReturnButton(mButtons)->UnmountArchive();
    ArchiveManager_Unmount(&gArchiveManager, "TBM");
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
    mRoom.Release();
    ModelResources_ReleaseModel(gModelResources, 8);
    ArchiveManager_Unmount(&gArchiveManager, "M03");
    ArchiveManager_Unmount(&gArchiveManager, "SBG");
}

void StareReactionScene::SetStep(int step) {
    switch (step) {
    case 0:
        mPauseFrames = MATH_Rand16(&gRandom, 180) + 240;
        mCharacters[0].SetFace(8);
        mCheekShadow[0].mVisible = FALSE;
        break;
    case 1:
        Speak(0, 0x764 + gPersonalityKinds[mCharacters[0].GetPersonality()] * 2, SpeechWindow::MODE_UNTIL_SPOKEN);
        mCast.mSpeakerFace = 6;
        mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0x2C);
        break;
    case 2:
        mCheekShadow[0].mVisible = TRUE;
        mCast.mSpeaker = -1;
        mCast.mSpeakerFace = 1;
        mCharacters[0].SetFace(0x12);
        break;
    }
    mStepFrame = 0;
    mStep = step;
}

void StareReactionScene::Speak(int speaker, u32 message, int mode) {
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
