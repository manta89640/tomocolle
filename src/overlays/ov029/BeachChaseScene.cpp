#include "BeachChaseScene.h"

#include "GameData.h"
#include "SceneManager.h"
#include "SceneMemory.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
void AnimModel_SetSpeed(AnimModel *model, fx32 speed);
BOOL GameData_CharacterExists(GameData *game, int index);
BOOL GameData_GetCharacterSex(GameData *game, int index);
void Light_Reset(Light *light);
void Light_SetDirectionByCamera(Light *light, Camera *camera, VecFx32 direction);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int planes, int secondPlanes, int firstAlpha, int secondAlpha);
}

static const u32 RESOURCE_BMA0 = 0x30414D42;
static const u32 RESOURCE_BTA0 = 0x30415442;
static const FloorPos sActorPositions[2] = {{0x1800, 0}, {-0x1800, 0}};
static const ButtonSounds sReturnSounds = {{-1, 1, 0, -1}};
static const VecFx32 sCameraTarget = {0, 0x1CCC, 0};
static const VecFx32 sSecondLightDirection = {0, -1000, -100};
static const VecFx32 sCameraPosition = {0, 0x3B33, 0x1A000};
static const VecFx32 sFirstLightDirection = {0, -200, 1000};
static const u16 sActorAngles[2] = {0x8000, 0x8000};
static GXRgb sBeachLightColors[2] = {0x2ADF, 0x2ADF};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

static inline u8 GetSceneScratchFlag() {
    // gSceneScratch follows gSceneMemory in the main program's BSS.
    return *reinterpret_cast<const u8 *>(reinterpret_cast<u32>(&gSceneMemory) + sizeof(gSceneMemory));
}

void BeachChaseScene::StartLoading() {
    if (gSceneManager.mPreviousSceneId == 0x40) {
        u8 first = gSceneMemory.mCharacters[0];
        u8 second = gSceneMemory.mCharacters[1];
        if (GameData_CharacterExists(&gGameData, first)) {
            GameData_CharacterExists(&gGameData, second);
        }
        BOOL female = GameData_GetCharacterSex(&gGameData, first);
        mCast.mCount = 2;
        if (!female) {
            mCast.mChosen[0] = first;
            mCast.mChosen[1] = second;
        } else {
            mCast.mChosen[0] = second;
            mCast.mChosen[1] = first;
        }
    } else if (!mCast.Choose(2)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents_LZ.bin");
    ArchiveManager_MountCompressed(&gArchiveManager, "RM0", "Mdl/Misc/beach_3D_LZ.bin", 0);
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(&gArchiveManager, "TBM", "Msg/TmdMiniContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSoundManager.LoadGroup(0x37);
    gSoundManager.LoadGroup(0x65);
    gSoundManager.StartSeqArc(2, 0x2E, 0);
}

void BeachChaseScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();
    for (int i = 0; i < 2; i++) {
        mCharacters[i].SetFace(8);
        mCharacters[i].SetAngle(sActorAngles[i]);
        mCharacters[i].mPos.x = sActorPositions[i].x;
        mCharacters[i].mPos.z = sActorPositions[i].z;
        mCharacters[i].mShadowVisible = FALSE;
        mCharacters[i].SetAnimSpeed(mCharacters[i].mAnimSpeed / 4);
        mCharacters[i].Character::Update();
    }
    mCharacters[0].SetAnimation(RESOURCE_BCA0, 0x4F);
    mCharacters[1].SetAnimation(RESOURCE_BCA0, 0x50);
    ModelResources_SetModel(gModelResources, 2, "RM0:/beach.imd");
    ModelResources_SetModel(gModelResources, 2, "RM0:/beach.ita");
    ModelResources_SetModel(gModelResources, 2, "RM0:/beach.ica");
    ModelResources_SetModel(gModelResources, 2, "RM0:/beach.ima");
    static_cast<Model *>(&mBeach)->Load(2, 0);
    mBeach.SetAnimation(RESOURCE_BTA0, 0);
    mBeach.SetAnimation(RESOURCE_BCA0, 0);
    mBeach.SetAnimation(RESOURCE_BMA0, 0);
    AnimModel_SetSpeed(&mBeach, 0x800);

    Camera_Reset(mCast.mCamera);
    mCast.mCamera->mUnknown00 = 0x281;
    mCast.mCamera->mUnknown04 = 0xFCE;
    mCast.mCamera->mPosition = sCameraPosition;
    mCast.mCamera->mTarget = sCameraTarget;
    mCast.mCamera->mAngleX = 0;
    mCast.mCamera->mAngleY = 0;
    mCast.mCamera->mAngleZ = 0;
    Light *const firstLight = &gLights[0];
    Light_Reset(firstLight);
    Light_SetDirectionByCamera(firstLight, mCast.mCamera, sFirstLightDirection);
    firstLight->mColor = sBeachLightColors[0];
    Light *const secondLight = &gLight1;
    Light_Reset(secondLight);
    Light_SetDirectionByCamera(secondLight, mCast.mCamera, sSecondLightDirection);
    secondLight->mColor = sBeachLightColors[1];
    ScreenLoader_SetPriority(&gScreenLoader, 1, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 0);
    gScreenControl.Set(3);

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
    if (GetSceneScratchFlag() == 3) {
        GetReturnButton(mButtons)->Init(0x34, 0x10, 10);
        SpriteButton_SetSounds(mButtons, &sReturnSounds);
    } else {
        GetReturnButton(mButtons)->Init(0x40, 0x10, 10);
    }
    mPreviousVariant = -1;
    SetStep(0);
    mRounds = 0;
}

void BeachChaseScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    mSpeechWindow.Update();
    switch (mStep) {
    case 0:
        if (mStepFrame++ > mPauseFrames) {
            if (++mRounds >= 5) {
                if (GetSceneScratchFlag() == 3) {
                    gSceneManager.RequestScene(0x34);
                } else {
                    gSceneManager.RequestScene(0x40);
                    gSoundManager.StartSeqArc(1, 1, 12);
                }
            } else {
                SetStep(1);
            }
        }
        break;
    case 1:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetStep(2);
        }
        break;
    case 2:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetStep(0);
        }
        break;
    }
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
}

void BeachChaseScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mSpeechWindow.Draw();
    mCast.DrawCharacters();
    static_cast<Model *>(&mBeach)->Draw();
}

void BeachChaseScene::Exit() {
    gSoundManager.StopSeqArc(2, 0);
    mCast.Release();
    ModelResources_ReleaseModel(gModelResources, 2);
    ArchiveManager_Unmount(&gArchiveManager, "RM0");
    GetReturnButton(mButtons)->UnmountArchive();
    ArchiveManager_Unmount(&gArchiveManager, "TBM");
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
}

void BeachChaseScene::SetStep(int step) {
    switch (step) {
    case 0:
        mPauseFrames = 300;
        break;
    case 1:
        mMessageVariant = MATH_Rand16(&gRandom, 13);
        switch (mMessageVariant) {
        case 1:
        case 6:
        case 7:
        case 10:
        case 12:
            mSpeechWindow.SetStringArg(mCharacters[1].mName, 0);
            mText.SetStringArg(mCast.GetSpeechTexts(1)->mGivenNameReading, 0);
            break;
        }
        Speak(0, 0x323 + mMessageVariant * 2, SpeechWindow::MODE_UNTIL_SPOKEN);
        break;
    case 2:
        if (mPreviousVariant == mMessageVariant) {
            Speak(1, 0x357, SpeechWindow::MODE_UNTIL_SPOKEN);
        } else {
            switch (mMessageVariant) {
            case 1:
            case 6:
            case 7:
            case 9:
            case 10:
            case 11:
                mSpeechWindow.SetStringArg(mCharacters[0].mName, 0);
                mText.SetStringArg(mCast.mSpeechTexts[0].mGivenNameReading, 0);
                break;
            }
            Speak(1, 0x33D + mMessageVariant * 2, SpeechWindow::MODE_UNTIL_SPOKEN);
        }
        mPreviousVariant = mMessageVariant;
        break;
    }
    mStepFrame = 0;
    mStep = step;
}

void BeachChaseScene::Speak(int speaker, u32 message, int mode) {
    mSpeechWindow.Show(message, mode, 120);
    mCast.mSpeaker = speaker;
    mCast.mSpeakerFace = 1;
    if (speaker != -1) {
        mCast.mCharacters[mCast.mSpeaker]->SetVoiceOf(&mTtsPlayer);
        mTtsPlayer.SetEngineParam(9, 70);
        mTtsPlayer.SetEngineParam(8, 3000);
        mTtsPlayer.SetEngineParam(3, 150);
    }
    MI_CpuFill8(mSpeechText, 0, sizeof(mSpeechText));
    mText.mMessage = message + 1;
    mText.ExpandMessage();
    int length = sizeof(mSpeechText);
    STD_ConvertStringUnicodeToSjis(mSpeechText, &length, (const u16 *)mText.mText, NULL, NULL);
    mTtsPlayer.Speak(mSpeechText, 0);
}
