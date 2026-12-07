#include "PrankReactionScene.h"

#include "GameData.h"
#include "SceneManager.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
extern CellLoader gObjResourceManager;
void GameData_ReadCharacter(GameData *game, int index, SavedCharacter *character);
void ObjResourceManager_Load(CellLoader *loader, const char *cellPath, const char *charPath, int plane, int resource, int slot);
void Light_Reset(Light *light);
void Light_SetRotatedDirection(Light *light, u16 angleX, u16 angleY, u16 angleZ, fx32 x, fx32 y, fx32 z);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int planes, int secondPlanes, int firstAlpha, int secondAlpha);
}

static const VecFx32 sCameraPosition = {0, 0x800, 0x5000};
static const VecFx32 sCheekShadowOffset = {-0x7A, 0x4A3, 0x1000};
static const ScreenCircle sTouchTarget = {80, 148, 32};
static const u32 sActorAngle[1] = {0xC000};
static const FloorPos sActorPosition = {0, 0};
static const VecFx32 sCameraTarget = {0, 0x800, -0x5000};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void PrankReactionScene::StartLoading() {
    if (!mCast.Choose(1)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents2_LZ.bin");
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(&gArchiveManager, "TBM", "Msg/TmdMiniContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSceneManager.SetSoundGroup(-2);
    gSoundManager.LoadGroup(0x6A);
    mRoom.Load(mCharacters[0].mInterior);
    ArchiveManager_MountCompressed(&gArchiveManager, "M02", "Scn/Scene/SceneTestNg143_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "M03", "Mdl/Misc/fureai_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SBG", "Scn/Scene/SceneBG_LZ.bin", 0);
}

void PrankReactionScene::Init() {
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
    Camera *view = mCast.mCamera;
    view->mPosition = sCameraPosition;
    mCast.mCamera->mTarget = sCameraTarget;
    mCast.mCamera->mAngleX = 0;
    mCast.mCamera->mAngleY = 0;
    mCast.mCamera->mAngleZ = 0;
    mCharacters[0].Character::Update();
    mCharacters[0].Character::Draw();

    MtxFx43 matrix;
    MtxFx33 rotation;
    mCharacters[0].GetJointMatrices(CharacterModel::JOINT_NECK, &matrix, &rotation);
    const VecFx32 joint = {matrix._30, matrix._31, matrix._32};
    {
        Camera *camera = mCast.mCamera;
        camera->mPosition.y = camera->mTarget.y = joint.y + 1000;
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

    ObjResourceManager_Load(&gObjResourceManager, "M02:/Obj_down.nsc", "M02:/Obj_down.ncg", 0x10, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "M02:/Obj_down.ncl", 0x10, -1, -1, -1);
    ModelResources_SetModel(gModelResources, 8, "M03:/cheek_shadow_c0.imd");
    int faceColor = mCharacters[0].GetParameter(PARAM_FACE_COLOR);
    static_cast<Model *>(mCheekShadow)->Load(8, faceColor);
    VecFx32 position = {joint.x + sCheekShadowOffset.x, joint.y + sCheekShadowOffset.y, joint.z + sCheekShadowOffset.z};
    mCheekShadow[0].SetPosition(position);
    mCheekShadow[0].mVisible = FALSE;

    mTtsPlayer.InitEngine();
    mMessageFiles[0].Open("TBM:/tmd_minicontents_msg_JP.bmg");
    Sprite_Init(&mPromptSprites[0], 0, 0, 128, 96, TRUE);
    Sprite_Init(&mPromptSprites[1], 0, 1, 128, 96, TRUE);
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

void PrankReactionScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    mSpeechWindow.Update();
    switch (mStep) {
    case 0:
        if (gTouchInput.mTouched) {
            ScreenPoint point = *(gTouchInput.mUnknown4C ? &gTouchInput.mLastPoint : &gTouchInput.mPoint);
            if (ScreenCircle_Contains(&sTouchTarget, &point)) {
                SetStep(mStep + 1);
            }
        }
        break;
    case 1:
        if (mStepFrame++ > mPauseFrames) {
            SetStep(mStep + 1);
        }
        break;
    case 2:
        if (mStepFrame++ > 60) {
            SetStep(mStep + 1);
        }
        if (mStepFrame == 10) {
            mCheekShadow[0].mVisible = TRUE;
        }
        break;
    case 3:
        if (mTtsPlayer.IsEngineIdle()) {
            SetStep(mStep + 1);
        }
        break;
    case 4:
        if (mResponse == 2) {
            if (mStepFrame++ > 120) {
                SetStep(mStep + 1);
            }
        } else if (mTtsPlayer.IsEngineIdle()) {
            SetStep(mStep + 1);
        }
        break;
    case 5:
        if (mStepFrame++ > 60) {
            gSceneManager.RequestScene(0x40);
            gSoundManager.StartSeqArc(1, 1, 12);
        }
        break;
    }
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
}

void PrankReactionScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mSpeechWindow.Draw();
    mCast.DrawCharacters();
    mRoom.Draw();
    for (int i = 0; i < 2; i++) {
        Sprite_Draw(&mPromptSprites[i]);
    }
    Model *shadow = mCheekShadow;
    shadow->Draw();
}

void PrankReactionScene::Exit() {
    mCast.Release();
    GetReturnButton(mButtons)->UnmountArchive();
    ArchiveManager_Unmount(&gArchiveManager, "TBM");
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
    mRoom.Release();
    ArchiveManager_Unmount(&gArchiveManager, "M02");
    ModelResources_ReleaseModel(gModelResources, 8);
    ArchiveManager_Unmount(&gArchiveManager, "M03");
    ArchiveManager_Unmount(&gArchiveManager, "SBG");
}

void PrankReactionScene::SetStep(int step) {
    switch (step) {
    case 0:
        mPromptSprites[1].mVisible = FALSE;
        break;
    case 1:
        mPromptSprites[0].mVisible = FALSE;
        mPromptSprites[1].mVisible = TRUE;
        Sprite_SetFrame(&mPromptSprites[1], 0);
        Sprite_SetPlaying(&mPromptSprites[1], TRUE);
        mPauseFrames = 140;
        gSoundManager.StartSeqArc(2, 0x33, 0);
        break;
    case 2:
        mCharacters[0].BlendToAnimation(RESOURCE_BCA0, 0x2D);
        gSoundManager.StartSeqArc(2, 0x33, 1);
        break;
    case 3: {
        SavedCharacter narrator;
        GameData_ReadCharacter(&gGameData, 0, &narrator);
        narrator.SetVoiceOf(&mTtsPlayer);
        Speak(-1, 0x778 + MATH_Rand16(&gRandom, 3) * 2, SpeechWindow::MODE_UNTIL_SPOKEN);
        mCharacters[0].SetFace(5);
        break;
    }
    case 4: {
        mResponse = MATH_Rand16(&gRandom, 6);
        u32 message = 0x77E + mResponse * 2;
        switch (mResponse) {
        case 0:
            Speak(0, message, SpeechWindow::MODE_UNTIL_SPOKEN);
            mCast.mSpeakerFace = 3;
            break;
        case 1:
            Speak(0, message, SpeechWindow::MODE_UNTIL_SPOKEN);
            break;
        case 2:
            Speak(0, message, SpeechWindow::MODE_MANUAL);
            mCast.mSpeakerFace = 7;
            gSoundManager.StartSeqArc(2, 0x33, 2);
            break;
        case 3:
        case 4:
        case 5:
            Speak(0, message, SpeechWindow::MODE_UNTIL_SPOKEN);
            mCast.mSpeakerFace = 2;
            break;
        }
        break;
    }
    }
    mStepFrame = 0;
    mStep = step;
}

void PrankReactionScene::Speak(int speaker, u32 message, int mode) {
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
