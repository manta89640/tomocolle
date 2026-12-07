#include "NameCorrectionScene.h"

#include <string.h>

#include "sound/SoundManager.h"

#include "../../scene/MainProgram3d.h"

extern "C" {
extern Light gLight1;
void Light_Reset(Light *light);
}

static const u16 sCharacterAngles[2] = {0x5000, 0x3000};
static const VecFx32 sCameraTarget = {0, 0x1E00, 0x1A00};
static const VecFx32 sCameraPosition = {0, 0x1E00, 0xDA00};
static const VecFx32 sCharacterPositions[2] = {{FX32_ONE, 0, 0}, {-FX32_ONE, 0, 0}};

void NameCorrectionScene::StartLoading() {
    if (!mCast.Choose(2)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    mCast.MountArchives("Mdl/Ica/body_ICA_OLD_LZ.bin");
    gSoundManager.LoadGroup(0x17);
    gSoundManager.StartSeqIfNotPlaying(0, 0x22);
}

#pragma opt_dead_assignments off
void NameCorrectionScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);
    mCast.InitCharacters();

    for (int i = 0; i < 2; i++) {
        mCharacters[i].mPos.x = sCharacterPositions[i].x;
        mCharacters[i].mPos.z = sCharacterPositions[i].y;
        mCharacters[i].mPos.z = sCharacterPositions[i].z;
        mCharacters[i].SetAngle(sCharacterAngles[i]);
        mCharacters[i].BlendToAnimation(RESOURCE_BCA0, 0);
        mCharacters[i].Character::Update();
    }
    Light_Reset(&gLights[0]);
    Light_Reset(&gLight1);
    Camera_Reset(mCast.mCamera);
    mCast.mCamera->mPosition = sCameraPosition;
    mCast.mCamera->mTarget = sCameraTarget;
    mCast.mCamera->mAngleX = 0xFE00;
    mCast.mCamera->mAngleY = 0;
    mCast.mCamera->mAngleZ = 0;
    mTtsPlayer.InitEngine();
    gScreenControl.Set(1);
    SetSpeechStep(0);
}
#pragma opt_dead_assignments reset

void NameCorrectionScene::Update() {
    mTtsPlayer.Update();
    switch (mSpeechStep) {
    case 0:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetSpeechStep(1);
        }
        break;
    case 1:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetSpeechStep(2);
        }
        break;
    case 2:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            SetSpeechStep(1);
        }
        break;
    }
    mCast.LipSync(mTtsPlayer.GetPhonemeName());
    mCast.UpdateCharacters(1);
}

void NameCorrectionScene::Draw() {
    mCast.DrawCharacters();
}

void NameCorrectionScene::Exit() {
    mCast.Release();
}

#pragma opt_dead_assignments off
void NameCorrectionScene::SetSpeechStep(int step) {
    switch (step) {
    case 0:
        mCast.mSpeaker = 0;
        mCast.mSpeakerFace = 1;
        mCast.mCharacters[mCast.mSpeaker]->SetVoiceOf(&mTtsPlayer);
        MI_CpuFill8(mSpeechText, 0, sizeof(mSpeechText));
        strcat(mSpeechText, "ハジメマシテ,");
        strcat(mSpeechText, "トモウシマス");
        mTtsPlayer.Speak(mSpeechText, 0);
        mSpeechStarted = TRUE;
        mCorrectionCount = 0;
        break;
    case 1:
        mCast.mSpeaker = 1;
        mCast.mSpeakerFace = 1;
        mCast.mCharacters[mCast.mSpeaker]->SetVoiceOf(&mTtsPlayer);
        MI_CpuFill8(mSpeechText, 0, sizeof(mSpeechText));
        if (mCorrectionCount <= 0) {
            strcat(mSpeechText, "エート.");
        }
        strcat(mSpeechText, "サン？");
        mTtsPlayer.Speak(mSpeechText, 0);
        mSpeechStarted = TRUE;
        break;
    case 2:
        mCast.mSpeaker = 0;
        mCast.mSpeakerFace = 1;
        if (mCorrectionCount < 2) {
            mCast.mSpeakerFace = 1;
        } else {
            mCast.mSpeakerFace = 3;
        }
        mCast.mCharacters[mCast.mSpeaker]->SetVoiceOf(&mTtsPlayer);
        MI_CpuFill8(mSpeechText, 0, sizeof(mSpeechText));
        strcat(mSpeechText, "チガイマス,");
        strcat(mSpeechText, "デス");
        mTtsPlayer.Speak(mSpeechText, 0);
        mCorrectionCount++;
        break;
    }
    mUnknown07200 = 0;
    mSpeechStep = step;
}
#pragma opt_dead_assignments reset
