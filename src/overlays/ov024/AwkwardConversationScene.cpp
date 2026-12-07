#include "AwkwardConversationScene.h"

#include "GameData.h"
#include "SceneManager.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" {
extern Light gLight1;
void GameData_ReadCharacter(GameData *game, int index, SavedCharacter *character);
BOOL GameData_CharacterExists(GameData *game, int index);
void Light_Reset(Light *light);
void Light_SetRotatedDirection(Light *light, u16 angleX, u16 angleY, u16 angleZ, fx32 x, fx32 y, fx32 z);
void ObjResourceManager_Load(CellLoader *loader, const char *cellPath, const char *charPath, int plane, int resource, int slot);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int planes, int secondPlanes, int firstAlpha, int secondAlpha);
}

static const FloorPos sActorPositions[2] = {{-0x1000, 0x2CCC}, {0x1000, -0x3000}};
static const VecFx32 sCameraTarget = {-0x999, 0x1B33, -0x1333};
static const VecFx32 sCameraPosition = {0xCCC, 0x1B33, 0xB333};
static const int sActorCount[1] = {2};
static const u16 sActorAnimations[2] = {0x44, 0x15};
static const u16 sActorAngles[2] = {0x4000, 0x4800};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void AwkwardConversationScene::StartLoading() {
    if (!mCast.Choose(sActorCount[0])) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/ica_mii_mini_contents_LZ.bin");
    ArchiveManager_MountCompressed(&gArchiveManager, "N82", "Scn/Scene/SceneTestNg44_LZ.bin", 0);
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(&gArchiveManager, "TBM", "Msg/TmdMiniContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSoundManager.LoadGroup(0x17);
    gSoundManager.StartSeqIfNotPlaying(0, 0x22);
    mRoom.Load(mCharacters[0].mInterior);
}

static inline void SetupRoomKeyLight(SceneRoom *room, SceneCast *cast) {
    Light *const firstLight = &gLights[0];
    Camera *const camera = cast->mCamera;
    Light_Reset(firstLight);
    firstLight->mColor = gInteriorTable[room->mRoom.mId].mLightColor;
    Light_SetRotatedDirection(firstLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0x640, -0x258, -0xFA0);
}

void AwkwardConversationScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();
    for (int i = 0; i < sActorCount[0]; i++) {
        mCharacters[i].SetFace(8);
        mCharacters[i].SetAngle(sActorAngles[i]);
        mCharacters[i].mPos.x = sActorPositions[i].x;
        mCharacters[i].mPos.z = sActorPositions[i].z;
        mCharacters[i].SetAnimation(RESOURCE_BCA0, sActorAnimations[i]);
        mCharacters[i].Character::Update();
    }
    mCharacters[0].mHeadPitchNow = 0x400;
    mRoom.Init(2, 3, TRUE);

    Camera_Reset(mCast.mCamera);
    mCast.mCamera->mPosition = sCameraPosition;
    mCast.mCamera->mTarget = sCameraTarget;
    mCast.mCamera->mAngleX = 0;
    mCast.mCamera->mAngleY = 0;
    mCast.mCamera->mAngleZ = 0;
    ScreenLoader_SetPriority(&gScreenLoader, 1, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 0);
    gScreenControl.Set(3);

    Camera *const camera = mCast.mCamera;
    SetupRoomKeyLight(&mRoom, &mCast);
    Light *const secondLight = &gLight1;
    Light_Reset(secondLight);
    secondLight->mColor = gInteriorTable[mRoom.mRoom.mId].mLightColor;
    Light_SetRotatedDirection(secondLight, camera->mAngleX, camera->mAngleY, camera->mAngleZ, 0, -0xFA0, 0x5DC);

    mTtsPlayer.InitEngine();
    ObjResourceManager_Load(&gObjResourceManager, "N82:/OBJ.nsc", "N82:/OBJ.ncg", 0x10, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "N82:/OBJ.ncl", 0x10, -1, -1, -1);
    u16 sequence = MATH_Rand16(&gRandom, 4) + 1;
    Sprite_Init(&mPrompt, 0, sequence, 128, 96, TRUE);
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
    GetReturnButton(mButtons)->Init(0x40, 0x10, 1);
    SetStep(0);
    mCharacters[0].Character::Draw();
    UpdatePromptPosition();
    mRound = 0;
}

void AwkwardConversationScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    mSpeechWindow.Update();
    switch (mStep) {
    case 0:
        if (mStepFrame++ > mPauseFrames) {
            SetStep(mStep + 1);
        }
        break;
    case 5:
        if (mStepFrame++ > mPauseFrames) {
            if (++mRound >= 3) {
                gSceneManager.RequestScene(0x40);
                gSoundManager.StartSeqArc(1, 1, 12);
            } else {
                SetStep(1);
            }
        }
        break;
    case 1:
        if (mStepFrame++ > 60) {
            SetStep(mStep + 1);
        }
        break;
    case 2:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetStep(mStep + 1);
        }
        break;
    case 3:
        if (mReplyMessage == 0x2C0) {
            if (mStepFrame++ > 120) {
                mSpeechWindow.Hide();
                SetStep(mStep + 1);
            }
        } else if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetStep(mStep + 1);
        }
        break;
    case 4:
        if (mStepFrame++ > 60) {
            SetStep(mStep + 1);
        }
        break;
    }
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
    UpdatePromptPosition();
}

void AwkwardConversationScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mSpeechWindow.Draw();
    mCast.DrawCharacters();
    Sprite_Draw(&mPrompt);
    mRoom.Draw();
}

void AwkwardConversationScene::Exit() {
    GetReturnButton(mButtons)->UnmountArchive();
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
    ArchiveManager_Unmount(&gArchiveManager, "TBM");
    mCast.Release();
    ArchiveManager_Unmount(&gArchiveManager, "N82");
    mRoom.Release();
}

void AwkwardConversationScene::SetStep(int step) {
    switch (step) {
    case 0:
    case 5:
        for (int i = 0; i < sActorCount[0]; i++) {
            mCharacters[i].SetFace(8);
        }
        mCharacters[1].mHeadTurn = 1;
        mCharacters[1].mHeadYaw = 0;
        switch (step) {
        case 0:
            mPauseFrames = MATH_Rand16(&gRandom, 120) + 240;
            break;
        case 5:
            mPauseFrames = MATH_Rand16(&gRandom, 480) + 360;
            break;
        }
        break;
    case 1:
        mCharacters[1].mHeadTurn = 1;
        mCharacters[1].mHeadYaw = 0x3000;
        mCharacters[0].mHeadTurn = 1;
        mCharacters[0].mHeadYaw = 0x6000;
        break;
    case 2:
        Speak(0, 0x2B8 + MATH_Rand16(&gRandom, 2) * 2, SpeechWindow::MODE_UNTIL_SPOKEN);
        break;
    case 3: {
        int residents[100];
        int count = 0;
        for (int i = 0; i < 100; i++) {
            if (GameData_CharacterExists(&gGameData, i)) {
                residents[count] = i;
                count++;
            }
        }
        CharacterSpeechTexts texts[2];
        for (int i = 0; i < 2; i++) {
            int resident = MATH_Rand16(&gRandom, count);
            SavedCharacter character;
            GameData_ReadCharacter(&gGameData, residents[resident], &character);
            MakeCharacterSpeechTexts(&texts[i], &character);
        }
        mReplyMessage = 0x2BC + MATH_Rand16(&gRandom, 3) * 2;
        if (mReplyMessage == 0x2C0) {
            Speak(1, mReplyMessage, SpeechWindow::MODE_MANUAL);
        } else {
            Speak(1, mReplyMessage, SpeechWindow::MODE_UNTIL_SPOKEN);
        }
        break;
    }
    case 4:
        mCharacters[0].mHeadTurn = 1;
        mCharacters[0].mHeadYaw = 0;
        break;
    }
    mStepFrame = 0;
    mStep = step;
}

void AwkwardConversationScene::UpdatePromptPosition() {
    MtxFx43 matrix;
    MtxFx33 rotation;
    mCast.mCharacters[0]->GetJointMatrices(CharacterModel::JOINT_NECK, &matrix, &rotation);
    VecFx32 joint = {matrix._30, matrix._31, matrix._32};
    int x;
    int y;
    NNS_G3dWorldPosToScrPos(&joint, &x, &y);
    mPrompt.SetPositionFromVec(x << FX32_SHIFT, y << FX32_SHIFT);
}

void AwkwardConversationScene::Speak(int speaker, u32 message, int mode) {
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
