#include "ResidentInteractionScene.h"
#include "MainProgram.h"
#include "../../scene/MainProgram3d.h"
#include "GameData.h"
#include "SceneManager.h"
#include "SceneMemory.h"
#include "ScreenControl.h"
#include "sound/SoundManager.h"
#include <wchar.h>
#include "save/SaveBlocks.h"
#include "InteractionPool.h"
#include "text/TextUtil.h"
#include "InteractionContext.h"
#include "InteractionSpeechWindow.h"
#include "InteractionCamera.h"


extern "C" {
void ParticleSystem_Draw(ParticleSystem *particles, int unknown); // Draws the particles
void GameData_WriteCharacter(GameData *game, int index, SavedCharacter *character); // Writes a saved character
void DestroyMainFrameHeap(void);
BOOL ArchiveManager_IsIdle(ArchiveLoader *loader);
extern int gGameClock[];
s64 Clock_GetDateTime(int offset, RTCDate *date, RTCTime *time); // The date and time now, and the same in seconds

BOOL SpriteButton_IsTouched(SpriteButton *button);                // Whether the stylus came down on it
void SpriteButton_SetDisabled(SpriteButton *button, BOOL disabled);
BOOL func_02031d00(SpriteButton *button);                         // Whether it is selected (mUnknownB0)

// Not decompiled yet
}

// What this scene keeps in the main program's gSceneScratch (an array of bytes there) for the scenes it goes to
struct InteractionScratch {
    /* 0x00 */ union {
        u16 mShopItem;
        struct { u8 mUnknown00; u8 mUnknown01; };
    };
    /* 0x02 */ u8 mUnknown02[2];
    /* 0x04 */ BOOL mMenuAvailable[5]; // The menu's first five buttons, as InteractionMenuBar::Refresh takes them back
    /* 0x18 */ u8 mUnknown18[0x58];
};

// 0x70

extern InteractionScratch gSceneScratch;

// The things the character can propose to do (each a scene of its own, which overlay 75 requests), and how many
// saved characters each needs
struct InteractionActivity {
    /* 0x0 */ int mScene;
    /* 0x4 */ u8 mMinCharacters;
    /* 0x5 */ u8 mUnknown5;
    /* 0x6 */ u8 mUnknown6;
    /* 0x7 */ u8 mUnknown7;
    /* 0x8 */ u8 mUnknown8;
    /* 0x9 */ u8 mEnabled;
};

// 0xC

static const InteractionActivity sActivities[20] = {
    {24, 2, 0, 9, 0, 0, 1},    {28, 2, 0, 166, 0, 0, 1},  {43, 2, 1, 14, 1, 0, 1},   {50, 4, 0, 218, 0, 0, 1},
    {54, 1, 1, 24, 1, 0, 1},   {55, 3, 0, 169, 0, 0, 1},  {58, 1, 0, 35, 0, 0, 1},   {61, 2, 1, 104, 0, 0, 1},
    {76, 2, 0, 167, 0, 0, 1},  {77, 2, 0, 151, 0, 0, 1},  {80, 1, 0, 0, 0, 1, 1},    {82, 1, 0, 164, 0, 0, 1},
    {118, 1, 0, 125, 0, 0, 1}, {123, 3, 0, 220, 0, 0, 1}, {136, 1, 0, 219, 0, 0, 1}, {139, 1, 0, 189, 0, 0, 1},
    {141, 1, 0, 153, 0, 0, 1}, {143, 5, 1, 0, 0, 1, 1},   {144, 5, 1, 0, 0, 1, 1},   {145, 2, 0, 0, 0, 1, 1},
};

void MarkActivityProposed(int activity);

// Overlay 75: scenes 0x40 and 0x6C, the scene of touching a Mii ("Scn/Scene/SceneMiiTouch_LZ.bin"). One source
// file by its one static initialiser. Most of it is not decompiled yet.

// An archive's name, as ArchiveManager_MountCompressed takes it: three characters
struct ArchiveName {
    char mName[4];
};

#define sItemArchiveName INTERACTION_POOL(ArchiveName, 0x14) // TEMP pool: "IM?", the item models' archives with a digit

// The saved game's flags and counters that the scene changes (defined at their place, 0x02150540)
static void SetGameFlags(u32 flags, BOOL set);

static u32 GetGameFlags(u32 flags);

static void AddTroublesSolved(int count);

static void ProjectTouch(const ScreenPoint *point, VecFx32 *out, const VecFx32 *planePoint);

static void ProjectTouchBetween(const ScreenPoint *point, VecFx32 *out, fx32 targetWeight, fx32 eyeWeight);

// The scenes after which the visit starts with the pages' entry 23 (CameFromSceneOfTables)
static const int sReturnScenesA[3] = {89, 59, 124};

static const int sReturnScenesB[9] = {130, 131, 132, 133, 134, 135, 183, 185, 184};

static const InteractionSceneEntry sReturnScenesC[7] = {{83, 0xA01}, {117, 0xA01}, {122, 0x501}, {137, 0x501}, {138, 0xA01}, {146, 0xA01}, {147, 0xA03}};

// The planes each change of layout fades, by the new layout and the old
static const int sFadePlanes[4][4] = {{0, 16191, 16191, 16191}, {16191, 0, 16128, 16128}, {16191, 16128, 0, 16128}, {16191, 16128, 16128, 0}};

// The scenes after which the visit starts with the pages' entry 24, and what the touch page does for each
static const InteractionPresentEntry sPresentScenes[20] = {
    {24, 2, 0, 9, 0, 1, {0, 0}},
    {28, 2, 0, 166, 0, 1, {0, 0}},
    {43, 2, 1, 270, 0, 1, {0, 0}},
    {50, 4, 0, 218, 0, 1, {0, 0}},
    {54, 1, 1, 280, 0, 1, {0, 0}},
    {55, 3, 0, 169, 0, 1, {0, 0}},
    {58, 1, 0, 35, 0, 1, {0, 0}},
    {61, 2, 1, 104, 0, 1, {0, 0}},
    {76, 2, 0, 167, 0, 1, {0, 0}},
    {77, 2, 0, 151, 0, 1, {0, 0}},
    {80, 1, 0, 0, 1, 1, {0, 0}},
    {82, 1, 0, 164, 0, 1, {0, 0}},
    {118, 1, 0, 125, 0, 1, {0, 0}},
    {123, 3, 0, 220, 0, 1, {0, 0}},
    {136, 1, 0, 219, 0, 1, {0, 0}},
    {139, 1, 0, 189, 0, 1, {0, 0}},
    {141, 1, 0, 153, 0, 1, {0, 0}},
    {143, 5, 1, 0, 1, 1, {0, 0}},
    {144, 5, 1, 0, 1, 1, {0, 0}},
    {145, 2, 0, 0, 1, 1, {0, 0}},
};

// The scene's two message windows' rectangles
static const ScreenRect sWindowRect0 = {20, 20, 216, 152};

static const ScreenRect sWindowArea0 = {20, 20, 216, 152};

static const ScreenRect sWindowRect1 = {20, 20, 216, 152};

static const ScreenRect sWindowArea1 = {20, 20, 216, 152};

#define sWindowButtonPosition0 INTERACTION_POOL(WindowPoint, 0xA4) // TEMP pool

#define sWindowButtonSize0 INTERACTION_POOL(WindowPoint, 0x18C)    // TEMP pool

#define sWindowTextPosition0 INTERACTION_POOL(WindowPoint, 0x9C)   // TEMP pool

#define sWindowButtonPosition1 INTERACTION_POOL(WindowPoint, 0x1B4) // TEMP pool

#define sWindowButtonSize1 INTERACTION_POOL(WindowPoint, 0x84)     // TEMP pool

#define sWindowTextPosition1 INTERACTION_POOL(WindowPoint, 0x3C)   // TEMP pool

// The chains of messages of the two windows (InteractionMessageSequence)
static const InteractionMessageSequence::Entry sMessageEntries[21] = {
    {0, 0, 103, 60, 0, 0, 21},
    {1, 0, 106, 30, 30, 1, 21},
    {2, 0, 111, 60, 30, 0, 21},
    {3, 0, 119, 30, 30, 1, 21},
    {4, 0, 124, 60, 0, 0, 21},
    {5, 0, 125, 60, 0, 1, 21},
    {6, 0, 126, 60, 0, 0, 7},
    {7, 0, 127, 0, 0, 0, 8},
    {8, 0, 128, 0, 30, 0, 21},
    {9, 0, 133, 45, 0, 0, 21},
    {10, 0, 155, 45, 0, 1, 21},
    {11, 0, 177, 45, 0, 0, 21},
    {12, 0, 180, 45, 0, 0, 21},
    {13, 0, 134, 30, 30, 1, 21},
    {14, 1, 135, 45, 0, 0, 21},
    {15, 1, 136, 0, 0, 0, 21},
    {16, 1, 173, 0, 0, 0, 21},
    {17, 1, 174, 0, 0, 0, 21},
    {18, 1, 179, 0, 0, 0, 21},
    {19, 0, 181, 30, 0, 0, 21},
    {20, 0, 182, 30, 0, 0, 21},
};

// A trouble (CharacterRecord::mTroubleCategory and mTroubleId index gTroubleInfoTables), as src/character/SavedCharacter.cpp
// has it
struct TroubleInfo {
    u32 kind : 8;
    u32 minutes : 16;         // How long it lasts at most
    u32 weight : 8;           // Its weight in the random choice (ChooseTrouble)
    u32 satisfaction : 8;
    u32 mood : 8;             // The mood it puts the character in (SetTroubleMood), 0 to 4
    u32 cooldownMinutes : 12; // Added to mTroubleEnd once it is over
    u32 hasTarget : 4;        // Not 0: about a character or an item, which StartTrouble chooses (mTroubleTarget)
    u32 flags;                // Food troubles: the kinds of food; clothes troubles: the kinds of clothes
}; // 0xC
extern "C" const TroubleInfo *const gTroubleInfoTables[];

// The trouble the character has
static inline const TroubleInfo *GetTrouble(SavedCharacter *character) {
    return &gTroubleInfoTables[character->mTroubleCategory][character->mTroubleId];
}

static inline BOOL IsInTroubleOfKind(SavedCharacter *character, int kind) {
    if (character->IsInTrouble() && GetTrouble(character)->kind == kind) {
        return TRUE;
    }
    return FALSE;
}

// Sets a vector field by field, from a copy
static inline void SetVecFields(VecFx32 *dst, VecFx32 src) {
    dst->x = src.x;
    dst->y = src.y;
    dst->z = src.z;
}

static inline const ItemInfo *GetGoodsInfo(u16 id) {
    return &gGoodsTable[id];
}

static inline const ClothesInfo *GetClothesInfo(u16 id) {
    return &gClothesTable[id];
}


// --- The scene -----------------------------------------------------------------------------------------------------

// The character to visit, its room, and the archives of the scene; after the apartment (scene 0x11) the residents'
// day goes on first, as the island's scenes do it
void ResidentInteractionScene::StartLoading() {
    RTCDate date;
    RTCTime time;
    s64 now = Clock_GetDateTime(gGameClock[0], &date, &time);
    if (gSceneManager.mPreviousSceneId == 0x11 && mSceneId != 0x6C) {
        LimitEventTimes(now);
        UpdateResidents(now, &time);
        StartRandomEvents(now);
        ChooseTouchTalkers(&date, &time);
    }

    int index = GetVisitedIndex();
    GameData_ReadCharacter(&gGameData, index, &mCharacter);
    mCharacter.mIndex = index;
    if (gSceneManager.mPreviousSceneId == 0xB0) {
        mCharacter.CharacterModel::SetArchive("3HM", 0x91, MiiData_GetSex(&mCharacter));
    } else {
        mCharacter.Character::SetArchive("3HM");
    }
    if ((int)gGameData.mUnknownB2[0] < (int)mCharacter.mSatisfyLevel) {
        gGameData.mUnknownB2[0] = mCharacter.mSatisfyLevel;
    }

    mRoom.mId = mCharacter.mInterior;
    mRoom.Mount("CO0", 0);
    mRoom.MountAll("RM?", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TCM", "Msg/TmdCommonMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TTM", "Msg/TmdTroubleMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TIM", "Msg/TmdItemMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TDM", "Msg/TmdCostumeMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TRM", "Msg/TmdRoomMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TEM", "Msg/TmdMiitouchMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "3PM", "Mdl/Misc/Tch/mii_tch_presM_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "3HB", "Mdl/Misc/Tch/mii_tch_balloon_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "3MH", "Mdl/Misc/headManikin_3D_LZ.bin", 0);
    if (mCharacter.mLongActState == 18) {
        ArchiveManager_MountCompressed(&gArchiveManager, "3HT", "Mdl/Goods/gd10_3D_LZ.bin", 0);
    } else {
        ArchiveManager_MountCompressed(&gArchiveManager, "3HT", "Mdl/Misc/Tch/mii_tch_curtain_3D_LZ.bin", 0);
    }
    ArchiveManager_MountCompressed(&gArchiveManager, "EFT", "Mdl/Spl/SplMiiTouchEffect_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "KBD", "Cmn/Kbd/SoftKeyboard_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "SMT", "Scn/Scene/SceneMiiTouch_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "LTL", "Scn/List/List_TouchList_LZ.bin", 0);

    mCharacter.mPersonality = mCharacter.GetPersonality();
    switch (gPersonalityKinds[mCharacter.mPersonality]) {
    case 0:
        ArchiveManager_MountCompressed(&gArchiveManager, "TLM", "Msg/TmdTalkCoolMsgJP_LZ.bin", 0);
        ArchiveManager_MountCompressed(&gArchiveManager, "3HA", "Mdl/Ica/ica_mii_mii_touch_cool_LZ.bin", 0);
        break;
    case 1:
        ArchiveManager_MountCompressed(&gArchiveManager, "TLM", "Msg/TmdTalkDryMsgJP_LZ.bin", 0);
        ArchiveManager_MountCompressed(&gArchiveManager, "3HA", "Mdl/Ica/ica_mii_mii_touch_dry_LZ.bin", 0);
        break;
    case 2:
        ArchiveManager_MountCompressed(&gArchiveManager, "TLM", "Msg/TmdTalkNagomiMsgJP_LZ.bin", 0);
        ArchiveManager_MountCompressed(&gArchiveManager, "3HA", "Mdl/Ica/ica_mii_mii_touch_nagomi_LZ.bin", 0);
        break;
    case 3:
        ArchiveManager_MountCompressed(&gArchiveManager, "TLM", "Msg/TmdTalkNoriMsgJP_LZ.bin", 0);
        ArchiveManager_MountCompressed(&gArchiveManager, "3HA", "Mdl/Ica/ica_mii_mii_touch_nori_LZ.bin", 0);
        break;
    }

    // The three item models' archives: "IM0" to "IM2"
    ArchiveName name;
    ArchiveName archiveName = sItemArchiveName;
    for (int i = 0; i < 3; i++) {
        name = archiveName;
        name.mName[2] = '0' + i;
        InteractionItemModel *model = &mItemModels[i];
        model->SetItem(name.mName, 0);
        ArchiveManager_MountCompressed(&gArchiveManager, model->mArchiveName, model->mArchivePath, 0);
    }
    mMannequin.CharacterModel::SetArchive("3MM", 0, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "3MM", mMannequin.mArchivePath, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, mCharacter.mArchiveName, mCharacter.mArchivePath, 0);

    BOOL keepMusic = FALSE;
    if (gSceneManager.mPreviousSceneId == 0x38) {
        if (GetSceneMemory().mNextMode == 0) {
            keepMusic = TRUE;
        }
    } else if (CameFromSceneOfTable(gSceneManager.mPreviousSceneId)) {
        InteractionScratch *scratch = &gSceneScratch;
        if (scratch->mUnknown00 == 2 && scratch->mUnknown01 == 0) {
            keepMusic = TRUE;
        }
    }
    if (keepMusic) {
        gSceneManager.SetSoundGroup(14);
        gSoundManager.StartSeqIfNotPlaying(0, 21);
        return;
    }
    int previous = gSceneManager.mPreviousSceneId;
    if (previous == 0x5A || previous == 0xB2 || previous == 0xB5 || previous == 0xB3) {
        gSoundManager.StopSeq(0, 1);
        return;
    }
    if (previous == 0x78 && mCharacter.IsInTrouble() && mCharacter.mTroubleCategory == 4) {
        gSoundManager.StopSeq(0, 1);
        return;
    }
    PlayMusic(mCharacter.ChooseMusic());
}

void ResidentInteractionScene::Init() {
    mScreenState = LAYOUT_SMT_UP;
    mMainCharOffset = 0x100;
    mSubCharOffset = 0x190;
    mDrawState = 0;
    mDrawFrames = 0;
    gSoundManager.LoadGroup(77);
    Unused0214ca80();

    mMessageFiles[0].Open("TCM:tmd_common_msg_JP.bmg");
    mMessageFiles[1].Open("TTM:tmd_trouble_msg_JP.bmg");
    mMessageFiles[3].Open("TIM:tmd_item_msg_JP.bmg");
    mMessageFiles[4].Open("TDM:tmd_costume_msg_JP.bmg");
    mMessageFiles[5].Open("TRM:tmd_room_msg_JP.bmg");
    mMessageFiles[6].Open("TEM:tmd_miitouch_msg_JP.bmg");
    switch (gPersonalityKinds[mCharacter.mPersonality]) {
    case 0:
        mMessageFiles[2].Open("TLM:tmd_talk_cool_msg_JP.bmg");
        break;
    case 1:
        mMessageFiles[2].Open("TLM:tmd_talk_dry_msg_JP.bmg");
        break;
    case 2:
        mMessageFiles[2].Open("TLM:tmd_talk_nagomi_msg_JP.bmg");
        break;
    case 3:
        mMessageFiles[2].Open("TLM:tmd_talk_nori_msg_JP.bmg");
        break;
    }

    InitLowerScreen();
    Init3d();
    mClock.Update();
    mCharacter.SetUnknown23CFromFullness(mClock.mSeconds);
    mClothesList.Load();
    mClothesList.SortHeldFirst();
    mInventory.Load();
    mInventory.SortHeldFirst();
    mInteriors.Load();
    mInteriors.SortHeldFirst();
    mMoney = gGameData.mCappedCounter;
    mIslandProgress.Init(&mInventory, &mMoney);

    Sprite_Init(&mSprite013D0, 0, 26, 128, 96, TRUE);
    mSprite013D0.mOverwritePalette = 1;
    mSprite013D0.mVisible = FALSE;
    mTtsPlayer.InitEngine();
    mText.mMessageFile = &mMessageFiles[1];
    mMainCharOffset += mSpeechWindow.Init(mMainCharOffset, &mMessageFiles[1], 4, 16, &mTtsPlayer, TRUE);
    mSpeechWindow.mEnabled = TRUE;
    mSpeechWindow.mText[0].mHAlign = mSpeechWindow.mText[0].mVAlign = 1;
    mSpeechWindow.mText[0].mSprite.mPosition.y = FX32_CONST(159);
    mSpeechWindow.Hide();

    // Two message windows, one on each engine, each with a button and a text
    MessageWindow_Init(&mWindows[0], sWindowRect0);
    MessageWindow_SetScreen(&mWindows[0], "SMT:/Window_down.nsc", 2);
    func_020331bc(&mWindows[0], 0x3F, sWindowArea0);
    MessageWindow_AddTextButtonWithSoundIds(&mWindows[0], 0, 0, 23, 24, sWindowButtonPosition0,
                                            sWindowButtonSize0, &mMessageFiles[0], 4, &gFonts[2].mFont,
                                            16, &mMainCharOffset, 10, -1, 0, -1);
    MessageWindow_AddText(&mWindows[0], &mMessageFiles[6], 103, &gFonts[0].mFont, 16,
                          sWindowTextPosition0, &mMainCharOffset);
    MessageWindow_SetTextsVAlign(&mWindows[0], 1);
    MessageWindow_SetTextsHAlign(&mWindows[0], 1);
    MessageWindow_Init(&mWindows[1], sWindowRect1);
    MessageWindow_SetScreen(&mWindows[1], "SMT:/Window_down.nsc", 0x400);
    func_020331bc(&mWindows[1], 0x3F00, sWindowArea1);
    MessageWindow_AddTextButtonWithSoundIds(&mWindows[1], 0, 4, 2, 3, sWindowButtonPosition1,
                                            sWindowButtonSize1, &mMessageFiles[0], 4, &gFonts[2].mFont,
                                            0x1000, &mSubCharOffset, 10, -1, 0, -1);
    MessageWindow_AddText(&mWindows[1], &mMessageFiles[6], 103, &gFonts[0].mFont, 0x1000,
                          sWindowTextPosition1, &mSubCharOffset);
    MessageWindow_SetTextsVAlign(&mWindows[1], 1);
    MessageWindow_SetTextsHAlign(&mWindows[1], 1);

    mMessageSequence.Init(&mWindows[0], &mWindows[1]);
    mMessageSequence.SetCharacter(&mCharacter);
    mPhysics.Init();
    mPhysics.mCharacter = &mCharacter;
    for (int i = 0; i < 3; i++) {
        mPhysics.AddItem(&mItemModels[i]);
    }
    mTouch.Init();

    mContext.mSceneId = mSceneId;
    mContext.mClothesList = &mClothesList;
    mContext.mInventory = &mInventory;
    mContext.mInteriors = &mInteriors;
    mContext.mMoney = &mMoney;
    mContext.mCommonMessages = &mMessageFiles[0];
    mContext.mTroubleMessages = &mMessageFiles[1];
    mContext.mTalkMessages = &mMessageFiles[2];
    mContext.mItemMessages = &mMessageFiles[3];
    mContext.mCostumeMessages = &mMessageFiles[4];
    mContext.mRoomMessages = &mMessageFiles[5];
    mContext.mMiiTouchMessages = &mMessageFiles[6];
    mContext.mSprite = &mSprite013D0;
    mContext.mSpeechWindow = &mSpeechWindow;
    mContext.mTtsPlayer = &mTtsPlayer;
    mContext.mText = &mText;
    mContext.mIslandProgress = &mIslandProgress;
    mContext.mClock = &mClock;
    mContext.mTouch = &mTouch;
    mContext.mCamera = &mCamera;
    mContext.mLights = &mLights;
    mContext.mPhysics = &mPhysics;
    mContext.mCharacter = &mCharacter;
    mContext.mItemModels = mItemModels;
    mContext.mMannequin = &mMannequin;
    mContext.mRoom = &mRoom;
    mContext.mHeadIcon = &mHeadIcon;
    mContext.mModels[0] = &mModels[0];
    mContext.mModels[1] = &mModels[1];
    mContext.mModels[2] = &mModels[2];
    mContext.mWindows[0] = &mWindows[0];
    mContext.mWindows[1] = &mWindows[1];
    mContext.mMessageSequence = &mMessageSequence;
    mPages.Init(&mMainCharOffset, &mSubCharOffset, &mContext);

    mCharacter.SetContext(&mContext);
    mCharacter.SetVoiceOf(&mTtsPlayer);
    mCharacter.FindRelations();
    mCharacter.Update(FALSE);
    Unused0214a884();
    Start();
}

// Does nothing
void ResidentInteractionScene::Unused0214a884() {}

// The lower screen: its sprites, background, the windows' frame and the dialogue background, and the graphics
// state LoadLayout restores; and the upper screen's sprite cells
void ResidentInteractionScene::InitLowerScreen() {
    ObjResourceManager_LoadCell(&gObjResourceManager, "SMT:/Obj_down.nce", 16, 0);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SMT:/Obj_down.ncg", 16, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "SMT:/Obj_down.ncl", 16, -1, -1, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "SMT:/BG_down.ncl", 47, -1, -1, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SMT:/BG_down.ncg", 6, 0, 0, 0, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "SMT:/Window_down.nsc", 2, 0, 0, 0, 0, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "SMT:/BG_dialogue.nsc", 4, 0, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 4, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 3);
    ScreenControl_SetBlendAlpha(&gScreenControl, 4, 17, 8, 8);
    GraphicsManager_SaveState(gGraphicsManager, mSavedGraphics, 0x3F00);
    ObjResourceManager_LoadCell(&gObjResourceManager, "SMT:/Obj_up.nce", 0x1000, 1);
    ObjResourceManager_LoadCell(&gObjResourceManager, "SMT:/Obj_present.nce", 0x1000, 4);
    ObjResourceManager_LoadCell(&gObjResourceManager, "LTL:/Obj_Touch_list.nce", 0x1000, 2);
}

// Every frame: everything the scene holds, then the change of the upper screen's layout that the pages asked for:
// fade out, load, fade in
void ResidentInteractionScene::Update() {
    mClock.UpdateIfArchiveIdle();
    mCamera.Update();
    mLights.Update();
    mPhysics.Update();
    func_0207b138(mParticles.mManager);
    mHeadIcon.Update();
    mCharacter.Update(TRUE);
    mRoom.Update();
    MessageWindow_Update(&mWindows[0]);
    MessageWindow_Update(&mWindows[1]);
    mMessageSequence.Update();
    mTouch.Update();
    mPages.Update();
    mTtsPlayer.Update();

    switch (mScreenState) {
    case LAYOUT_SMT_UP:
    case LAYOUT_LIST:
    case LAYOUT_KEYBOARD:
    case LAYOUT_SMT_DOWN:
        if (mPages.mRequestedLayout == 0) {
            break;
        }
        mRequestedLayout = mPages.mRequestedLayout;
        mBrightness = 0;
        mLayout = mScreenState;
        mScreenState = SCREEN_FADE_OUT;
        mSpeechWindow.mEnabled = FALSE;
        mPages.SetActive(FALSE);
        break;
    case SCREEN_FADE_OUT:
        mBrightness += 2;
        mBrightness = MATH_CLAMP(mBrightness, 0, 16);
        mNextLayout = GetLayout(mRequestedLayout);
        ScreenControl_SetBlendBrightness(&gScreenControl, sFadePlanes[mNextLayout][mLayout], mBrightness);
        if (mBrightness >= 16) {
            mScreenState = SCREEN_LOAD;
        }
        break;
    case SCREEN_LOAD:
        LoadLayout(mRequestedLayout);
        mBrightness = 16;
        mScreenState = SCREEN_FADE_IN;
        mPages.mWaitingForLayout = FALSE;
        break;
    case SCREEN_FADE_IN:
        mBrightness -= 2;
        mBrightness = MATH_CLAMP(mBrightness, 0, 16);
        ScreenControl_SetBlendBrightness(&gScreenControl, sFadePlanes[mNextLayout][mLayout], mBrightness);
        if (mBrightness <= 0) {
            ScreenControl_SetBlendAlpha(&gScreenControl, 4, 17, 8, 8);
            mScreenState = mNextLayout;
            mSpeechWindow.mEnabled = TRUE;
            mPages.SetActive(TRUE);
        }
        break;
    }
    mSpeechWindow.Update();
}

// The layout that LoadLayout's request shows
int ResidentInteractionScene::GetLayout(int request) {
    int layout = LAYOUT_SMT_UP;
    switch (request) {
    case 0:
    case 1:
        layout = LAYOUT_SMT_UP;
        break;
    case 2:
        layout = LAYOUT_LIST;
        break;
    case 3:
        layout = LAYOUT_KEYBOARD;
        break;
    case 4:
        layout = LAYOUT_SMT_DOWN;
        break;
    }
    return layout;
}

// Loads the upper screen's backgrounds and sprites of a layout (request 1 to 4: LAYOUT_SMT_UP to LAYOUT_SMT_DOWN)
// over the state InitLowerScreen saved, and returns the layout
#pragma push
#pragma opt_propagation off
int ResidentInteractionScene::LoadLayout(int request) {
    int layout = LAYOUT_SMT_UP;
    switch (request) {
    case 0:
        break;
    case 1:
        GraphicsManager_RestoreState(gGraphicsManager, mSavedGraphics, 0x3F00);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x100, 0);
        PaletteLoader_LoadFile(&gPaletteLoader, "SMT:/BG_up.ncl", 0x2F00, -1, -1, -1);
        VramTransferQueue_LoadFile(&gVramTransferQueue, "SMT:/BG_up.ncg", 0x2F00, 0, 0, 0, -1);
        ScreenLoader_LoadFile(&gScreenLoader, "SMT:/BG_up.nsc", 0x100, 0, 0, 0, 0, -1);
        gScreenControl.Set(0x1111);
        ScreenLoader_SetPriority(&gScreenLoader, 0x100, 3);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x2F00, 0);
        ScreenLoader_SetScrollY(&gScreenLoader, 0x2F00, 0);
        PaletteLoader_SetBackdrop(&gPaletteLoader, 0, 0x101);
        ObjResourceManager_LoadCell(&gObjResourceManager, "SMT:/Obj_up.nce", 0x1000, 1);
        VramTransferQueue_LoadFile(&gVramTransferQueue, "SMT:/Obj_up.ncg", 0x1000, 0, 0, 0, -1);
        PaletteLoader_LoadFile(&gPaletteLoader, "SMT:/Obj_up.ncl", 0x1000, -1, -1, -1);
        gScreenControl.mUnknown44 = 0;
        gScreenControl.mUnknown44Changed = TRUE;
        layout = LAYOUT_SMT_UP;
        break;
    case 2:
        GraphicsManager_RestoreState(gGraphicsManager, mSavedGraphics, 0x3F00);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x100, 0);
        PaletteLoader_LoadFile(&gPaletteLoader, "LTL:/BG_list.ncl", 0x2F00, -1, -1, -1);
        VramTransferQueue_LoadFile(&gVramTransferQueue, "LTL:/BG_list.ncg", 0x2F00, 0, 0, 0, -1);
        ScreenLoader_LoadFile(&gScreenLoader, "LTL:/BG_list.nsc", 0x100, 0, 0, 0, 0, -1);
        switch (mPages.mListFrame) {
        case 0:
            ScreenLoader_LoadFile(&gScreenLoader, "LTL:/BG_Touch_frame.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        case 1:
            ScreenLoader_LoadFile(&gScreenLoader, "LTL:/BG_Touchtxt_frame.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        }
        ScreenLoader_SetPriority(&gScreenLoader, 0x100, 3);
        ScreenLoader_SetPriority(&gScreenLoader, 0x200, 2);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x2F00, 0);
        ScreenLoader_SetScrollY(&gScreenLoader, 0x2F00, 0);
        gScreenControl.Set(0x1311);
        PaletteLoader_LoadFile(&gPaletteLoader, "LTL:/Obj_list.ncl", 0x1000, -1, -1, -1);
        VramTransferQueue_LoadFile(&gVramTransferQueue, "LTL:/Obj_list.ncg", 0x1000, 0, 0, 0, -1);
        ObjResourceManager_LoadCell(&gObjResourceManager, "LTL:/Obj_Touch_list.nce", 0x1000, 2);
        gScreenControl.mUnknown44 = 1;
        gScreenControl.mUnknown44Changed = TRUE;
        layout = LAYOUT_LIST;
        break;
    case 3:
        GraphicsManager_RestoreState(gGraphicsManager, mSavedGraphics, 0x3F00);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x100, 0);
        PaletteLoader_LoadFile(&gPaletteLoader, "KBD:/keyboardColor.ncl", 0x2F00, -1, -1, -1);
        VramTransferQueue_LoadFile(&gVramTransferQueue, "KBD:/bg_keyboard.ncg", 0x2F00, 0, 0, 0, -1);
        switch (mPages.mKeyboardLayout) {
        case 0:
            ScreenLoader_LoadFile(&gScreenLoader, "KBD:/bg_keyboard_10.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        case 1:
            ScreenLoader_LoadFile(&gScreenLoader, "KBD:/bg_keyboard_16.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        case 2:
            ScreenLoader_LoadFile(&gScreenLoader, "KBD:/bg_keyboard_6.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        case 3:
            ScreenLoader_LoadFile(&gScreenLoader, "KBD:/bg_keyboard_8.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        case 4:
            ScreenLoader_LoadFile(&gScreenLoader, "KBD:/bg_keyboard_Q.nsc", 0x200, 0, 0, 0, 0, -1);
            break;
        }
        ScreenLoader_SetPriority(&gScreenLoader, 0x100, 2);
        ScreenLoader_SetPriority(&gScreenLoader, 0x200, 3);
        G2S_SetBG0Control(GX_BG_SCRSIZE_TEXT_256x256, GX_BG_COLORMODE_16, GX_BG_SCRBASE_0x3000,
                          GX_BG_CHARBASE_0x08000, GX_BG_EXTPLTT_01);
        gScreenControl.Set(0x1311);
        gScreenControl.mUnknown44 = 1;
        gScreenControl.mUnknown44Changed = TRUE;
        layout = LAYOUT_KEYBOARD;
        break;
    case 4: {
        GraphicsManager_RestoreState(gGraphicsManager, mSavedGraphics, 0x3F00);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x100, 0);
        PaletteLoader_LoadFile(&gPaletteLoader, "SMT:/BG_down.ncl", 0x2F00, -1, -1, -1);
        VramTransferQueue_LoadFile(&gVramTransferQueue, "SMT:/BG_down.ncg", 0x2F00, 0, 0, 0, -1);
        ScreenLoader_LoadFile(&gScreenLoader, "SMT:/BG_down.nsc", 0x100, 0, 0, 0, 0, -1);
        gScreenControl.Set(0x1111);
        ScreenLoader_SetPriority(&gScreenLoader, 0x100, 3);
        ScreenLoader_SetScrollX(&gScreenLoader, 0x2F00, 0);
        ScreenLoader_SetScrollY(&gScreenLoader, 0x2F00, 0);
        PaletteLoader_LoadFile(&gPaletteLoader, "SMT:/Obj_present.ncl", 0x1000, -1, -1, -1);
        int offset = 0;
        int size = offset - 1;
        VramTransferQueue_LoadFile(&gVramTransferQueue, "SMT:/Obj_present.ncg", 0x1000, offset, offset, offset, size);
        ObjResourceManager_LoadCell(&gObjResourceManager, "SMT:/Obj_present.nce", 0x1000, 4);
        gScreenControl.mUnknown44 = 1;
        gScreenControl.mUnknown44Changed = TRUE;
        layout = LAYOUT_SMT_DOWN;
        break;
    }
    }
    return layout;
}
#pragma pop

// For the first nine frames the room and the character are updated from here as well
void ResidentInteractionScene::Draw() {
    MessageWindow_Draw(&mWindows[0]);
    MessageWindow_Draw(&mWindows[1]);
    mPages.Draw();
    Sprite_Draw(&mSprite013D0);

    switch (mDrawState) {
    case 0:
        mRoom.Update();
        mCharacter.Update(FALSE);
        mDrawFrames++;
        if (mDrawFrames >= 9) {
            mDrawState = 1;
        }
        break;
    case 1:
        break;
    }

    ParticleSystem_Draw(&mParticles, 0);
    mCharacter.Draw();
    mFace.Draw();
    mMannequin.Draw();
    mRoom.RoomModels::Draw();
    for (int i = 0; i < 3; i++) {
        mItemModels[i].Draw();
    }
    mSpeechWindow.Draw();
}

// NOT MATCHING (the copy of the camera's eye and target only): the original keeps the camera's address in r5 and
// loads the words in pairs before storing them (x, y; store x; z, target x; store y and z together; ...), where
// this loads and stores one at a time through r1. Whole-vector and field-by-field assignments compile alike; a
// local pointer to the camera is worse.
// Saves what the scene changed (the character, with the date of this meeting, and the lists of clothes, goods and
// interiors), keeps the camera for the next scene, and unmounts the scene's archives
void ResidentInteractionScene::Exit() {
    RTCDate date;
    date.year = mClock.mDate.year;
    date.month = mClock.mDate.month;
    date.day = mClock.mDate.day;
    date.week = mClock.mDate.week;
    mCharacter.SetMeetDate(&date);
    GameData_WriteCharacter(&gGameData, mCharacter.mIndex, &mCharacter);
    if ((int)gGameData.mUnknownB2[0] < (int)mCharacter.mSatisfyLevel) {
        gGameData.mUnknownB2[0] = mCharacter.mSatisfyLevel;
    }
    mClothesList.Save();
    mInventory.Save();
    mInteriors.Save();
    gGameData.SetCappedCounter(mMoney);

    gSceneMemory.mCameraPosition = gCamera.mEye;
    gSceneMemory.mCameraTarget = gCamera.mTarget;

    DestroyMainFrameHeap();
    ArchiveManager_Unmount(&gArchiveManager, "KBD");
    ArchiveManager_Unmount(&gArchiveManager, "SMT");
    ArchiveManager_Unmount(&gArchiveManager, "LTL");
    ArchiveManager_Unmount(&gArchiveManager, "TCM");
    ArchiveManager_Unmount(&gArchiveManager, "TTM");
    ArchiveManager_Unmount(&gArchiveManager, "TLM");
    ArchiveManager_Unmount(&gArchiveManager, "TIM");
    ArchiveManager_Unmount(&gArchiveManager, "TDM");
    ArchiveManager_Unmount(&gArchiveManager, "TRM");
    ArchiveManager_Unmount(&gArchiveManager, "TEM");
    ModelResources_ReleaseModel(gModelResources, 0);
    ModelResources_ReleaseModel(gModelResources, 1);
    ModelResources_ReleaseModel(gModelResources, 2);
    ModelResources_ReleaseModel(gModelResources, 4);
    ArchiveManager_Unmount(&gArchiveManager, "3HA");
    ArchiveManager_Unmount(&gArchiveManager, "3HB");
    ArchiveManager_Unmount(&gArchiveManager, "3HT");
    ArchiveManager_Unmount(&gArchiveManager, "EFT");
    ModelResources_ReleaseModel(gModelResources, 12);
    ModelResources_ReleaseModel(gModelResources, 13);
    ArchiveManager_Unmount(&gArchiveManager, "3MM");
    ArchiveManager_Unmount(&gArchiveManager, "3MH");
    ModelResources_ReleaseModel(gModelResources, 17);
    ArchiveManager_Unmount(&gArchiveManager, "3PM");
    mRoom.ReleaseAll();
    ArchiveManager_Unmount(&gArchiveManager, "3HM");
    for (int i = 0; i < 3; i++) {
        ArchiveManager_Unmount(&gArchiveManager, mItemModels[i].mArchiveName);
        ModelResources_ReleaseModel(gModelResources, i + 14);
    }
}

// The first page, by the scene the game comes from (and in the tutorial's scene, by the tutorial's step); then the
// scene runs a first frame at once
void ResidentInteractionScene::Start() {
    if (gSceneManager.mPreviousSceneId == 0x68) {
        mScreenState = LAYOUT_LIST;
        mPages.mListFrame = 0;
        LoadLayout(2);
        mPages.Start(2);
    } else if (gSceneManager.mPreviousSceneId == 0x1E) {
        mScreenState = LAYOUT_LIST;
        mPages.mListFrame = 0;
        LoadLayout(2);
        mPages.Start(3);
    } else if (gSceneManager.mPreviousSceneId == 0x35) {
        mScreenState = LAYOUT_LIST;
        mPages.mListFrame = 0;
        LoadLayout(2);
        mPages.Start(4);
    } else if (gSceneManager.mPreviousSceneId == 0x1A) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(5);
        MI_CpuFill8(&gSceneScratch, 0, 100);
    } else if (gSceneManager.mPreviousSceneId == 0x5B) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(1);
    } else if (gSceneManager.mPreviousSceneId == 0xAF) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(18);
    } else if (gSceneManager.mPreviousSceneId == 0xB2) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(19);
    } else if (gSceneManager.mPreviousSceneId == 0x5A) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(20);
    } else if (gSceneManager.mPreviousSceneId == 0xB3) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(21);
    } else if (gSceneManager.mPreviousSceneId == 0xB5) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(22);
    } else if (gSceneManager.mPreviousSceneId == 0x34 || gSceneManager.mPreviousSceneId == 0x51 ||
               gSceneManager.mPreviousSceneId == 0x31) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(1);
    } else if (gSceneManager.mPreviousSceneId == 0x3C) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(1);
    } else if (gSceneManager.mPreviousSceneId == 0xBF) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(11);
    } else if (gSceneManager.mPreviousSceneId == 0xB0) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(12);
    } else if (gSceneManager.mPreviousSceneId == 0x54) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(13);
    } else if (gSceneManager.mPreviousSceneId == 0xA3) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(14);
    } else if (gSceneManager.mPreviousSceneId == 0xAA) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(16);
    } else if (gSceneManager.mPreviousSceneId == 0x22) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(15);
    } else if ((u32)(gSceneManager.mPreviousSceneId - 0x77) <= 0x79 - 0x77) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(17);
    } else if (CameFromSceneOfTables(gSceneManager.mPreviousSceneId)) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(23);
    } else if (CameFromSceneOfPresentTable(gSceneManager.mPreviousSceneId)) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(24);
    } else if (gSceneManager.mPreviousSceneId == 0x8E) {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(0);
    } else if (gSceneManager.mPreviousSceneId == 0x38) {
        InteractionScratch *scratch = &gSceneScratch;
        switch (scratch->mUnknown00) {
        case 0:
            switch (scratch->mUnknown01) {
            case 0:
                mScreenState = LAYOUT_SMT_UP;
                LoadLayout(1);
                mPages.Start(6);
                break;
            case 1:
                mScreenState = LAYOUT_SMT_DOWN;
                LoadLayout(4);
                mPages.Start(7);
                break;
            }
            break;
        case 1:
            switch (scratch->mUnknown01) {
            case 0:
            case 1:
                mScreenState = LAYOUT_SMT_UP;
                LoadLayout(1);
                mPages.Start(8);
                break;
            }
            break;
        }
    } else if (gSceneManager.mPreviousSceneId == 0x40) {
        switch (GetSceneMemory().mNextMode) {
        case 0:
            mScreenState = LAYOUT_SMT_UP;
            LoadLayout(1);
            mPages.Start(9);
            break;
        case 1:
            mScreenState = LAYOUT_SMT_UP;
            LoadLayout(1);
            mPages.Start(10);
            break;
        }
    } else if (mSceneId == 0x6C) {
        // The tutorial's visits
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.HideMenu(TRUE);
        if (gSceneMemory.mTutorialStep == 9) {
            mCharacter.mTroubleState = 1;
            mCharacter.mTroubleCategory = 0;
            mCharacter.mTroubleId = 0;
            mCharacter.mTroubleTarget = 0;
            mCharacter.mTroubleEnd = 0x7FFFFFFFFFFFFFFF;
            mPages.Start(25);
        } else if (gSceneMemory.mTutorialStep == 12) {
            mCharacter.mTroubleState = 3;
            mPages.Start(26);
            AddTroublesSolved(1);
        } else if (gSceneMemory.mTutorialStep == 17 || gSceneMemory.mTutorialStep == 22) {
            mCharacter.mTroubleState = 1;
            mCharacter.mTroubleCategory = 0;
            mCharacter.mTroubleId = 57;
            mCharacter.mTroubleTarget = 0;
            mCharacter.mTroubleEnd = 0x7FFFFFFFFFFFFFFF;
            mPages.Start(0);
        }
    } else if (gIslandState.GetUnknown44(4) == 0 && mCharacter.mIndex == 0 &&
               !mCharacter.IsTroubleOfCategory34OrKind20()) {
        mCharacter.ClearTrouble();
        mCharacter.mTroubleCategory = 9;
        mCharacter.mTroubleId = 0;
        mCharacter.mTroubleState = 1;
        mCharacter.mTroubleEnd = 0x7FFFFFFFFFFFFFFF;
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(0);
    } else {
        mScreenState = LAYOUT_SMT_UP;
        LoadLayout(1);
        mPages.Start(0);
    }
    Update();
    Draw();
}

// Which saved character the scene visits: in the tutorial's scene the first or the second, by the step; otherwise
// the first of the scene memory's, or the first saved character when there is none
int ResidentInteractionScene::GetVisitedIndex() {
    u8 index;
    if (mSceneId == 0x6C) {
        switch (gSceneMemory.mTutorialStep) {
        case 9:
        case 12:
            index = 0;
            break;
        case 17:
        case 22:
            index = 1;
            break;
        }
    } else {
        index = gSceneMemory.mCharacters[0];
        if (index == 0xFF) {
            index = 0;
        } else if (index >= 100) {
            index = 0;
        } else if (!GameData_IsCharacterSlotUsed(&gGameData, index)) {
            index = 0;
        }
    }
    return index;
}

// Whether the scene the game comes from is one of a set of twelve, or of the next table's
BOOL ResidentInteractionScene::CameFromSceneOfTables(int sceneId) {
    BOOL found = FALSE;
    for (int i = 0; i < 3; i++) {
        if (sceneId == sReturnScenesA[i]) {
            found = TRUE;
        }
    }
    for (int i = 0; i < 9; i++) {
        if (sceneId == sReturnScenesB[i]) {
            found = TRUE;
        }
    }
    return found | CameFromSceneOfTable(sceneId);
}

BOOL ResidentInteractionScene::CameFromSceneOfTable(int sceneId) {
    BOOL found = FALSE;
    for (int i = 0; i < 7; i++) {
        if (sceneId == sReturnScenesC[i].mSceneId) {
            found = TRUE;
        }
    }
    return found;
}

BOOL ResidentInteractionScene::CameFromSceneOfPresentTable(int sceneId) {
    BOOL found = FALSE;
    for (int i = 0; i < 20; i++) {
        if (sPresentScenes[i].mUnknown9 == 1 && sceneId == sPresentScenes[i].mSceneId) {
            found = TRUE;
        }
    }
    return found;
}

// Expire last hour's touch news and choose residents for the current hour.
// The pool stays fixed throughout the draw, so a resident can be chosen more than once.
void ResidentInteractionScene::ChooseTouchTalkers(RTCDate *date, RTCTime *time) {
    int month = date->month;
    int day = date->day;
    int hour = time->hour;
    int residents = 0;
    int current = 0;
    int count = 0;
    int candidates[100];
    for (int i = 0; i < 100; i++) {
        if (GameData_CharacterExists(&gGameData, i)) {
            residents++;
            if (GameData_GetCharacterTouchNewsKind(&gGameData, i)) {
                SavedCharacter saved;
                GameData_ReadCharacter(&gGameData, i, &saved);
                int lastMonth = saved.mTouchTalkMonth;
                int lastDay = saved.mTouchTalkDay;
                int lastHour = saved.mTouchTalkHour;
                if (lastMonth == month && lastDay == day && lastHour == hour) {
                    current++;
                } else {
                    saved.ResetTouchTalk();
                    GameData_WriteCharacter(&gGameData, i, &saved);
                }
            }
            if (!GameData_GetCharacterTouchNewsKind(&gGameData, i)) {
                candidates[count] = i;
                count++;
            }
        }
    }
    int limit = MATH_CLAMP(residents + 1, 0, residents);
    for (int i = current; i < limit; i++) {
        int index = candidates[MATH_Rand16(&gRandom, count)];
        SavedCharacter saved;
        GameData_ReadCharacter(&gGameData, index, &saved);
        int year = saved.mBirthYear;
        int birthMonth = saved.GetParameter(PARAM_BIRTH_MONTH);
        int birthDay = saved.GetParameter(PARAM_BIRTH_DAY);
        int kind;
        if ((!birthMonth || !birthDay) && (int)MATH_Rand16(&gRandom, 2000) < 100) {
            kind = 2;
        } else if (birthMonth == month && birthDay == day && year != saved.mBirthdayNewsYear) {
            kind = 1;
        } else {
            kind = 0xFE;
        }
        saved.mTouchNewsKind = kind;
        saved.mTouchTalkMonth = month;
        saved.mTouchTalkDay = day;
        saved.mTouchTalkHour = hour;
        GameData_WriteCharacter(&gGameData, index, &saved);
    }
}

// Does nothing
void ResidentInteractionScene::Unused0214ca80() {}

// --- The scene's lower-screen pages (scene+0x30B50) ----------------------------------------------------------------

// Every page from the context. The pages of the sub engine all start their sprites at the same character offset
// (one is shown at a time); the offset left after them is the furthest any went, where the keyboard's go.
void InteractionPages::Init(int *mainCharOffset, int *subCharOffset, InteractionContext *context) {
    int start = *subCharOffset;
    int end = 0;
    mContext = context;
    mSpeechWindow = context->mSpeechWindow;
    mTracker = context->mTouch;
    mCharacter = context->mCharacter;
    mWaitingForLayout = FALSE;
    mActive = TRUE;
    mRequestedLayout = 0;
    mListFrame = 0;
    mKeyboardLayout = 1;
    mTouch.Init(context->mTouch, context->mCharacter);

    mListPage.Init(context, subCharOffset);
    if (end < *subCharOffset) {
        end = *subCharOffset;
    }
    *subCharOffset = start;
    mOptionPage.Init(context, subCharOffset);
    if (end < *subCharOffset) {
        end = *subCharOffset;
    }
    *subCharOffset = start;
    mKeyboardPage.Init(context, subCharOffset);
    if (end < *subCharOffset) {
        end = *subCharOffset;
    }
    *subCharOffset = start;
    mProfilePage.Init(context, subCharOffset);
    mProfilePage.Refresh();
    if (end < *subCharOffset) {
        end = *subCharOffset;
    }
    *subCharOffset = start;

    mMenuBar.Init(context);
    mTouchPage.Init(context, &mTouch, &mMenuBar);
    mTalkPage.Init(context, mainCharOffset, &mMenuBar, &mProfilePage);
    mGiftPage.Init(context, &mTouch, &mProfilePage, &mCounter);
    mPresentPage.Init(context, &mTouch);
    mCounter.Init(context, mainCharOffset);
    mKeyboardPage.mObjCharOffset = end;
    *subCharOffset = end;
    mPage = mNextPage = PAGE_TOUCH;
}

// The page asked for last, unless the scene is changing the upper screen; the menu every frame
void InteractionPages::Update() {
    mRequestedLayout = 0;
    if (!mWaitingForLayout) {
        mPage = mNextPage;
        switch (mPage) {
        case PAGE_TOUCH:
            UpdateTouchPage();
            break;
        case PAGE_TALK:
            UpdateTalkPage();
            break;
        case PAGE_GIFT:
            UpdateGiftPage();
            break;
        case PAGE_PRESENT:
            UpdatePresentPage();
            break;
        case PAGE_LIST_GIVE:
            UpdateListGivePage();
            break;
        case PAGE_LIST_GIVE_FROM_SHOP:
            UpdateListGiveFromShopPage();
            break;
        case PAGE_LIST_DRESS:
            UpdateListDressPage();
            break;
        case PAGE_CONFESSION_OUTFIT:
            UpdateConfessionOutfitPage();
            break;
        case PAGE_KEYBOARD:
            UpdateKeyboardPage();
            break;
        case PAGE_OPTIONS:
            UpdateOptionPage();
            break;
        }
    }
    mMenuBar.Update();
}

// The touch page: when it is done, what it asked for (its mResult)
void InteractionPages::UpdateTouchPage() {
    mProfilePage.Update();
    mCounter.Update();
    mTouchPage.Update();
    if (mTouchPage.mLastState != InteractionTouchPage::STATE_DONE) {
        return;
    }
    switch (mTouchPage.mResult) {
    case 0:
        if (mContext->mSceneId == 0x40) {
            mTalkPage.mTopic = 0;
            mTalkPage.mNextState = InteractionTalkPage::STATE_START;
            mNextPage = PAGE_TALK;
        } else if (mContext->mSceneId == 0x6C) {
            mTalkPage.mTopic = 4;
            mTalkPage.mNextState = InteractionTalkPage::STATE_START;
            mNextPage = PAGE_TALK;
        }
        mTouchPage.SetMenuDisabled(TRUE);
        break;
    case 1:
        if (mContext->mSceneId == 0x40) {
            mTalkPage.mTopic = 0;
            mTalkPage.mNextState = InteractionTalkPage::STATE_START;
            mNextPage = PAGE_TALK;
        } else if (mContext->mSceneId == 0x6C) {
            mTalkPage.mTopic = 4;
            mTalkPage.mNextState = InteractionTalkPage::STATE_START;
            mNextPage = PAGE_TALK;
        }
        break;
    case 2:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mTouchPage.SetMenuDisabled(TRUE);
        mGiftPage.mReaction = 4;
        mGiftPage.SetItemReaction(mContext->mGiftReaction, mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 3:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mTouchPage.SetMenuDisabled(TRUE);
        mGiftPage.mReaction = 6;
        mGiftPage.SetValue(mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 4:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mTouchPage.SetMenuDisabled(TRUE);
        mGiftPage.mReaction = 9;
        mGiftPage.SetValue(mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 5:
        mListPage.mMode = InteractionListPage::MODE_GIVE;
        mListPage.mTab = 0;
        mListPage.mNextState = InteractionListPage::STATE_OPEN;
        mTouchPage.SetMenuDisabled(TRUE);
        mWaitingForLayout = TRUE;
        mRequestedLayout = 2;
        mListFrame = 0;
        mNextPage = PAGE_LIST_GIVE;
        break;
    case 6:
        mListPage.mMode = InteractionListPage::MODE_DRESS;
        mListPage.mTab = 0;
        mListPage.mNextState = InteractionListPage::STATE_OPEN;
        mTouchPage.SetMenuDisabled(TRUE);
        mWaitingForLayout = TRUE;
        mRequestedLayout = 2;
        mListFrame = 1;
        mNextPage = PAGE_LIST_DRESS;
        break;
    case 7:
        wcscpy(mKeyboardPage.mInitialText, mCharacter->mMotto);
        mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_EDIT_MOTTO;
        mKeyboardPage.mNextState = InteractionKeyboardPage::STATE_OPEN;
        mTouchPage.SetMenuDisabled(TRUE);
        mWaitingForLayout = TRUE;
        mRequestedLayout = 3;
        mKeyboardLayout = 1;
        mNextPage = PAGE_KEYBOARD;
        break;
    case 8:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 4;
        mGiftPage.SetItemReaction(0, 30);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mTouchPage.SetMenuDisabled(TRUE);
        mNextPage = PAGE_GIFT;
        break;
    case 9:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 4;
        mGiftPage.SetItemReaction(3, -30);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mTouchPage.SetMenuDisabled(TRUE);
        mNextPage = PAGE_GIFT;
        break;
    case 10:
        mKeyboardPage.mNextState = InteractionKeyboardPage::STATE_OPEN;
        mTouchPage.SetMenuDisabled(TRUE);
        mWaitingForLayout = TRUE;
        mRequestedLayout = 3;
        mKeyboardLayout = 1;
        mNextPage = PAGE_KEYBOARD;
        break;
    case 11:
        mOptionPage.UpdateDone();
        mOptionPage.mResetCharacterOnOpen = 0;
        mOptionPage.mNextState = InteractionOptionPage::STATE_OPEN;
        mTouchPage.SetMenuDisabled(TRUE);
        mWaitingForLayout = TRUE;
        mRequestedLayout = 4;
        mNextPage = PAGE_OPTIONS;
        break;
    case 12:
        mPresentPage.mAlwaysShowPrizeIcon = TRUE;
        mPresentPage.Start();
        mTouchPage.SetMenuDisabled(TRUE);
        mNextPage = PAGE_PRESENT;
        break;
    case 13:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 28;
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mTouchPage.SetMenuDisabled(TRUE);
        mNextPage = PAGE_GIFT;
        break;
    case 14:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 17;
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mTouchPage.SetMenuDisabled(TRUE);
        mNextPage = PAGE_GIFT;
        break;
    case 15:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 29;
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mTouchPage.SetMenuDisabled(TRUE);
        mNextPage = PAGE_GIFT;
        break;
    }
}

// The talk page: when it is done, what its answer leads to (its mResult)
void InteractionPages::UpdateTalkPage() {
    mProfilePage.Update();
    mCounter.Update();
    mTalkPage.Update();
    if (mTalkPage.mState != InteractionTalkPage::STATE_DONE) {
        return;
    }
    switch (mTalkPage.mResult) {
    case 0:
        mTouchPage.SetMenuDisabled(FALSE);
        mTouchPage.mEntry = 0;
        mTouchPage.mState = InteractionTouchPage::STATE_START;
        mNextPage = PAGE_TOUCH;
        break;
    case 1:
        mListPage.mMode = InteractionListPage::MODE_GIVE;
        mListPage.mTab = 0;
        mListPage.mNextState = InteractionListPage::STATE_OPEN;
        mWaitingForLayout = TRUE;
        mRequestedLayout = 2;
        mListFrame = 0;
        mNextPage = PAGE_LIST_GIVE;
        break;
    case 2:
        // A word to teach: the keyboard by the trouble
        switch (mCharacter->mTroubleId) {
        case 0:
            mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_TEACH_MOTTO;
            mKeyboardLayout = 1;
            break;
        case 1:
            mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_TEACH_HAPPY_MOTTO;
            mKeyboardLayout = 3;
            break;
        case 2:
            mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_TEACH_ANGRY_MOTTO;
            mKeyboardLayout = 3;
            break;
        case 3:
            mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_TEACH_SAD_MOTTO;
            mKeyboardLayout = 3;
            break;
        case 4:
            mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_TEACH_WORRIED_MOTTO;
            mKeyboardLayout = 3;
            break;
        }
        mKeyboardPage.mNextState = InteractionKeyboardPage::STATE_OPEN;
        mWaitingForLayout = TRUE;
        mRequestedLayout = 3;
        mNextPage = PAGE_KEYBOARD;
        break;
    case 5:
        mListPage.mMode = InteractionListPage::MODE_CONFESSION_OUTFIT;
        mListPage.mTab = 0;
        mListPage.mNextState = InteractionListPage::STATE_OPEN;
        mWaitingForLayout = TRUE;
        mRequestedLayout = 2;
        mListFrame = 1;
        mNextPage = PAGE_CONFESSION_OUTFIT;
        break;
    case 6:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 4;
        mGiftPage.SetItemReaction(mContext->mGiftReaction, mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 7:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 5;
        mGiftPage.SetValue(mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 8:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 6;
        mGiftPage.SetValue(mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 9:
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mGiftPage.mReaction = 8;
        mGiftPage.SetValue(mContext->mGiftValue);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        break;
    case 10:
        mTouchPage.mEntry = 13;
        mTouchPage.mState = InteractionTouchPage::STATE_START;
        mNextPage = PAGE_TOUCH;
        break;
    }
}

void InteractionPages::UpdateGiftPage() {
    mProfilePage.Update();
    mCounter.Update();
    mGiftPage.Update();
    if (mGiftPage.mState != InteractionGiftPage::STATE_RESET) {
        return;
    }
    BOOL satisfactionMeterFilled = mGiftPage.mSatisfactionMeterFilled;
    BOOL allDone = FALSE;
    if (satisfactionMeterFilled) {
        mOptionPage.UpdateDone();
        allDone = mOptionPage.IsAllDone();
    }
    if (satisfactionMeterFilled) {
        if (!allDone) {
            mOptionPage.mResetCharacterOnOpen = 0;
            mOptionPage.mNextState = InteractionOptionPage::STATE_OPEN;
            mWaitingForLayout = TRUE;
            mRequestedLayout = 4;
            mNextPage = PAGE_OPTIONS;
            return;
        }
        mGiftPage.mReaction = 7;
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mNextPage = PAGE_GIFT;
        PlayMusic(mCharacter->ChooseMusic());
        gSoundManager.MoveSeqVolume(0, 127, 120);
        gSoundManager.LoadGroup(77);
        return;
    }
    mProfilePage.SetSwitchable(TRUE);
    mTouchPage.mEntry = 2;
    mTouchPage.mState = InteractionTouchPage::STATE_START;
    mNextPage = PAGE_TOUCH;
}

// The present page: when it is done, back to the touch page
void InteractionPages::UpdatePresentPage() {
    mProfilePage.Update();
    mPresentPage.Update();
    if (mPresentPage.mState != InteractionPresentPage::STATE_DONE) {
        return;
    }
    mTouchPage.SetMenuDisabled(FALSE);
    mTouchPage.mEntry = 2;
    mTouchPage.mState = InteractionTouchPage::STATE_START;
    mNextPage = PAGE_TOUCH;
}

// The list of what to give: once chosen, back to the scene's own upper screen; once closed, the gift's reaction
void InteractionPages::UpdateListGivePage() {
    mListPage.Update();
    if (mListPage.mState == InteractionListPage::STATE_CHOSEN) {
        mRequestedLayout = 1;
        mWaitingForLayout = TRUE;
        return;
    }
    if (mListPage.mState != InteractionListPage::STATE_CLOSE) {
        return;
    }
    if (mListPage.mChosen) {
        InteractionGift gift;
        int reaction;
        int value;
        mListPage.GetGift(&gift);
        GetGiftReaction(&gift, &reaction, &value);
        mGiftPage.mReaction = 0;
        mGiftPage.mGift.Set(gift.mKind, gift.mItem.InventoryItem::mId);
        mGiftPage.SetItemReaction(reaction, value);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mNextPage = PAGE_GIFT;
        return;
    }
    mTouchPage.SetMenuDisabled(FALSE);
    mTouchPage.mEntry = 0;
    mTouchPage.mState = InteractionTouchPage::STATE_START;
    mProfilePage.ShowProfile();
    mNextPage = PAGE_TOUCH;
}

void InteractionPages::UpdateListGiveFromShopPage() {
    mListPage.Update();
    if (mListPage.mState == InteractionListPage::STATE_CHOSEN) {
        mRequestedLayout = 1;
        mWaitingForLayout = TRUE;
        return;
    }
    if (mListPage.mState != InteractionListPage::STATE_CLOSE) {
        return;
    }
    mTouchPage.SetMenuDisabled(FALSE);
    mTouchPage.mEntry = 1;
    mTouchPage.mState = InteractionTouchPage::STATE_START;
    mProfilePage.ShowProfile();
    mProfilePage.SetSwitchable(TRUE);
    mNextPage = PAGE_TOUCH;
}

void InteractionPages::UpdateListDressPage() {
    mListPage.Update();
    if (mListPage.mState == InteractionListPage::STATE_CHOSEN) {
        mRequestedLayout = 1;
        mWaitingForLayout = TRUE;
        return;
    }
    if (mListPage.mState != InteractionListPage::STATE_CLOSE) {
        return;
    }
    if (mListPage.mChosen) {
        mTouchPage.mEntry = 1;
        mTouchPage.mState = InteractionTouchPage::STATE_START;
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(TRUE);
        mNextPage = PAGE_TOUCH;
        return;
    }
    mTouchPage.SetMenuDisabled(FALSE);
    mTouchPage.mEntry = 0;
    mTouchPage.mState = InteractionTouchPage::STATE_START;
    mProfilePage.ShowProfile();
    mProfilePage.SetSwitchable(TRUE);
    mNextPage = PAGE_TOUCH;
}

void InteractionPages::UpdateConfessionOutfitPage() {
    mListPage.Update();
    if (mListPage.mState == InteractionListPage::STATE_CHOSEN) {
        mRequestedLayout = 1;
        mWaitingForLayout = TRUE;
        return;
    }
    if (mListPage.mState != InteractionListPage::STATE_CLOSE) {
        return;
    }
    mTouchPage.mEntry = 1;
    mTouchPage.mState = InteractionTouchPage::STATE_START;
    mProfilePage.ShowProfile();
    mProfilePage.SetSwitchable(FALSE);
    mNextPage = PAGE_TOUCH;
}

// The keyboard: once typed, back to the scene's upper screen (or the option page's); once closed, what was typed
// goes to the character: a motto (with a present for it) or a word it is taught
void InteractionPages::UpdateKeyboardPage() {
    mKeyboardPage.Update();
    if (mKeyboardPage.mState == InteractionKeyboardPage::STATE_CLOSING) {
        switch (mKeyboardPage.mPurpose) {
        case InteractionKeyboardPage::PURPOSE_EDIT_MOTTO:
        case InteractionKeyboardPage::PURPOSE_TEACH_MOTTO:
        case 3:
        case InteractionKeyboardPage::PURPOSE_TEACH_HAPPY_MOTTO:
        case InteractionKeyboardPage::PURPOSE_TEACH_ANGRY_MOTTO:
        case InteractionKeyboardPage::PURPOSE_TEACH_SAD_MOTTO:
        case InteractionKeyboardPage::PURPOSE_TEACH_WORRIED_MOTTO:
            mRequestedLayout = 1;
            mWaitingForLayout = TRUE;
            break;
        case InteractionKeyboardPage::PURPOSE_EDIT_MOTTO_FROM_OPTIONS:
            switch (mKeyboardPage.mResult) {
            case 0:
                mRequestedLayout = 1;
                mWaitingForLayout = TRUE;
                break;
            case 1:
                mRequestedLayout = 4;
                mWaitingForLayout = TRUE;
                break;
            }
            break;
        }
    } else if (mKeyboardPage.mState == InteractionKeyboardPage::STATE_DONE) {
    switch (mKeyboardPage.mPurpose) {
    case InteractionKeyboardPage::PURPOSE_EDIT_MOTTO:
        switch (mKeyboardPage.mResult) {
        case 0: {
            wcscpy(mCharacter->mMotto, mKeyboardPage.mText);
            InteractionGift gift;
            gift.Set(4, 0);
            mGiftPage.mReaction = 1;
            mGiftPage.mGift.Set(gift.mKind, gift.mItem.InventoryItem::mId);
            mGiftPage.SetItemReaction(0, 0);
            mGiftPage.mNextState = 1;
            mGiftPage.mStep = 0;
            mGiftPage.mFrames = 0;
            mProfilePage.ShowProfile();
            mProfilePage.SetSwitchable(FALSE);
            mNextPage = PAGE_GIFT;
            break;
        }
        case 1:
            mTouchPage.SetMenuDisabled(FALSE);
            mTouchPage.mEntry = 0;
            mTouchPage.mState = InteractionTouchPage::STATE_START;
            mProfilePage.ShowProfile();
            mProfilePage.SetSwitchable(TRUE);
            mNextPage = PAGE_TOUCH;
            break;
        }
        break;
    case InteractionKeyboardPage::PURPOSE_TEACH_MOTTO:
    case InteractionKeyboardPage::PURPOSE_TEACH_HAPPY_MOTTO:
    case InteractionKeyboardPage::PURPOSE_TEACH_ANGRY_MOTTO:
    case InteractionKeyboardPage::PURPOSE_TEACH_SAD_MOTTO:
    case InteractionKeyboardPage::PURPOSE_TEACH_WORRIED_MOTTO:
        switch (mKeyboardPage.mResult) {
        case 0:
            mCharacter->SetTaughtWord(mKeyboardPage.mText);
            mTalkPage.mTopic = 1;
            mTalkPage.mNextState = InteractionTalkPage::STATE_START;
            mProfilePage.ShowProfile();
            mProfilePage.SetSwitchable(TRUE);
            mNextPage = PAGE_TALK;
            break;
        case 1:
            mCharacter->SetState(0);
            mTouchPage.SetMenuDisabled(FALSE);
            mTouchPage.mEntry = 0;
            mTouchPage.mState = InteractionTouchPage::STATE_START;
            mProfilePage.ShowProfile();
            mProfilePage.SetSwitchable(TRUE);
            mNextPage = PAGE_TOUCH;
            break;
        }
        break;
    case InteractionKeyboardPage::PURPOSE_EDIT_MOTTO_FROM_OPTIONS:
        switch (mKeyboardPage.mResult) {
        case 0: {
            wcscpy(mCharacter->mMotto, mKeyboardPage.mText);
            InteractionGift gift;
            gift.Set(4, 0);
            mGiftPage.mReaction = 2;
            mGiftPage.mGift.Set(gift.mKind, gift.mItem.InventoryItem::mId);
            mGiftPage.SetItemReaction(0, 0);
            mGiftPage.mNextState = 1;
            mGiftPage.mStep = 0;
            mGiftPage.mFrames = 0;
            mProfilePage.ShowProfile();
            mProfilePage.SetSwitchable(FALSE);
            mNextPage = PAGE_GIFT;
            break;
        }
        case 1:
            mOptionPage.mResetCharacterOnOpen = 0;
            mOptionPage.mNextState = InteractionOptionPage::STATE_OPEN;
            mNextPage = PAGE_OPTIONS;
            break;
        }
        break;
    case 3:
        mTouchPage.SetMenuDisabled(FALSE);
        mTouchPage.mEntry = 0;
        mTouchPage.mState = InteractionTouchPage::STATE_START;
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(TRUE);
        mNextPage = PAGE_TOUCH;
        break;
    }
    }
}

// The option page: once chosen, back to the scene's upper screen; once closed, the present chosen (a reaction),
// or the keyboard for a motto
void InteractionPages::UpdateOptionPage() {
    mOptionPage.Update();
    if (mOptionPage.mState == InteractionOptionPage::STATE_CLOSE) {
        switch (mOptionPage.mResult) {
        case 0:
        case 1:
            mRequestedLayout = 1;
            mWaitingForLayout = TRUE;
            break;
        case 2:
            break;
        case 3:
            mRequestedLayout = 3;
            mKeyboardLayout = 1;
            mWaitingForLayout = TRUE;
            break;
        }
    } else if (mOptionPage.mState == InteractionOptionPage::STATE_DONE) {
    switch (mOptionPage.mResult) {
    case 0:
    case 1: {
        InteractionGift gift;
        gift.Set(mOptionPage.mGift.mKind, mOptionPage.mGift.mItem.InventoryItem::mId);
        mGiftPage.mReaction = 2;
        mGiftPage.mGift.Set(gift.mKind, gift.mItem.InventoryItem::mId);
        mGiftPage.SetItemReaction(0, 0);
        mGiftPage.mNextState = 1;
        mGiftPage.mStep = 0;
        mGiftPage.mFrames = 0;
        mProfilePage.ShowProfile();
        mProfilePage.SetSwitchable(FALSE);
        mNextPage = PAGE_GIFT;
        break;
    }
    case 2:
        break;
    case 3:
        mKeyboardPage.mPurpose = InteractionKeyboardPage::PURPOSE_EDIT_MOTTO_FROM_OPTIONS;
        mKeyboardPage.mNextState = InteractionKeyboardPage::STATE_OPEN;
        mNextPage = PAGE_KEYBOARD;
        break;
    }
    }
}

// The pages take touches only while the scene is not changing the upper screen
void InteractionPages::SetActive(BOOL active) {
    if (active == mActive) {
        return;
    }
    mActive = active;
    mTouchPage.mActive = active;
    mTalkPage.mActive = active;
    mGiftPage.mActive = active;
    mPresentPage.mActive = active;
    mListPage.mActive = active;
    mKeyboardPage.mActive = active;
    mOptionPage.mActive = active;
}

void InteractionPages::HideMenu(BOOL hide) {
    if (!hide) {
        return;
    }
    mTouchPage.HideMenu(TRUE);
}

// Whether the gift is the goods the character's trouble asks for: the very item, or one of the kinds it names
BOOL InteractionPages::IsWishedGoods(SavedCharacter *character, InteractionGift *gift) {
    BOOL wished = FALSE;
    if (character->IsInTrouble() &&
        gTroubleInfoTables[character->mTroubleCategory][character->mTroubleId].kind == 1) {
        if (gTroubleInfoTables[character->mTroubleCategory][character->mTroubleId].hasTarget) {
            if (gift->mItem.InventoryItem::mId == character->mTroubleTarget) {
                wished = TRUE;
            }
        } else {
            u32 flags = GetGoodsInfo(gift->mItem.InventoryItem::mId)->mFlags;
            u32 wanted = gTroubleInfoTables[character->mTroubleCategory][character->mTroubleId].flags;
            u32 asked = flags & wanted;
            u32 missing = ~flags & wanted;
            if (asked != 0 && missing == 0) {
                wished = TRUE;
            } else if (asked != 0) {
                wished = TRUE;
            }
        }
    }
    return wished;
}

// The same for clothes, of the kinds the trouble names
BOOL InteractionPages::IsWishedClothes(SavedCharacter *character, InteractionGift *gift) {
    BOOL wished = FALSE;
    InteractionCharacter *visited = mCharacter;
    if (visited->IsInTrouble() && gTroubleInfoTables[visited->mTroubleCategory][visited->mTroubleId].kind == 3) {
        if (gTroubleInfoTables[character->mTroubleCategory][character->mTroubleId].hasTarget) {
            if (gift->mItem.InventoryItem::mId == character->mTroubleTarget) {
                wished = TRUE;
            }
        } else {
            u32 styles = GetClothesInfo(gift->mItem.InventoryItem::mId)->mStyles;
            u32 wanted = gTroubleInfoTables[mCharacter->mTroubleCategory][mCharacter->mTroubleId].flags;
            u32 asked = styles & wanted;
            u32 missing = ~styles & wanted;
            if (asked != 0 && missing == 0) {
                wished = TRUE;
            } else if (asked != 0) {
                wished = TRUE;
            }
        }
    }
    return wished;
}

// How the character reacts to a gift and what it is worth to it: its favourite goods are worth at least what the
// trouble promises when they are the goods it asks for; goods or clothes it asks for are worth that
void InteractionPages::GetGiftReaction(InteractionGift *gift, int *reaction, int *value) {
    switch (gift->mGiftKind) {
    case 0:
        if (mCharacter->mFavoriteItem == gift->mItem.InventoryItem::mId) {
            *reaction = mCharacter->GetGoodsReaction(gift->mItem.InventoryItem::mId);
            int satisfaction = mCharacter->GetGoodsSatisfaction(gift->mItem.InventoryItem::mId);
            int promised = 0;
            if (IsWishedGoods(mCharacter, gift)) {
                promised = GetTrouble(mCharacter)->satisfaction;
            }
            if (satisfaction < promised) {
                satisfaction = promised;
            }
            *value = satisfaction;
        } else if (mCharacter->mDislikedItem == gift->mItem.InventoryItem::mId) {
            *reaction = mCharacter->GetGoodsReaction(gift->mItem.InventoryItem::mId);
            *value = mCharacter->GetGoodsSatisfaction(gift->mItem.InventoryItem::mId);
        } else if (IsWishedGoods(mCharacter, gift)) {
            *reaction = 0;
            *value = GetTrouble(mCharacter)->satisfaction;
        } else {
            *reaction = mCharacter->GetGoodsReaction(gift->mItem.InventoryItem::mId);
            *value = mCharacter->GetGoodsSatisfaction(gift->mItem.InventoryItem::mId);
        }
        break;
    case 1:
        if (IsWishedClothes(mCharacter, gift)) {
            *reaction = 5;
            *value = GetTrouble(mCharacter)->satisfaction;
        } else {
            *reaction = mCharacter->GetClothesReaction(gift->mItem.InventoryItem::mId);
            *value = mCharacter->GetClothesSatisfaction(gift->mItem.InventoryItem::mId);
        }
        break;
    case 3:
    case 4:
    case 5:
    case 6:
    case 16:
        *reaction = 2;
        *value = 0;
        break;
    }
}

// Back from one of the games 0x82 to 0x87 that was played to the end: the character forgets which it was
BOOL InteractionPages::TakeGameResult() {
    InteractionScratch *const scratch = &gSceneScratch;
    BOOL taken = FALSE;
    switch (gSceneManager.mPreviousSceneId) {
    case 0x82:
    case 0x83:
    case 0x84:
    case 0x85:
    case 0x86:
    case 0x87:
        if (scratch->mUnknown01 == 0) {
            taken = TRUE;
            mCharacter->ResetUnknown24E();
        }
        break;
    }
    return taken;
}

// The page shown: the first four together with the touch page's, and the menu
void InteractionPages::Draw() {
    mCounter.Draw();
    switch (mPage) {
    case PAGE_TOUCH:
    case PAGE_TALK:
    case PAGE_GIFT:
    case PAGE_PRESENT:
        mTouchPage.Draw();
        mTalkPage.Draw();
        mGiftPage.Draw();
        mPresentPage.Draw();
        mProfilePage.Draw();
        mMenuBar.Draw();
        break;
    case PAGE_LIST_GIVE:
    case PAGE_LIST_GIVE_FROM_SHOP:
    case PAGE_LIST_DRESS:
    case PAGE_CONFESSION_OUTFIT:
        mListPage.Draw();
        break;
    case PAGE_KEYBOARD:
        mKeyboardPage.Draw();
        break;
    case PAGE_OPTIONS:
        mOptionPage.Draw();
        break;
    }
}

// --- What the stylus does to the character (the pages' +0x2C) --------------------------------------------------------

void InteractionCharacterTouch::Init(InteractionTouch *tracker, InteractionCharacter *character) {
    mTracker = tracker;
    mCharacter = character;
}

static inline ScreenPoint Add(ScreenPoint a, ScreenPoint b) {
    ScreenPoint sum;
    sum.x = a.x + b.x;
    sum.y = a.y + b.y;
    return sum;
}

static inline ScreenPoint Sub(ScreenPoint a, ScreenPoint b) {
    ScreenPoint difference;
    difference.x = a.x - b.x;
    difference.y = a.y - b.y;
    return difference;
}

static inline u32 LengthSq(ScreenPoint a) {
    return a.x * a.x + a.y * a.y;
}

static inline ScreenPoint ToFx(ScreenPoint a) {
    ScreenPoint fx;
    fx.x = a.x << FX32_SHIFT;
    fx.y = a.y << FX32_SHIFT;
    return fx;
}

// Where the stylus is in the room, and which way it strokes and is flicked
void InteractionCharacterTouch::Update() {
    if (mTracker->mPressed) {
        Clear();
        mStroke = 0;
        VecFx32 origin = mCharacter->CharacterModel::mPos;
        mDepths[0].mOrigin.x = origin.x;
        mDepths[0].mOrigin.y = origin.y;
        mDepths[0].mOrigin.z = origin.z;
        ScreenPoint point = mTracker->mPressPoint;
        mPartAtPress = HitTest(&point);
        ProjectTouch(&point, &mDepths[0].mPress, &mDepths[0].mOrigin);
        ProjectTouchBetween(&point, &mDepths[1].mPress, FX32_CONST(3), FX32_CONST(4));
        ProjectTouchBetween(&point, &mDepths[2].mPress, FX32_CONST(2), FX32_CONST(1));
    } else if (mTracker->mHeld) {
        ScreenPoint point = mTracker->mPoint;
        if (LengthSq(Sub(mTracker->mPoint, mTracker->mPressPoint)) > 20 * 20) {
            ScreenPoint move = ToFx(Sub(mTracker->mPoint, mTracker->mPressPoint));
            u16 angle = FX_Atan2Idx(move.y, move.x);
            if (angle >= 0xB000 && angle < 0xD000) {
                mStroke = 1;
            } else if (angle >= 0x3000 && angle < 0x5000) {
                mStroke = 2;
            } else if (angle >= 0x7000 && angle < 0x9000) {
                mStroke = 3;
            } else if (angle >= 0xF000 || angle < 0x1000) {
                mStroke = 4;
            } else if (angle >= 0x9000 && angle < 0xB000) {
                mStroke = 5;
            } else if (angle >= 0xD000 && angle < 0xF000) {
                mStroke = 6;
            } else if (angle >= 0x5000 && angle < 0x7000) {
                mStroke = 7;
            } else if (angle >= 0x1000 && angle < 0x3000) {
                mStroke = 8;
            }
        }
        mPart = HitTest(&point);
        mPartsTouched |= HitTest(&point);
        ProjectTouch(&point, &mDepths[0].mHold, &mDepths[0].mOrigin);
        ProjectTouchBetween(&point, &mDepths[1].mHold, FX32_CONST(3), FX32_CONST(4));
        ProjectTouchBetween(&point, &mDepths[2].mHold, FX32_CONST(2), FX32_CONST(1));
    } else if (mTracker->mReleased) {
        ScreenPoint point = mTracker->mReleasePoint;
        ProjectTouch(&point, &mDepths[0].mRelease, &mDepths[0].mOrigin);
        ProjectTouchBetween(&point, &mDepths[1].mRelease, FX32_CONST(3), FX32_CONST(4));
        ProjectTouchBetween(&point, &mDepths[2].mRelease, FX32_CONST(2), FX32_CONST(1));

        // Where the flick would have taken the stylus in a frame, and so which way and how fast it went
        ScreenPoint flicked = Add(mTracker->mReleasePoint, mTracker->mVelocity);
        VecFx32 flicked0, flicked1;
        ProjectTouch(&flicked, &flicked0, &mDepths[0].mOrigin);
        ProjectTouchBetween(&flicked, &flicked1, FX32_CONST(3), FX32_CONST(4));
        VEC_Subtract(&flicked0, &mDepths[0].mRelease, &mDepths[0].mFlick);
        VEC_Subtract(&flicked1, &mDepths[1].mRelease, &mDepths[1].mFlick);

        // Thrown away from the camera as well, by how high
        VecFx32 away0, away1;
        VEC_Subtract(&mDepths[0].mRelease, &gCamera.mEye, &away0);
        VEC_Subtract(&mDepths[1].mRelease, &gCamera.mEye, &away1);
        VEC_Normalize(&away0, &away0);
        VEC_Normalize(&away1, &away1);
        fx32 speed0 = MATH_CLAMP(mDepths[0].mFlick.y / 2, 0, 500);
        fx32 speed1 = MATH_CLAMP(mDepths[1].mFlick.y / 2, 1200, 1300);
        mDepths[0].mFlick.x += FX_Mul(speed0, away0.x);
        mDepths[0].mFlick.z += FX_Mul(speed0, away0.z);
        mDepths[1].mFlick.x += FX_Mul(speed1, away1.x);
        mDepths[1].mFlick.z += FX_Mul(speed1, away1.z);
    }
}

void InteractionCharacterTouch::Clear() {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 5; j++) {
            VecFx32 zero = {0, 0, 0};
            (&mDepths[i].mOrigin)[j] = zero;
        }
    }
    mPartAtPress = 0;
    mPart = 0;
    mPartsTouched = 0;
}

// What of the character is under a point of the touch screen
int InteractionCharacterTouch::HitTest(const ScreenPoint *point) {
    int parts = 0;
    ModelResources_SetTouchLine(gModelResources, point->x, point->y);
    if (mCharacter->HitTestFace()) {
        parts |= PART_FACE;
    }
    if (mCharacter->HitTestJoint(3)) {
        parts |= PART_HEAD;
    }
    if (mCharacter->IsBalloonTouched()) {
        parts |= PART_BODY;
    }
    if (parts == 0) {
        parts = PART_NONE;
    }
    return parts;
}

// --- Where the stylus is in the room ---------------------------------------------------------------------------

// The point on the line into the room under a point of the touch screen that lies in the vertical plane through
// planePoint facing the camera; without one (the line in the plane), a fixed point
static void ProjectTouch(const ScreenPoint *point, VecFx32 *out, const VecFx32 *planePoint) {
    Camera *const camera = &gCamera;
    VecFx32 line, near, far, normal, side;
    NNS_G3dScrPosToWorldLine(point->x, point->y, &near, &far);
    VEC_Subtract(&far, &near, &line);
    const VecFx32 up = {0, FX32_ONE, 0};
    VecFx32 view, toPlane;
    VEC_Subtract(&camera->mTarget, &camera->mEye, &view);
    VEC_CrossProduct(&up, &view, &side);
    VEC_CrossProduct(&up, &side, &normal);
    VEC_Subtract(planePoint, &near, &toPlane);
    fx32 distance = VEC_DotProduct(&toPlane, &normal);
    fx32 step = VEC_DotProduct(&line, &normal);
    if (step != 0) {
        fx32 t = FX_Div(distance, step);
        out->x = FX_Mul(line.x, t) + near.x;
        out->y = FX_Mul(line.y, t) + near.y;
        out->z = FX_Mul(line.z, t) + near.z;
        return;
    }
    const VecFx32 fallback = {0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF};
    out->x = fallback.x;
    out->y = fallback.y;
    out->z = fallback.z;
}

// The same with the plane through a point between the camera's target and eye, by their weights
static void ProjectTouchBetween(const ScreenPoint *point, VecFx32 *out, fx32 targetWeight, fx32 eyeWeight) {
    Camera *const camera = &gCamera;
    VecFx32 planePoint, target, eye;
    ScaleVec(eyeWeight, &camera->mEye, &eye);
    ScaleVec(targetWeight, &camera->mTarget, &target);
    VEC_Add(&target, &eye, &planePoint);
    int sum = (targetWeight + eyeWeight) >> FX32_SHIFT;
    planePoint.x /= sum;
    planePoint.y /= sum;
    planePoint.z /= sum;
    ProjectTouch(point, out, &planePoint);
}

// A twelfth of the distance from the camera's eye
static fx32 GetCameraDistanceScale(const VecFx32 *pos) {
    VecFx32 offset;
    VEC_Subtract(&gCamera.mEye, pos, &offset);
    return FX_Mul(VEC_Mag(&offset), FX32_CONST(1) / 12);
}

// The camera's rotation, turned about x or y by an angle's sine and cosine: what faces the camera so turned
static void MakeFacingMatrixX(MtxFx33 *mtx, fx32 sin, fx32 cos) {
    MtxFx43 rot;
    const MtxFx43 *invView = NNS_G3dGlbGetInvV();
    MI_Copy36B(invView, mtx);
    MTX_RotX43(&rot, sin, cos);
    MTX_Concat43(&rot, invView, &rot);
    MI_Copy36B(&rot, mtx);
}

static void MakeFacingMatrixY(MtxFx33 *mtx, fx32 sin, fx32 cos) {
    MtxFx43 rot;
    const MtxFx43 *invView = NNS_G3dGlbGetInvV();
    MI_Copy36B(invView, mtx);
    MTX_RotY43(&rot, sin, cos);
    MTX_Concat43(&rot, invView, &rot);
    MI_Copy36B(&rot, mtx);
}

// --- The saved game's flags and counters that the scene changes --------------------------------------------------

// Sets or clears bits of gGameData's flags at 0xCC
static void SetGameFlags(u32 flags, BOOL set) {
    GameData *const game = &gGameData;
    if (set) {
        game->mUnknownCC |= flags;
    } else {
        game->mUnknownCC &= ~flags;
    }
}

static u32 GetGameFlags(u32 flags) {
    return gGameData.mUnknownCC & flags;
}

// The number of troubles solved, at most 9,999
static void AddTroublesSolved(int count) {
    u32 solved = gGameData.mTroublesSolved + count;
    if (solved > 9999) {
        solved = 9999;
    }
    gGameData.mTroublesSolved = solved;
}

// --- The chain of messages in the two windows (scene+0x2C908) -----------------------------------------------------

void InteractionMessageSequence::Init(MessageWindow *window0, MessageWindow *window1) {
    mEntry = 0;
    mState = STATE_IDLE;
    mLastState = STATE_IDLE;
    mWindow = 0;
    mFrames = 0;
    mDelay = 0;
    mWait = 0;
    mPrevious = ENTRY_NONE;
    mNext = ENTRY_NONE;
    mWindows[0] = window0;
    mWindows[1] = window1;
}

void InteractionMessageSequence::SetCharacter(SavedCharacter *character) {
    MiiData_GetName(character, mName);
}

void InteractionMessageSequence::Update() {
    int state = mState;
    mLastState = state;
    switch (state) {
    case STATE_IDLE:
        break;
    case STATE_START:
        mWindow = sMessageEntries[mEntry].mWindow;
        mDelay = sMessageEntries[mEntry].mDelay;
        mWait = sMessageEntries[mEntry].mWait;
        MessageWindow_SetTextMessage(mWindows[mWindow], 0, sMessageEntries[mEntry].mMessage);
        switch (sMessageEntries[mEntry].mArgKind) {
        case 0:
            break;
        case 1:
            MessageWindow_SetTextStringArg(mWindows[mWindow], 0, 0, mName);
            break;
        }
        MessageWindow_SetTextsVAlign(mWindows[mWindow], 1);
        if (mDelay <= 0) {
            if (mPrevious == ENTRY_NONE) {
                MessageWindow_Open(mWindows[mWindow], 18, 1);
            } else {
                MessageWindow_Open(mWindows[mWindow], 26, 1);
            }
            mState = STATE_OPENING;
        } else {
            mFrames = 0;
            mState = STATE_DELAY;
        }
        break;
    case STATE_DELAY:
        if (++mFrames < mDelay) {
            break;
        }
        if (mPrevious == ENTRY_NONE) {
            MessageWindow_Open(mWindows[mWindow], 18, 1);
        } else {
            MessageWindow_Open(mWindows[mWindow], 26, 1);
        }
        mState = STATE_OPENING;
        break;
    case STATE_OPENING:
        if (mWindows[mWindow]->mUnknownAF88) {
            mState = STATE_OPEN;
        }
        break;
    case STATE_OPEN:
        if (mWindows[mWindow]->mResult == -1) {
            break;
        }
        mNext = sMessageEntries[mEntry].mNext;
        if (mNext == ENTRY_NONE) {
            MessageWindow_Close(mWindows[mWindow], 20);
        } else {
            MessageWindow_Close(mWindows[mWindow], 28);
        }
        mState = STATE_CLOSING;
        break;
    case STATE_CLOSING:
        if (!mWindows[mWindow]->mTransitionDone) {
            break;
        }
        if (mWait <= 0) {
            mState = STATE_NEXT;
            break;
        }
        mFrames = 0;
        mState = STATE_WAIT;
        break;
    case STATE_WAIT:
        if (++mFrames >= mWait) {
            mState = STATE_NEXT;
        }
        break;
    case STATE_NEXT:
        if (mNext == ENTRY_NONE) {
            mPrevious = ENTRY_NONE;
            ScreenControl_SetBlendAlpha(&gScreenControl, 4, 17, 8, 8);
            mState = STATE_DONE;
            break;
        }
        mPrevious = mEntry;
        mEntry = mNext;
        mState = STATE_START;
        break;
    case STATE_DONE:
        mDelay = 0;
        mWait = 0;
        mState = STATE_IDLE;
        break;
    }
}

// --- The page the scene starts on (the pages' +0xFC) --------------------------------------------------------------

void InteractionTouchPage::Init(InteractionContext *context, InteractionCharacterTouch *touch, InteractionMenuBar *menu) {
    mContext = context;
    mCharacter = context->mCharacter;
    mTracker = mContext->mTouch;
    mTouch = touch;
    mState = 0;
    mLastState = 0;
    mStep = 0;
    mEntry = 0;
    mMenuHidden = mTouching = FALSE;
    mActive = TRUE;
    mHasSceneGift = 0;
    mRubSoundX = FALSE;
    mRubSoundY = FALSE;
    mMenu = menu;
    RefreshMenu();
}

// The state the controller gave, then one frame of it
void InteractionTouchPage::Update() {
    mTouch->Update();
    int state = mState;
    mLastState = state;
    switch (state) {
    case STATE_START:
        UpdateStart();
        break;
    case STATE_IDLE:
        UpdateIdle();
        break;
    case STATE_DRAGGED:
        UpdateDragged();
        break;
    case STATE_PRESSED_DOWN:
        UpdatePressedDown();
        break;
    case STATE_RUBBED:
        UpdateRubbed();
        break;
    case STATE_WAIT_IDLE:
        UpdateWaitIdle();
        break;
    case STATE_IDLE_RIGHT_MENU:
        UpdateIdleRightMenu();
        break;
    case STATE_PROPOSE:
        UpdatePropose();
        break;
    case STATE_WAIT_FOR_GIFT_POSE:
        UpdateWaitForGiftPose();
        break;
    case STATE_RECEIVE_GIFT:
        UpdateReceiveGift();
        break;
    case STATE_RESUME_RESIDENT_MUSIC:
        UpdateResumeResidentMusic();
        break;
    case STATE_NEW_MENU_BUTTON:
        UpdateNewMenuButton();
        break;
    case STATE_TROUBLE_RECOVERY:
        UpdateTroubleRecovery();
        break;
    case STATE_CHECK_FACILITY_UNLOCK:
        UpdateFacilityUnlock();
        break;
    case STATE_WAIT_MESSAGES:
        UpdateWaitMessages();
        break;
    case STATE_MESSAGES_0:
        UpdateMessages0();
        break;
    case STATE_MESSAGES_4:
        UpdateMessages4();
        break;
    case STATE_DONE:
        break;
    }
    mFrames++;
}

// The page forwards calling and availability to the menu it was given by Init.
void InteractionTouchPage::StartCall() {
    mMenu->StartCall();
}

void InteractionTouchPage::SetMenuDisabled(BOOL disabled) {
    mMenu->SetDisabled(disabled);
}

// Only a request to hide changes the page; showing it again is handled by its state updates.
void InteractionTouchPage::HideMenu(BOOL hide) {
    if (!hide) {
        return;
    }
    mMenuHidden = TRUE;
    mMenu->SetVisible(FALSE);
}

void InteractionTouchPage::RefreshMenu() {
    mMenu->Refresh();
    for (int i = 0; i < 5; i++) {
        mContext->mMenuAvailable[i] = mMenu->mAvailable[i];
    }
}

void InteractionTouchPage::UpdateMenu() {
    mMenu->UpdateAvailable();
}

// How the page starts, by the controller's entry: the menu, the character's state and the page's first state
void InteractionTouchPage::UpdateStart() {
    mTouching = FALSE;
    mCharacter->mBalloon.mUnknown08 = FALSE;
    switch (mEntry) {
    case 0:
        SetState(STATE_IDLE);
        break;
    case 1:
        mMenu->SetDisabled(TRUE);
        SetState(STATE_WAIT_IDLE);
        break;
    case 2:
        UpdateMenu();
        SetState(STATE_NEW_MENU_BUTTON);
        break;
    case 3:
        mCharacter->SetState(26);
        SetState(STATE_IDLE);
        break;
    case 4:
        mCharacter->SetState(0);
        SetState(STATE_IDLE);
        break;
    case 5:
        mMenu->SetLeftDisabled(TRUE);
        SetState(STATE_IDLE_RIGHT_MENU);
        break;
    case 7:
        mMenu->SetLeftDisabled(TRUE);
        SetState(STATE_IDLE_RIGHT_MENU);
        break;
    case 6:
        mMenu->SetDisabled(TRUE);
        mCharacter->SetState(18);
        SetState(STATE_WAIT_FOR_GIFT_POSE);
        PlaceGift();
        break;
    case 8:
        mMenu->SetDisabled(TRUE);
        mCharacter->SetState(20);
        SetState(STATE_RESUME_RESIDENT_MUSIC);
        break;
    case 9: {
        // The room's interior counts as the character's own
        mCharacter->SetState(0);
        int interior = mCharacter->mInterior;
        mCharacter->mOwnedInteriors[interior >> 5] |= 1 << (interior & 31);
        UpdateMenu();
        SetState(STATE_NEW_MENU_BUTTON);
        break;
    }
    case 10:
        mMenu->SetDisabled(TRUE);
        mCharacter->SetState(0xA1);
        SetState(STATE_WAIT_IDLE);
        break;
    case 11:
        mMenu->SetDisabled(TRUE);
        mCharacter->SetState(0x6E);
        SetState(STATE_WAIT_IDLE);
        break;
    case 12:
        mCharacter->SetState(InteractionCharacter::STATE_TUTORIAL_INTRODUCTION);
        mCharacter->mUnknown054Bit20 = (u8)(mCharacter->mUnknown054Bit20 + 1);
        mStep = 0;
        SetState(STATE_MESSAGES_0);
        break;
    case 13:
        mStep = 0;
        SetState(STATE_MESSAGES_4);
        break;
    }
}

// The menu and the stylus: a button of the menu, or the stylus down, held and up on the character
void InteractionTouchPage::UpdateIdle() {
    mMenu->SetEnabled(mActive);
    if (mMenu->mTouchedButton != -1) {
        UpdateMenuChoice();
    } else if (mContext->mTouch->mPressed) {
        mTouching = TRUE;
        UpdatePress();
    } else if (mContext->mTouch->mHeld && mTouching) {
        UpdateHold();
    }
    if (mContext->mTouch->mReleased && mTouching) {
        UpdateRelease();
        mTouching = FALSE;
    }
    Unused02151ab0();
}

// A button of the menu: the list to give (5), the clothes (6), the motto (7) for the controller, or another scene
void InteractionTouchPage::UpdateMenuChoice() {
    if (mMenu->mPressedButton == 0) {
        mMenu->SetEnabled(FALSE);
        mResult = 5;
        SetState(STATE_DONE);
    } else if (mMenu->mPressedButton == 1) {
        gSceneMemory.mCharacters[(u8)mCharacter->mIndex] = 0;
        gSceneManager.RequestScene(0x5B);
    } else if (mMenu->mPressedButton == 2) {
        mMenu->SetEnabled(FALSE);
        mResult = 6;
        SetState(STATE_DONE);
    } else if (mMenu->mPressedButton == 3) {
        mMenu->SetEnabled(FALSE);
        mResult = 7;
        SetState(STATE_DONE);
    } else if (mMenu->mPressedButton == 4) {
        int interior = mCharacter->mInterior;
        mCharacter->mOwnedInteriors[interior >> 5] |= 1 << (interior & 31);
        MI_CpuFill8(&gSceneScratch, 0, 100);
        InteractionScratch *scratch = &gSceneScratch;
        scratch->mUnknown00 = 1;
        for (int i = 0; i < 5; i++) {
            scratch->mMenuAvailable[i] = mContext->mMenuAvailable[i];
        }
        gSceneMemory.mCharacters[0] = mCharacter->mIndex;
        gSceneManager.RequestScene(0x38);
    } else if (mMenu->mPressedButton == 5) {
        gSceneMemory.mCharacters[0] = mCharacter->mIndex;
        MI_CpuFill8(&gSceneScratch, 0, 100);
        u8 *scratch = reinterpret_cast<u8 *>(&gSceneScratch);
        scratch[0] = 1;
        scratch[1] = mCharacter->mIndex;
        gSceneManager.RequestScene(0x1A);
    } else if (mMenu->mPressedButton == 6) {
        if (mCharacter->IsLongActPaired() && mCharacter->mUnknown3094) {
            mCharacter->ClearLongActOfPairFrom(mContext->mClock->mSeconds);
        }
        gSceneManager.RequestScene(0x11);
    }
}

// The stylus comes down: on the balloon over the head (the character talks, or tells what it has to tell), on the
// face or the head (the sprite under the stylus), or beside the character (it turns its head there)
void InteractionTouchPage::UpdatePress() {
    if (mActive && (mTouch->mPartAtPress & InteractionCharacterTouch::PART_BODY) && mCharacter->mBalloon.mState == 1) {
        mCharacter->ShowBalloon(3);
        mCharacter->mBalloon.mUnknown08 = TRUE;
        gSceneMemory.mCharacters[0] = mCharacter->mIndex;
        BOOL inTrouble = mCharacter->IsInTrouble();
        BOOL hasNews = mCharacter->HasSomethingToTell();
        if (inTrouble) {
            gSoundManager.StartSeqArc(1, 26, 10);
            int category = mCharacter->mTroubleCategory;
            if (category == 0 || category == 1 || category == 2 || category == 8 ||
                (gTroubleInfoTables[category][mCharacter->mTroubleId].kind == 11 && mCharacter->mTroubleId != 1 &&
                 mCharacter->mTroubleId != 4)) {
                StartCall();
            }
            mCharacter->ChooseAfterTouch();
            if (mCharacter->mSkipTroubleChoices) {
                mMenu->SetEnabled(FALSE);
                mResult = 1;
                SetState(STATE_DONE);
            } else {
                mMenu->SetEnabled(FALSE);
                mResult = 0;
                SetState(STATE_DONE);
            }
        } else if (hasNews) {
            gSoundManager.StartSeqArc(1, 26, 9);
            mCharacter->SetState(28);
            mCharacter->mBalloon.mUnknown08 = FALSE;
        }
    } else if (mTouch->mPartAtPress & InteractionCharacterTouch::PART_FACE) {
        mContext->mSprite->mVisible = TRUE;
        Sprite_SetSequence(mContext->mSprite, 26, TRUE);
        ScreenPoint point = mContext->mTouch->mPressPoint;
        mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
    } else if (mTouch->mPartAtPress & InteractionCharacterTouch::PART_HEAD) {
        mContext->mSprite->mVisible = TRUE;
        Sprite_SetSequence(mContext->mSprite, 26, TRUE);
        ScreenPoint point = mContext->mTouch->mPressPoint;
        mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
    } else if (mTouch->mPartAtPress & InteractionCharacterTouch::PART_NONE) {
        if (mCharacter->mState == 0) {
            VecFx32 target;
            SetVecFields(&target, mTouch->mDepths[2].mPress);
            mCharacter->TurnHeadTo(&target, 0x2000, 0x3F00);
            mCharacter->SetState(10);
        } else if (mCharacter->mState == 6) {
            VecFx32 target;
            SetVecFields(&target, mTouch->mDepths[2].mPress);
            mCharacter->TurnHeadTo(&target, 0x2000, 0x3F00);
            mCharacter->SetState(13);
        }
    }
}

// The stylus held on the character: a stroke on the face (down: the character is patted and the camera turns to
// it; up: it is tickled), a long rub on the face, the scene's sprite following the stylus on the face or the head;
// beside the character, its head following the stylus
void InteractionTouchPage::UpdateHold() {
    BOOL handled = FALSE;
    if (mTouch->mPart & InteractionCharacterTouch::PART_FACE) {
        switch (mTouch->mStroke) {
        case 1: {
            VecFx32 pos = mCharacter->CharacterModel::mPos;
            if ((mTouch->mPartAtPress & InteractionCharacterTouch::PART_FACE) && pos.x > -0x3800 && pos.x < 0x3800 &&
                pos.z > -0x3800 && pos.z < 0x3800) {
                gSoundManager.StartSeqArc(1, 35, 2);
                mCharacter->SetState(1);
                mCharacter->FaceCamera();
                mCharacter->AddUnknown1C4Once0();
                mContext->mCamera->SetState(0);
                Sprite_SetSequence(mContext->mSprite, 27, TRUE);
                SetState(STATE_DRAGGED);
                handled = TRUE;
            }
            break;
        }
        case 2:
            if (mTouch->mPartAtPress & InteractionCharacterTouch::PART_FACE) {
                gSoundManager.StartSeqArc(1, 35, 5);
                mCharacter->SetState(3);
                mCharacter->AddUnknown1C4Once0();
                SetState(STATE_PRESSED_DOWN);
                handled = TRUE;
            }
            break;
        }
        if ((mTouch->mPartAtPress & InteractionCharacterTouch::PART_FACE) && !handled && mTracker->mDistance > 80) {
            if (mCharacter->mState == 0) {
                mCharacter->SetState(7);
                SetState(STATE_RUBBED);
                handled = TRUE;
            } else if (mCharacter->mState == 6) {
                mCharacter->SetState(8);
                SetState(STATE_RUBBED);
                handled = TRUE;
            }
        }
        mContext->mSprite->mVisible = TRUE;
        ScreenPoint point = mContext->mTouch->mPoint;
        mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
    } else if (mTouch->mPart & InteractionCharacterTouch::PART_HEAD) {
        mContext->mSprite->mVisible = TRUE;
        ScreenPoint point = mContext->mTouch->mPoint;
        mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
    } else if (mTouch->mPart & InteractionCharacterTouch::PART_BODY) {
        Sprite_SetSequence(mContext->mSprite, 26, TRUE);
        mContext->mSprite->mVisible = FALSE;
    } else if (mTouch->mPart & InteractionCharacterTouch::PART_NONE) {
        Sprite_SetSequence(mContext->mSprite, 26, TRUE);
        mContext->mSprite->mVisible = FALSE;
    }
    if (handled) {
        return;
    }
    if ((u32)(mCharacter->mState - 10) <= 12 - 10) {
        VecFx32 target;
        SetVecFields(&target, mTouch->mDepths[2].mHold);
        mCharacter->TurnHeadTo(&target, 0x2000, 0x3F00);
        if (mTracker->mHeldFrames < 10) {
            mCharacter->SetState(11);
        } else {
            mCharacter->SetState(12);
        }
    } else if ((u32)(mCharacter->mState - 13) <= 15 - 13) {
        VecFx32 target;
        SetVecFields(&target, mTouch->mDepths[2].mHold);
        mCharacter->TurnHeadTo(&target, 0x2000, 0x3F00);
        if (mTracker->mHeldFrames < 10) {
            mCharacter->SetState(14);
        } else {
            mCharacter->SetState(15);
        }
    }
}

// The stylus goes up: a flick across the face (or head) from beside the character in one of four ways makes it
// react (its states 4, 5, 22, 23); a tap without moving on the head or the face plays a game, by whether it faces
// the camera and its mood; otherwise its head stops following the stylus
void InteractionTouchPage::UpdateRelease() {
    BOOL handled = FALSE;
    if (((mTouch->mPartsTouched & InteractionCharacterTouch::PART_NONE) &&
         (mTouch->mPartsTouched & InteractionCharacterTouch::PART_FACE)) ||
        ((mTouch->mPartsTouched & InteractionCharacterTouch::PART_NONE) &&
         (mTouch->mPartsTouched & InteractionCharacterTouch::PART_HEAD))) {
        ScreenPoint velocity = mTracker->mVelocity;
        switch (mTouch->mStroke) {
        case 1:
            if (mCharacter->mState != 4 && velocity.y < -5) {
                mCharacter->SetState(4);
                mCharacter->AddUnknown1C4Once0();
                handled = TRUE;
            }
            break;
        case 2:
            if (velocity.y > 5 && mCharacter->mState != 6 && mCharacter->mState != 13 && mCharacter->mState != 14 &&
                mCharacter->mState != 15) {
                mCharacter->SetState(5);
                mCharacter->AddUnknown1C4Once0();
                handled = TRUE;
            }
            break;
        case 3:
            if (velocity.x < -5) {
                mCharacter->SetState(22);
                mCharacter->AddUnknown1C4Once0();
                handled = TRUE;
            }
            break;
        case 4:
            if (velocity.x > 5) {
                mCharacter->SetState(23);
                mCharacter->AddUnknown1C4Once0();
                handled = TRUE;
            }
            break;
        }
    } else if (mTouch->mPart & InteractionCharacterTouch::PART_HEAD) {
        ScreenPoint velocity = mTracker->mVelocity;
        if (MATH_ABS(velocity.x) + MATH_ABS(velocity.y) < 2 && !mMenuHidden) {
            mCharacter->UpdateCameraAngle();
            if (mCharacter->IsFacingCameraLoosely()) {
                if (IsCharacterNotIn2Or24Or25()) {
                    OpenStomachView();
                    handled = TRUE;
                }
            } else if (IsCharacterMood0Or1() && IsCharacterNotIn2Or24Or25()) {
                PlayGame87();
                handled = TRUE;
            }
        }
    } else if (mTouch->mPart & InteractionCharacterTouch::PART_FACE) {
        ScreenPoint velocity = mTracker->mVelocity;
        if (MATH_ABS(velocity.x) + MATH_ABS(velocity.y) < 1 && !mMenuHidden) {
            mCharacter->UpdateCameraAngle();
            if (mCharacter->IsFacingCameraLoosely()) {
                if (IsCharacterMood0Or1() && IsCharacterNotIn2Or24Or25()) {
                    PlayGame();
                    handled = TRUE;
                }
            } else if (IsCharacterMood0Or1() && IsCharacterNotIn2Or24Or25()) {
                PlayGame87();
                handled = TRUE;
            }
        }
    }
    if (!handled) {
        if (mCharacter->mState == 11) {
            mCharacter->SetState(10);
        } else if (mCharacter->mState == 12) {
            mCharacter->SetState(0);
        } else if (mCharacter->mState == 14) {
            mCharacter->SetState(13);
        } else if (mCharacter->mState == 15) {
            mCharacter->SetState(6);
        }
    }
    mContext->mSprite->mVisible = FALSE;
}

// Does nothing (the idle state calls it last)
void InteractionTouchPage::Unused02151ab0() {}

// The character dragged by the stylus: it hangs from the point under the stylus by its neck. Pulled out of the
// room (beyond 3.7 across) it is dropped where it is; pushed down into the floor it lands on its feet (its state 3,
// the page's state 4); let go, it is thrown with the stylus's flick
void InteractionTouchPage::UpdateDragged() {
    VecFx32 fling;
    VecFx32 pos;
    BOOL letGo = FALSE;
    if (mTracker->mHeld) {
        pos = mCharacter->GetJointPosition(CharacterModel::JOINT_NECK);
        VEC_Subtract(&pos, &mCharacter->CharacterModel::mPos, &pos);
        VEC_Subtract(&mTouch->mDepths[0].mHold, &pos, &pos);
        pos.y -= 0x800;
        if (pos.x < -0x3B33 || pos.x > 0x3B33 || pos.z < -0x3B33 || pos.z > 0x3B33) {
            VecFx32 zero = {0, 0, 0};
            fling = zero;
            letGo = TRUE;
        } else if (pos.y < -0x1EB) {
            Sprite_Init(mContext->mSprite, 0, 26, 128, 96, TRUE);
            ScreenPoint point = mContext->mTouch->mPoint;
            mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
            gSoundManager.StartSeqArc(1, 35, 5);
            pos.y = pos.y < 0 ? 0 : pos.y;
            mCharacter->SetPos(pos);
            mCharacter->SetState(3);
            SetState(STATE_PRESSED_DOWN);
        } else {
            pos.y = pos.y < 0 ? 0 : pos.y;
            mCharacter->SetPos(pos);
            {
                VecFx32 zero = {0, 0, 0};
                SetVecFields(&mCharacter->mMotion.mVelocity, zero);
            }
            ScreenPoint point = mContext->mTouch->mPoint;
            mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        }
    } else if (mTracker->mReleased) {
        SetVecFields(&fling, mTouch->mDepths[0].mFlick);
        letGo = TRUE;
    }
    if (letGo) {
        mTouching = FALSE;
        mCharacter->SetState(2);
        mContext->mCamera->SetState(1);
        mContext->mSprite->mVisible = FALSE;
        SetVecFields(&mCharacter->mMotion.mVelocity, fling);
        if (fling.y > 204) {
            gSoundManager.StartSeqArc(1, 35, 3);
        }
        SetState(STATE_IDLE);
    }
}

// The character pressed down under the stylus: moved off it onto the body or beside it, the character stands up
// again (the stylus let go likewise); pulled up by more than 0.1 above where it would hang, it is dragged again
void InteractionTouchPage::UpdatePressedDown() {
    if (mTracker->mHeld && mTouching) {
        ScreenPoint point = mContext->mTouch->mPoint;
        mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        VecFx32 pos;
        pos = mCharacter->GetJointPosition(CharacterModel::JOINT_NECK);
        VEC_Subtract(&pos, &mCharacter->CharacterModel::mPos, &pos);
        VEC_Subtract(&mTouch->mDepths[0].mHold, &pos, &pos);
        pos.y -= 0x800;
        if ((mTouch->mPart & InteractionCharacterTouch::PART_BODY) || (mTouch->mPart & InteractionCharacterTouch::PART_NONE)) {
            mTouching = FALSE;
            mContext->mSprite->mVisible = FALSE;
            mCharacter->SetState(0);
            mContext->mCamera->SetState(1);
            SetState(STATE_IDLE);
        } else if (pos.y > 0x199) {
            gSoundManager.StartSeqArc(1, 35, 2);
            mCharacter->SetState(1);
            mCharacter->FaceCamera();
            mContext->mCamera->SetState(0);
            Sprite_SetSequence(mContext->mSprite, 27, TRUE);
            SetState(STATE_DRAGGED);
        }
    } else if (mTracker->mReleased) {
        mTouching = FALSE;
        mContext->mSprite->mVisible = FALSE;
        mCharacter->SetState(0);
        mContext->mCamera->SetState(1);
        SetState(STATE_IDLE);
    }
}

// The face rubbed: the head wobbles with each move of the stylus, with a sound for a fast move across or up and
// down; moved onto the body or beside the character, or let go, the rub ends (in the character's state 9, the menu
// shown, it may end in a date to pat it again: the talk page with result 2)
void InteractionTouchPage::UpdateRubbed() {
    BOOL done = FALSE;
    if (mTracker->mHeld && mTouching) {
        ScreenPoint point = mContext->mTouch->mPoint;
        mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        if ((mTouch->mPart & InteractionCharacterTouch::PART_BODY) || (mTouch->mPart & InteractionCharacterTouch::PART_NONE)) {
            done = TRUE;
        } else {
            int dx = gTouchInput.mPoint.x - gTouchInput.mLastPoint.x;
            int dy = gTouchInput.mPoint.y - gTouchInput.mLastPoint.y;
            if ((dx < -1 || dx > 1)) {
                mCharacter->mHeadRollNow = -dx * 100;
            }
            if ((dy < -1 || dy > 1)) {
                mCharacter->mHeadPitchNow = dy * 100 + 0x800;
            }
            if ((dx < -3 || dx > 3) && !mRubSoundX) {
                mRubSoundX = TRUE;
                gSoundManager.StartSeqArc(1, 35, 6);
            } else if (dx >= -2 && dx <= 2) {
                mRubSoundX = FALSE;
            }
            // (dx == 0 gives one compare; the original tests the two sides)
            if ((dy < -4 || dy > 4) && dx <= 0 && dx >= 0 && !mRubSoundY) {
                mRubSoundY = TRUE;
                gSoundManager.StartSeqArc(1, 35, 6);
            } else if (dy >= -3 && dy <= 3) {
                mRubSoundY = FALSE;
            }
        }
    } else if (mTracker->mReleased) {
        done = TRUE;
    }
    if (done) {
        mTouching = FALSE;
        mContext->mSprite->mVisible = FALSE;
        mContext->mCamera->SetState(1);
        mRubSoundX = FALSE;
        mRubSoundY = FALSE;
        if (mCharacter->mState == 9 && !mMenuHidden) {
            mCharacter->AddUnknown1C4Once1();
            if (mCharacter->UpdatePatDate()) {
                mContext->mGiftValue = 10;
                mContext->mGiftReaction = 12;
                mMenu->SetEnabled(FALSE);
                mResult = 2;
                SetState(STATE_DONE);
            } else {
                mCharacter->SetState(53);
                SetState(STATE_IDLE);
            }
        } else {
            mCharacter->SetState(0);
            SetState(STATE_IDLE);
        }
    }
}

// The idle state with the menu's left part disabled: its right buttons (another scene, the apartment), the balloon
// (state 8), the scene's sprite over the face or head; let go over the face of a character in long act 18, it goes
// to scene 0x8E
void InteractionTouchPage::UpdateIdleRightMenu() {
    mMenu->SetEnabled(mActive);
    if (mMenu->mPressedButton == 6) {
        gSceneManager.RequestScene(0x11);
    } else if (mMenu->mPressedButton == 5) {
        gSceneMemory.mCharacters[0] = mCharacter->mIndex;
        MI_CpuFill8(&gSceneScratch, 0, 100);
        u8 *scratch = reinterpret_cast<u8 *>(&gSceneScratch);
        scratch[0] = 1;
        scratch[1] = mCharacter->mIndex;
        gSceneManager.RequestScene(0x1A);
    } else if (mContext->mTouch->mPressed) {
        if (mActive && (mTouch->mPartAtPress & InteractionCharacterTouch::PART_BODY) &&
            mCharacter->mBalloon.mState == 1) {
            mCharacter->ShowBalloon(3);
            mMenu->SetRightDisabled(TRUE);
            gSoundManager.StartSeqArc(1, 26, 11);
            SetState(STATE_PROPOSE);
        } else if (mTouch->mPartAtPress & InteractionCharacterTouch::PART_FACE) {
            mContext->mSprite->mVisible = TRUE;
            Sprite_SetSequence(mContext->mSprite, 26, TRUE);
            ScreenPoint point = mContext->mTouch->mPressPoint;
            mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        } else if (mTouch->mPart & InteractionCharacterTouch::PART_HEAD) { // Where it is, not where it came down
            mContext->mSprite->mVisible = TRUE;
            Sprite_SetSequence(mContext->mSprite, 26, TRUE);
            ScreenPoint point = mContext->mTouch->mPressPoint;
            mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        }
    } else if (mContext->mTouch->mHeld) {
        if (mTouch->mPart & InteractionCharacterTouch::PART_FACE) {
            mContext->mSprite->mVisible = TRUE;
            ScreenPoint point = mContext->mTouch->mPoint;
            mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        } else if (mTouch->mPart & InteractionCharacterTouch::PART_HEAD) {
            mContext->mSprite->mVisible = TRUE;
            ScreenPoint point = mContext->mTouch->mPoint;
            mContext->mSprite->SetPositionFromVec(point.x << FX32_SHIFT, point.y << FX32_SHIFT);
        } else if (mTouch->mPart & InteractionCharacterTouch::PART_BODY) {
            Sprite_SetSequence(mContext->mSprite, 26, TRUE);
            mContext->mSprite->mVisible = FALSE;
        } else if (mTouch->mPart & InteractionCharacterTouch::PART_NONE) {
            Sprite_SetSequence(mContext->mSprite, 26, TRUE);
            mContext->mSprite->mVisible = FALSE;
        }
    } else if (mContext->mTouch->mReleased) {
        if ((mTouch->mPart & InteractionCharacterTouch::PART_FACE) && mCharacter->mLongActState == 18) {
            MI_CpuFill8(&gSceneScratch, 0, 100);
            GetSceneMemory().mNextMode = 0;
            gSceneMemory.mCharacters[0] = mCharacter->mIndex;
            gSceneManager.RequestScene(0x8E);
        }
        mContext->mSprite->mVisible = FALSE;
    }
}

// After 45 frames: the scene of an activity the character proposes, with it alone
void InteractionTouchPage::UpdatePropose() {
    mWaitFrames = 45;
    if (mFrames < mWaitFrames) {
        return;
    }
    for (u8 i = 0; i < 12; i++) {
        gSceneMemory.mCharacters[i] = 0xFF;
    }
    gSceneMemory.mCharacters[0] = mCharacter->mIndex;
    int activity = mCharacter->ChooseActivity();
    MarkActivityProposed(activity);
    gSceneManager.RequestScene(sActivities[activity].mScene);
}

void InteractionTouchPage::UpdateWaitIdle() {
    if (mCharacter->mState != 0) {
        return;
    }
    mMenu->SetDisabled(FALSE);
    SetState(STATE_IDLE);
}

void InteractionTouchPage::UpdateWaitForGiftPose() {
    if (mCharacter->mState != 17) {
        return;
    }
    mCharacter->ClearUnknown246();
    if (mHasSceneGift) {
        SetState(STATE_RECEIVE_GIFT);
        return;
    }
    mMenu->SetRightDisabled(FALSE);
    SetState(STATE_IDLE_RIGHT_MENU);
}

#pragma push
#pragma opt_common_subs off
void InteractionTouchPage::UpdateReceiveGift() {
    switch (mStep) {
    case 0:
        if (mFrames < 40) {
            return;
        }
        gSoundManager.StartSeqArc(1, 10, 6);
        mFrames = 0;
        mStep++;
        return;
    case 1: {
        mContext->mItemModels->mPosition.y += 0xCC;
        if (mFrames < 32) {
            return;
        }
        mFrames = 0;
        mStep++;
        wchar_t name[21];
        u32 message = 448;
        MI_CpuClear16(name, sizeof(name));
        if (mGift.mKind == 0) {
            wcscpy(name, mContext->mItemMessages->GetText(mGift.mItem.InventoryItem::mId));
            u16 id = mGift.mItem.InventoryItem::mId;
            if (gGoodsTable[id].mKind == 4) {
                message = 449;
            }
            mContext->mInventory->mItems[id].Add(1);
        } else {
            wcscpy(name, mContext->mCostumeMessages->GetText(mGift.mItem.InventoryItem::mId));
            mContext->mClothesList->mItems[mGift.mItem.InventoryItem::mId].Add(1);
        }
        mContext->mSpeechWindow->SetStringArg(name, 0);
        mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
        mContext->mSpeechWindow->mText[0].mHAlign = 1;
        mContext->mSpeechWindow->Show(message, 2, 120);
        gSoundManager.StartSeqArc(1, 10, 7);
        return;
    }
    case 2:
        if (!gTouchInput.mTouched) {
            return;
        }
        mFrames = 0;
        mStep++;
        gSoundManager.StartSeqArc(1, 26, 12);
        return;
    case 3:
        mContext->mItemModels->mVisible = FALSE;
        if (mFrames < 31) {
            return;
        }
        mContext->mItemModels->Hide();
        mContext->mItemModels = NULL;
        mFrames = 0;
        mStep++;
        return;
    case 4:
        if (mFrames < 45) {
            return;
        }
        mContext->mSpeechWindow->Hide();
        if (mGift.mKind != 0 || gGoodsTable[mGift.mItem.InventoryItem::mId].mKind != 4 || GetGameFlags(0x400)) {
            mStep = 5;
            mFrames = 0;
        } else {
            SetGameFlags(0x400, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_RECEIVE_GIFT;
            mState = STATE_WAIT_MESSAGES;
            mContext->mMessageSequence->mEntry = 20;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
            mStep++;
        }
        return;
    case 5:
        if (mFrames < 30) {
            return;
        }
        mContext->mIslandProgress->Count();
        if (mContext->mIslandProgress->GetNewFacility(0) != -1) {
            gSoundManager.StartSeqArc(1, 1, 13);
            gSceneManager.RequestScene(0x5F);
            return;
        }
        mMenu->SetRightDisabled(FALSE);
        SetState(STATE_IDLE_RIGHT_MENU);
        break;
    }
}
#pragma pop

void InteractionTouchPage::UpdateResumeResidentMusic() {
    if (mCharacter->mState != 21) {
        return;
    }
    mCharacter->ClearLongActFrom(mContext->mClock->mSeconds);
    mCharacter->ClearUnknown246();
    mCharacter->SetState(26);
    PlayMusic(mCharacter->ChooseMusic());
    gSoundManager.MoveSeqVolume(0, 127, 120);
    gSoundManager.LoadGroup(77);
    SetState(STATE_TROUBLE_RECOVERY);
}

void InteractionTouchPage::UpdateNewMenuButton() {
    switch (mStep) {
    case 0: {
        int button = -1;
        if (mMenu->mAvailable[1] && !mContext->mMenuAvailable[1]) {
            button = 1;
        } else if (mMenu->mAvailable[3] && !mContext->mMenuAvailable[3]) {
            button = 3;
        } else if (mMenu->mAvailable[4] && !mContext->mMenuAvailable[4]) {
            button = 4;
        } else if (mMenu->mAvailable[2] && !mContext->mMenuAvailable[2]) {
            button = 2;
        }
        if (button != -1) {
            mContext->mMenuAvailable[button] = TRUE;
            mNewMenuButton = button;
            SetMenuDisabled(FALSE);
            mFrames = 0;
            mStep++;
        } else {
            SetState(STATE_TROUBLE_RECOVERY);
        }
        return;
    }
    case 1:
        mWaitFrames = 45;
        if (mFrames < mWaitFrames) {
            return;
        }
        mStep++;
        return;
    case 2: {
        mMenu->Choose(mNewMenuButton);
        BOOL explain = FALSE;
        u32 flag = 0;
        int entry = 0;
        switch (mNewMenuButton) {
        case 1:
            if (!GetGameFlags(2)) {
                explain = TRUE;
                flag = 2;
                entry = 10;
            }
            mStep = 0;
            break;
        case 2:
            if (!GetGameFlags(1)) {
                explain = TRUE;
                flag = 1;
                entry = 9;
            }
            mStep = 0;
            break;
        case 3:
            if (!GetGameFlags(8)) {
                explain = TRUE;
                flag = 8;
                entry = 12;
            }
            mStep = 0;
            break;
        case 4:
            if (!GetGameFlags(4)) {
                explain = TRUE;
                flag = 4;
                entry = 11;
            }
            mStep = 0;
            break;
        }
        if (explain) {
            SetGameFlags(flag, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_NEW_MENU_BUTTON;
            mState = STATE_WAIT_MESSAGES;
            mContext->mMessageSequence->mEntry = entry;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
            mStep = 0;
        }
        return;
    }
    }
}

void InteractionTouchPage::UpdateTroubleRecovery() {
    if (mContext->mCharacter->mTroubleCategory == 4 && mContext->mCharacter->mTroubleState == 4) {
        mContext->mGiftValue = GetTrouble(mContext->mCharacter)->satisfaction;
        mContext->mCharacter->mTroubleEnd = mContext->mClock->mSeconds +
            gTroubleInfoTables[mContext->mCharacter->mTroubleCategory][mContext->mCharacter->mTroubleId].cooldownMinutes * 60;
        mContext->mCharacter->mTroubleState = 3;
        AddTroublesSolved(1);
        mMenu->SetEnabled(FALSE);
        mResult = 4;
        SetState(STATE_DONE);
    } else {
        SetState(STATE_CHECK_FACILITY_UNLOCK);
    }
}

void InteractionTouchPage::UpdateFacilityUnlock() {
    switch (mStep) {
    case 0:
        mContext->mIslandProgress->Count();
        if (mContext->mIslandProgress->GetNewFacility(0) != -1) {
            mStep++;
            mFrames = 0;
        } else {
            SetMenuDisabled(FALSE);
            SetState(STATE_IDLE);
        }
        break;
    case 1:
        if (mFrames >= 30) {
            gSoundManager.StartSeqArc(1, 1, 13);
            gSceneManager.RequestScene(0x5F);
        }
        break;
    }
}

void InteractionTouchPage::UpdateWaitMessages() {
    InteractionMessageSequence *sequence = mContext->mMessageSequence;
    if (sequence->mLastState != InteractionMessageSequence::STATE_DONE) {
        return;
    }
    mState = sequence->mReturnState;
    mFrames = 0;
}

void InteractionTouchPage::UpdateMessages0() {
    switch (mStep) {
    case 0:
        if (mContext->mCharacter->mState != 0) {
            return;
        }
        mContext->mMessageSequence->mReturnState = STATE_MESSAGES_0;
        mState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 0;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        SetState(STATE_IDLE);
        break;
    }
}

void InteractionTouchPage::UpdateMessages4() {
    switch (mStep) {
    case 0:
        if (mContext->mCharacter->mState != 0) {
            return;
        }
        mMenu->Choose(0);
        mContext->mMessageSequence->mReturnState = STATE_MESSAGES_4;
        mState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 4;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        SetState(STATE_IDLE);
        break;
    }
}

void InteractionTouchPage::SetState(int state) {
    mState = state;
    mStep = 0;
    mFrames = 0;
    mWaitFrames = 0;
}

// Coming back from a scene that gives the character something (sPresentScenes): the gift, taken by one of the
// scene's item models, placed a little to the side of the character and in front of it, and held there
void InteractionTouchPage::PlaceGift() {
    int index = FindPresentScene(gSceneManager.mPreviousSceneId);
    mHasSceneGift = FALSE;
    if (sPresentScenes[index].mGiftKind == 2) {
        return;
    }
    mHasSceneGift = TRUE;
    int kind = 1;
    if (sPresentScenes[index].mGiftKind == 0) {
        kind = 0;
    }
    if (!sPresentScenes[index].mFromMemory) {
        mGift.Set(kind, sPresentScenes[index].mItem);
    } else {
        mGift.Set(kind, gSceneMemory.mUnknown2C[0]);
    }
    mContext->mPhysics->TakeFreeItem(&mContext->mItemModels);
    mContext->mItemModels->ChangeItem(mGift.mMessage);
    mContext->mItemModels->mVisible = TRUE;
    mContext->mItemModels->mMotion.mHeld = TRUE;
    mContext->mItemModels->mMotion.mOffered = TRUE;

    VecFx32 placed, sideUnit, front, side;
    const VecFx32 up = {0, FX32_ONE, 0};
    VecFx32 toCharacter;
    VecFx32 position = mCharacter->CharacterModel::mPos;
    VEC_Subtract(&position, &gCamera.mEye, &toCharacter);
    VEC_CrossProduct(&up, &toCharacter, &side);
    VEC_Normalize(&side, &sideUnit);
    ScaleVec(FX32_ONE, &sideUnit, &sideUnit);
    VEC_Add(&sideUnit, &position, &placed);
    VEC_Normalize(&toCharacter, &front);
    ScaleVec(-FX32_CONST(1.2), &front, &front);
    VEC_Add(&front, &placed, &placed);
    placed.y = 0;
    SetVecFields(&mContext->mItemModels->mPosition, placed);
}

BOOL InteractionTouchPage::IsCharacterMood0Or1() {
    return SavedCharacter::Is0Or1(mCharacter->mMood);
}

BOOL InteractionTouchPage::IsCharacterNotIn2Or24Or25() {
    if (mCharacter->mState == 2 || mCharacter->mState == 24 || mCharacter->mState == 25) {
        return FALSE;
    }
    return TRUE;
}

// One of the games: by the character's game (scenes 0x82 to 0x86), or 0xB7 or 0xB9 at even odds
void InteractionTouchPage::PlayGame() {
    MI_CpuFill8(&gSceneScratch, 0, 100);
    BOOL requested = FALSE;
    GetSceneMemory().mNextMode = 0;
    if (mCharacter->mUnknown24E != 0xFF) {
        requested = TRUE;
        switch (mCharacter->mUnknown24E) {
        case 0:
            gSceneManager.RequestScene(0x82);
            break;
        case 2:
            gSceneManager.RequestScene(0x83);
            break;
        case 3:
            gSceneManager.RequestScene(0x84);
            break;
        case 4:
            gSceneManager.RequestScene(0x85);
            break;
        case 5:
            gSceneManager.RequestScene(0x86);
            break;
        default:
            requested = FALSE;
            break;
        }
    }
    if (!requested) {
        if ((int)MATH_Rand16(&gRandom, 1000) < 500) {
            gSceneManager.RequestScene(0xB7);
        } else {
            gSceneManager.RequestScene(0xB9);
        }
    }
    mCharacter->AddUnknown1C4Once0();
}

void InteractionTouchPage::OpenStomachView() {
    MI_CpuFill8(&gSceneScratch, 0, 100);
    GetSceneMemory().mNextMode = 0;
    gSceneManager.RequestScene(0x3B);
    mCharacter->AddUnknown1C4Once0();
}

void InteractionTouchPage::PlayGame87() {
    MI_CpuFill8(&gSceneScratch, 0, 100);
    GetSceneMemory().mNextMode = 0;
    if (mCharacter->mUnknown24E == 1) {
        gSceneManager.RequestScene(0x87);
    } else {
        gSceneManager.RequestScene(0xB8);
    }
    mCharacter->AddUnknown1C4Once0();
}

// The index of a scene in sPresentScenes, or -1
int InteractionTouchPage::FindPresentScene(int sceneId) {
    int index = -1;
    for (int i = 0; i < 20; i++) {
        if (sceneId == sPresentScenes[i].mSceneId) {
            index = i;
        }
    }
    return index;
}

void InteractionTouchPage::Draw() {}

// --- The scene's character ------------------------------------------------------------------------------------------

// With speaking set, the lips follow the scene's speech
void InteractionCharacter::Update(BOOL speaking) {
    Character::Update();
    PlaceHeadIcons();
    mHeadIcons[0].Update();
    mHeadIcons[1].Update();
    mBalloon.Update();
    if (!speaking) {
        return;
    }
    UpdateState();
    if (mTtsPlayer->IsEngineIdle()) {
        return;
    }
    if (!mLipSync) {
        return;
    }
    LipSync(mTtsPlayer->GetPhonemeName(), 1);
}

// objdiff scores this 99.5% though its instructions and relocations equal the original's (checked with objdump
// against the delinked object; check_relocs lists nothing): the two functions it calls are byte for byte the same,
// and the report seems to pair one call with the other's.
void InteractionCharacter::Draw() {
    Character::Draw();
    mBalloon.Draw();
    mCover.Draw();
}

// --- The scene's list: the shops' item list with a mark beside each row ------------------------------------------

void InteractionListView::Draw() {
    for (int i = 0; i < mRowCount; i++) {
        Sprite_Draw(&mMarks[i]);
    }
    ItemListView::Draw();
}

void InteractionListView::SetVisible(BOOL visible) {
    ItemListView::SetVisible(visible);
    for (int i = 0; i < mRowCount; i++) {
        mMarks[i].mVisible = visible;
    }
}

// A row's mark shows that the character has had the row's item: a bit of its record for each
void InteractionListView::DrawRow(int row, int item) {
    ItemListView::DrawRow(row, item);
    BOOL visible = TRUE;
    switch (mMarkKind) {
    case MARK_NONE:
        visible = FALSE;
        break;
    case MARK_ITEMS:
        visible = mCharacter->mReceivedGoods.m[mRowItemIds[row] >> 5] & (1 << (mRowItemIds[row] & 31));
        break;
    case MARK_CLOTHES:
        visible = mCharacter->mOwnedClothes.m[mRowItemIds[row] >> 5] & (1 << (mRowItemIds[row] & 31));
        break;
    case MARK_INTERIORS:
        visible = mCharacter->mOwnedInteriors[mRowItemIds[row] >> 5] & (1 << (mRowItemIds[row] & 31));
        break;
    }
    mMarks[row].mVisible = visible;
}

void InteractionListView::ClearRow(int row) {
    ItemListView::ClearRow(row);
    mMarks[row].mVisible = FALSE;
}

// --- The scene's clock ------------------------------------------------------------------------------------------

InteractionClock::InteractionClock() {
    MI_CpuClear32(&mDate, sizeof(mDate));
    MI_CpuClear32(&mTime, sizeof(mTime));
    mSeconds = 0;
}

void InteractionClock::Update() {
    mSeconds = Clock_GetDateTime(gGameClock[0], &mDate, &mTime);
}

void InteractionClock::UpdateIfArchiveIdle() {
    if (!ArchiveManager_IsIdle(&gArchiveManager)) {
        return;
    }
    mSeconds = Clock_GetDateTime(gGameClock[0], &mDate, &mTime);
}

extern "C" {
void ParticleSystem_Draw(ParticleSystem *particles, int unknown); // Draws the particles
void GameData_WriteCharacter(GameData *game, int index, SavedCharacter *character); // Writes a saved character
void DestroyMainFrameHeap(void);
BOOL ArchiveManager_IsIdle(ArchiveLoader *loader);
extern int gGameClock[];
s64 Clock_GetDateTime(int offset, RTCDate *date, RTCTime *time); // The date and time now, and the same in seconds

BOOL SpriteButton_IsTouched(SpriteButton *button);                // Whether the stylus came down on it
void SpriteButton_SetDisabled(SpriteButton *button, BOOL disabled);
BOOL func_02031d00(SpriteButton *button);
void TextButton_SetOverwritePalette(TextButton *button, int palette); // Of the button and its text
int MiiData_GetFavoriteColor(const CharacterRecord *mii);
GXRgb NFL_GetFavoriteColor(int index);
void Camera_UpdateEye(Camera *camera);                         // Whether it is selected (mUnknownB0)

// Not decompiled yet
// Of ov075-c
// Of ov075-e
void func_ov075_0214fc00(void *object);                       // Draws the object at 0x30B50 of the scene
int func_ov075_02176454(InteractionCharacter *character); // Chooses one of gStr_S_ov075
}

extern MATHRandContext16 gRandom;


// The kind (0 to 3) of a personality, converted in place
static inline int ToPersonalityKind(int personality) {
    personality = gPersonalityKinds[personality];
    return personality;
}



// A game the talk page can go to (gStr_S_ov075, 0x0217BBC0; 0x02176454 chooses one)
struct InteractionGame {
    /* 0x0 */ int mSceneId;
    /* 0x4 */ u8 mUnknown4[4];
};

// 0x8
extern "C" const InteractionGame gStr_S_ov075[];

// Where on the screen the mannequin and an item model are shown
static const ScreenPoint sMannequinScreenPoint = {190, 172};

static const ScreenPoint sItemScreenPoint = {190, 134};


void AddTroublesSolved(int count);

extern SaveHeader gIslandState;

// The body's place and size. The mannequin comes last: an inlined call binds its arguments last to first, and the
// original reads the pointer before it computes the size (as a member function, `this` binds last and does not match)
static inline void SetBodyPosition(Mannequin *body, VecFx32 position) {
    body->mPos.x = position.x;
    body->mPos.y = position.y;
    body->mPos.z = position.z;
}

static inline void SetBodyScaleX(fx32 x, Mannequin *body) {
    body->mScale.x = x;
    body->mInvScale.x = FX_Inv(x);
}

static inline void SetBodyScaleY(fx32 y, Mannequin *body) {
    body->mScale.y = y;
    body->mInvScale.y = FX_Inv(y);
}

static inline void SetBodyScaleZ(fx32 z, Mannequin *body) {
    body->mScale.z = z;
    body->mInvScale.z = FX_Inv(z);
}

// --- The talk page (pages+0x180) ----------------------------------------------------------------------------------

void InteractionTalkPage::Init(InteractionContext *context, int *charOffset, InteractionMenuBar *menuBar,
                         InteractionProfilePage *profilePage) {
    mContext = context;
    mChoices.Init(charOffset, mContext->mTroubleMessages);
    mMenuBar = menuBar;
    mProfilePage = profilePage;
    mActive = TRUE;
    mState = mNextState = STATE_NONE;
    mChoice = 0;
    mUnknown1C10 = TRUE;
}

void InteractionTalkPage::Update() {
    switch (mState = mNextState) {
    case STATE_NONE:
        break;
    case STATE_START:
        UpdateStart();
        break;
    case STATE_ANSWER:
        UpdateAnswer();
        break;
    case STATE_SECOND_ANSWER:
        UpdateSecondAnswer();
        break;
    case STATE_CHOOSE_CONFESSION_STYLE:
        UpdateConfessionStyleChoice();
        break;
    case STATE_CHOOSE_CONFESSION_LOCATION:
        UpdateConfessionLocationChoice();
        break;
    case STATE_ASK_ABOUT_CONFESSION_OUTFIT:
        UpdateConfessionOutfitPrompt();
        break;
    case STATE_TROUBLE_ANSWER:
        UpdateTroubleAnswer();
        break;
    case STATE_WAIT_QUESTION:
        UpdateWaitQuestion();
        break;
    case STATE_RELATION_ANSWER:
        UpdateRelationAnswer();
        break;
    case STATE_SOLVE_OR_NOT:
        UpdateSolveOrNot();
        break;
    case STATE_PLAY_OR_NOT:
        UpdatePlayOrNot();
        break;
    case STATE_FOUR_ANSWERS:
        UpdateFourAnswers();
        break;
    case STATE_WAIT_MESSAGES:
        UpdateWaitMessages();
        break;
    case STATE_WAIT_CHARACTER:
        UpdateWaitCharacter();
        break;
    case STATE_LEAVE_A:
        UpdateLeaveA();
        break;
    case STATE_LEAVE_B:
        UpdateLeaveB();
        break;
    case STATE_DONE:
        break;
    }
}

// The topic selects the character's response and the next set of answers.
void InteractionTalkPage::UpdateStart() {
    switch (mTopic) {
    case 0: {
        mContext->mCharacter->SetState(0x86);
        InteractionCharacter *character = mContext->mCharacter;
        if (character->IsInTrouble() && GetTrouble(character)->kind == 18) {
            if (!mContext->mCharacter->mSkipTroubleChoices) {
                mNextState = STATE_WAIT_QUESTION;
            } else {
                mResult = 0;
                mNextState = STATE_DONE;
            }
        } else {
            mChoices.SetChoicesForTrouble(mContext->mCharacter->mTroubleCategory, mContext->mCharacter->mTroubleId);
            if (!mContext->mCharacter->mSkipTroubleChoices) {
                mChoices.Open();
                mNextState = STATE_ANSWER;
            } else {
                mResult = 0;
                mNextState = STATE_DONE;
            }
        }
        break;
    }
    case 1:
        mContext->mCharacter->SetState(0xAF);
        mChoices.SetChoices(7);
        mChoices.Open();
        mNextState = STATE_SOLVE_OR_NOT;
        break;
    case 2:
        mContext->mCharacter->SetState(0xB3);
        mChoices.SetChoices(8);
        mChoices.Open();
        mNextState = STATE_PLAY_OR_NOT;
        break;
    case 3:
        mContext->mCharacter->SetState(0x68);
        mChoices.SetChoices(9);
        mChoices.Open();
        mNextState = STATE_FOUR_ANSWERS;
        break;
    case 4:
        switch (gSceneMemory.mTutorialStep) {
        case 9:
            mContext->mCharacter->SetState(InteractionCharacter::STATE_TUTORIAL_LONELY);
            mStep = 0;
            mNextState = STATE_LEAVE_A;
            break;
        case 17:
            mContext->mCharacter->SetState(InteractionCharacter::STATE_TUTORIAL_FIRST_HUNGER);
            mStep = 0;
            mNextState = STATE_LEAVE_B;
            break;
        case 22:
            mContext->mCharacter->ChooseAfterTouch();
            mContext->mCharacter->SetState(InteractionCharacter::STATE_TUTORIAL_HUNGER_REMINDER);
            if (!mUnknown1C10) {
                mResult = 0;
            } else {
                mResult = 10;
                mUnknown1C10 = FALSE;
            }
            mNextState = STATE_DONE;
            break;
        }
        break;
    }
}

void InteractionTalkPage::UpdateAnswer() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    switch (mChoices.mTroubleKind) {
    case 1:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 1;
            mNextState = STATE_DONE;
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 3:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 1;
            mNextState = STATE_DONE;
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 4:
        switch (mChoices.mAnswer) {
        case 0:
            if ((int)MATH_Rand16(&gRandom, 200) < 100) {
                mChoices.SetChoices(18);
                mContext->mCharacter->SetState(0x90);
            } else {
                mChoices.SetChoices(19);
                mContext->mCharacter->SetState(0x91);
            }
            mChoices.Open();
            mNextState = STATE_SECOND_ANSWER;
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 5:
        switch (mChoices.mAnswer) {
        case 0:
            mChoices.SetChoices(13);
            mChoices.Open();
            mContext->mCharacter->SetState(0x95);
            mNextState = STATE_CHOOSE_CONFESSION_STYLE;
            break;
        case 1:
            mChoices.SetChoices(16);
            mChoices.Open();
            mContext->mCharacter->SetState(0x9C);
            mNextState = STATE_TROUBLE_ANSWER;
            break;
        }
        break;
    case 8:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mCharacter->SetState(0xA2);
            mContext->mCharacter->StartTroubleProgress();
            mMenuBar->StartCall();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 9:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mCharacter->SetState(0xA7);
            break;
        case 1:
            mContext->mCharacter->SetState(0xA8);
            break;
        }
        mProfilePage->SetSwitchable(FALSE);
        break;
    case 10:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mCharacter->SetState(0xA7);
            break;
        case 1:
            mContext->mCharacter->SetState(0xA8);
            break;
        }
        mProfilePage->SetSwitchable(FALSE);
        break;
    case 12:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mSpeechWindow->Hide();
            mResult = 2;
            mNextState = STATE_DONE;
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 13:
        switch (mChoices.mAnswer) {
        case 0:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 1;
            mNextState = STATE_DONE;
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 17:
        switch (mChoices.mAnswer) {
        case 0:
            MI_CpuFill8(&gSceneScratch, 0, 100);
            GetSceneMemory().mTalkAnswers[0] = 1;
            gSceneManager.RequestScene(sReturnScenesA[GetTrouble(mContext->mCharacter)->flags]);
            break;
        case 1:
            mContext->mCharacter->SetState(0);
            mContext->mSpeechWindow->Hide();
            mResult = 0;
            mNextState = STATE_DONE;
            break;
        }
        break;
    case 20:
        if (mChoices.mAnswer != 0) {
            return;
        }
        mContext->mCharacter->ClearTrouble();
        gIslandState.SetUnknown44(4, 3);
        gSceneManager.RequestScene(0x5F);
        break;
    }
}

void InteractionTalkPage::UpdateSecondAnswer() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        MI_CpuFill8(&gSceneScratch, 0, 100);
        GetSceneMemory().mTalkAnswers[1] = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    mContext->mCharacter->SetState(0x92);
    mResult = 3;
    mNextState = STATE_DONE;
}

void InteractionTalkPage::UpdateConfessionStyleChoice() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        MI_CpuFill8(&gSceneScratch, 0, 100);
        GetSceneMemory().mTalkAnswers[0] = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    mContext->mCharacter->SetState(0x96);
    mChoices.SetChoices(14);
    mChoices.Open();
    mNextState = STATE_CHOOSE_CONFESSION_LOCATION;
}

void InteractionTalkPage::UpdateConfessionLocationChoice() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        GetSceneMemory().mTalkAnswers[1] = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    mContext->mCharacter->SetState(0x97);
    mChoices.SetChoices(15);
    mChoices.Open();
    mNextState = STATE_ASK_ABOUT_CONFESSION_OUTFIT;
}

void InteractionTalkPage::UpdateConfessionOutfitPrompt() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    switch (mChoices.mAnswer) {
    case 0:
        mResult = 5;
        mNextState = STATE_DONE;
        break;
    case 1:
        mContext->mCharacter->SetState(0x98);
        mResult = 4;
        mNextState = STATE_DONE;
        break;
    }
    mProfilePage->SetSwitchable(FALSE);
}

void InteractionTalkPage::UpdateTroubleAnswer() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    int state = 0x9D;
    switch (mChoices.mAnswer) {
    case 0:
        state = 0x9D;
        break;
    case 1:
        state = 0x9E;
        break;
    case 2:
        state = 0x9F;
        break;
    case 3:
        state = 0xA0;
        break;
    }
    mContext->mCharacter->SetState(state);
    s64 now = mContext->mClock->mSeconds;
    u16 target = mContext->mCharacter->mTroubleTarget;
    mContext->mCharacter->ClearTrouble();
    mContext->mCharacter->mTroubleCategory = 4;
    mContext->mCharacter->mTroubleId = 3;
    mContext->mCharacter->mTroubleState = 1;
    mContext->mCharacter->mTroubleTarget = target;
    InteractionCharacter *character = mContext->mCharacter;
    character->mTroubleEnd = now + GetTrouble(character)->minutes * 60;
    mContext->mCharacter->mMood = 3;
    mContext->mCharacter->ResetTroubleProgress();
    mContext->mCharacter->ClearLongActOfPair();
    mContext->mGiftValue = -100;
    mResult = 9;
    mNextState = STATE_DONE;
}

void InteractionTalkPage::UpdateWaitQuestion() {
    if (mContext->mCharacter->mState != 0xAC) {
        return;
    }
    mContext->mCharacter->SetState(0xAD);
    mChoices.SetSpecialChoices(mContext->mCharacter->mTroubleTargetRelationType);
    mChoices.Open();
    mNextState = STATE_RELATION_ANSWER;
}

// The answer moves the character's relation meter with the trouble's target up or down by 40
void InteractionTalkPage::UpdateRelationAnswer() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        mContext->mCharacter->mTroubleTargetAnswer = mChoices.mPressed;
        InteractionCharacter *character = mContext->mCharacter;
        int answer = mChoices.mPressed;
        u16 target = character->mTroubleTarget;
        int meter = character->mRelationMeter[target];
        int value;
        switch (answer) {
        case 0:
            value = meter + 40;
            break;
        case 1:
            value = meter;
            break;
        case 2:
            value = meter - 40;
            break;
        }
        character->mRelationMeter[target] = value > 200 ? 200 : value < 0 ? 0 : value;
        mProfilePage->mRelationsChanged = TRUE;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    mContext->mCharacter->SetState(0xAE);
    InteractionCharacter *character = mContext->mCharacter;
    character->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(character)->cooldownMinutes * 60;
    mContext->mCharacter->mTroubleState = 3;
    AddTroublesSolved(1);
    mContext->mGiftValue = GetTrouble(mContext->mCharacter)->satisfaction;
    mNextState = STATE_WAIT_CHARACTER;
}

void InteractionTalkPage::UpdateSolveOrNot() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    switch (mChoices.mAnswer) {
    case 0: {
        mContext->mCharacter->SetState(0xB0);
        InteractionCharacter *character = mContext->mCharacter;
        character->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(character)->cooldownMinutes * 60;
        mContext->mCharacter->mTroubleState = 3;
        AddTroublesSolved(1);
        mContext->mGiftValue = GetTrouble(mContext->mCharacter)->satisfaction;
        mNextState = STATE_WAIT_CHARACTER;
        break;
    }
    case 1:
        mContext->mSpeechWindow->Hide();
        mResult = 2;
        mNextState = STATE_DONE;
        break;
    case 2:
        mContext->mCharacter->SetState(0);
        mContext->mSpeechWindow->Hide();
        mResult = 0;
        mNextState = STATE_DONE;
        break;
    }
}

// Yes goes to one of the games, chosen by the character, with the character for it
void InteractionTalkPage::UpdatePlayOrNot() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    switch (mChoices.mAnswer) {
    case 0:
        MI_CpuFill8(&gSceneScratch, 0, 100);
        GetSceneMemory().mTalkAnswers[0] = 2;
        GetSceneMemory().mCharacters[0] = mContext->mCharacter->mIndex;
        gSceneManager.RequestScene(gStr_S_ov075[mContext->mCharacter->ChooseGame()].mSceneId);
        break;
    case 1:
        mContext->mCharacter->SetState(0);
        mContext->mSpeechWindow->Hide();
        mResult = 0;
        mNextState = STATE_DONE;
        break;
    }
}

void InteractionTalkPage::UpdateFourAnswers() {
    mChoices.Update();
    if (mChoices.mPressed != -1) {
        mChoices.mAnswer = mChoices.mPressed;
        mChoices.Close();
        mChoice = mChoices.mPressed;
        return;
    }
    if (!mChoices.mClosed) {
        return;
    }
    switch (mChoices.mAnswer) {
    case 0:
        mContext->mCharacter->SetState(0x69);
        break;
    case 1:
        mContext->mCharacter->SetState(0x6A);
        break;
    case 2:
        mContext->mCharacter->SetState(0x6B);
        break;
    case 3:
        mContext->mCharacter->SetState(0x6C);
        break;
    }
    InteractionCharacter *character = mContext->mCharacter;
    if (character->IsInTrouble() && GetTrouble(character)->kind == 13) {
        character = mContext->mCharacter;
        character->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(character)->cooldownMinutes * 60;
        mContext->mCharacter->mTroubleState = 3;
        mContext->mGiftValue = GetTrouble(mContext->mCharacter)->satisfaction;
        AddTroublesSolved(1);
    } else {
        mContext->mGiftValue = 30;
    }
    mResult = 7;
    mNextState = STATE_DONE;
}

void InteractionTalkPage::UpdateWaitMessages() {
    InteractionMessageSequence *sequence = mContext->mMessageSequence;
    if (sequence->mLastState == InteractionMessageSequence::STATE_DONE) {
        mNextState = sequence->mReturnState;
    }
}

void InteractionTalkPage::UpdateWaitCharacter() {
    if (mContext->mCharacter->mState != 0x33) {
        return;
    }
    mResult = 8;
    mNextState = STATE_DONE;
}

void InteractionTalkPage::UpdateLeaveA() {
    switch (mStep) {
    case 0:
        if (mContext->mCharacter->mState != InteractionCharacter::STATE_TUTORIAL_LONELY_DONE) {
            return;
        }
        mContext->mCharacter->SetState(0);
        mContext->mMessageSequence->mReturnState = STATE_LEAVE_A;
        mNextState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 1;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        gSceneManager.RequestScene(0x69);
        break;
    }
}

void InteractionTalkPage::UpdateLeaveB() {
    switch (mStep) {
    case 0:
        if (mContext->mCharacter->mState != InteractionCharacter::STATE_TUTORIAL_FIRST_HUNGER_DONE) {
            return;
        }
        mContext->mCharacter->SetState(0);
        mContext->mMessageSequence->mReturnState = STATE_LEAVE_B;
        mNextState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 3;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        gSceneManager.RequestScene(0x69);
        break;
    }
}

void InteractionTalkPage::Draw() {
    mChoices.Draw();
}

// --- The gift page (pages+0x1D94) ---------------------------------------------------------------------------------

void InteractionGiftPage::Init(InteractionContext *context, InteractionCharacterTouch *touch, InteractionProfilePage *profile,
                           InteractionCounterDisplay *counter) {
    mContext = context;
    mCharacter = context->mCharacter;
    mTouch = touch;
    mProfilePage = profile;
    mCounter = counter;
    mLucky = FALSE;
    mGotTarget = FALSE;
    mExcludedRewardItemId = -1;
    mSatisfactionMeterFilled = FALSE;
    mResumeReactionAfterReward = 0;
    mItemReaction = -1;
    mValue = 0;
    mActive = TRUE;
    mNextState = STATE_NONE;
    mState = STATE_NONE;
    mFrames = 0;
    mWaitFrames = 0;
    mStep = 0;
    mReaction = 0;
}

void InteractionGiftPage::Update() {
    switch (mState = mNextState) {
    case STATE_NONE:
        break;
    case STATE_REACT:
        UpdateReact();
        break;
    case STATE_HOLD_ITEM:
        UpdateHoldItem();
        break;
    case STATE_OFFER_ITEM:
        UpdateOfferItem();
        break;
    case STATE_WAIT_FOR_GIFT_RESPONSE:
        UpdateGiftResponse();
        break;
    case STATE_APPLY_REACTION:
        UpdateApplyReaction();
        break;
    case STATE_FINISH_REACTION:
        UpdateFinishReaction();
        break;
    case STATE_WAIT_TROUBLE_METER:
        UpdateAfterTroubleMeter();
        break;
    case STATE_RECEIVE_REWARD:
        UpdateReceiveReward();
        break;
    case STATE_9:
        break;
    case STATE_WAIT_MESSAGES:
        UpdateWaitMessages();
        break;
    case STATE_LEAVE_A:
        UpdateLeaveA();
        break;
    case STATE_HOLD_THEN_B:
        UpdateHoldThenB();
        break;
    case STATE_LEAVE_B:
        UpdateLeaveB();
        break;
    case STATE_RESET:
        mNextState = STATE_NONE;
        mLucky = FALSE;
        mGotTarget = FALSE;
        mExcludedRewardItemId = -1;
        mResumeReactionAfterReward = 0;
        mItemReaction = -1;
        break;
    }
}

// The player holds the item out to the character: it follows the screen point until the stylus comes down
void InteractionGiftPage::UpdateHoldItem() {
    mTouch->Update();
    PlaceItemModel();
    if (!mContext->mTouch->mPressed) {
        return;
    }
    mItemModel->mMotion.mOffered = TRUE;
    gSoundManager.StartSeqArc(1, 10, 3);
    mNextState = STATE_OFFER_ITEM;
}

void InteractionGiftPage::UpdateGiftResponse() {
    if (mCharacter->mState == 0x2E) {
        gSoundManager.StopSeq(0, 1);
    }
    if (mCharacter->mPendingGiftTroubleCheck) {
        SolveTrouble(&mGift, mValue);
        mCharacter->mPendingGiftTroubleCheck = FALSE;
    }

    InteractionCharacter *character = mCharacter;
    if (character->mState == 0x30) {
        PlayReactionMusic();
        StartCharacterReaction();
        mNextState = STATE_APPLY_REACTION;
        return;
    }
    if (character->mState == 0x45) {
        mContext->mInventory->mItems[character->mGift.mItem.InventoryItem::mId].Add(1);
        mCharacter->SetState(0);
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x47) {
        mContext->mInventory->mItems[character->mGift.mItem.InventoryItem::mId].Add(1);
        mCharacter->SetState(0);
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x50) {
        character->SetState(0);
        mProfilePage->ShowHadItemMarks();
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x54) {
        mContext->mClothesList->mItems[character->mGift.mItem.InventoryItem::mId].Add(1);
        mCharacter->SetState(0);
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x59) {
        int interior = character->mInterior;
        character->mOwnedInteriors[interior >> 5] |= 1 << (interior & 31);
        character = mCharacter;
        u8 newInterior = character->mGift.mItem.InventoryItem::mId;
        character->mInterior = newInterior;
        InteractionScratch *scratch = &gSceneScratch;
        scratch->mUnknown00 = 1;
        for (int i = 0; i < 5; i++) {
            scratch->mMenuAvailable[i] = mContext->mMenuAvailable[i];
        }
        gSceneManager.RequestScene(0x40);
        return;
    }
    if (character->mState == 0x5B) {
        mContext->mInteriors->mItems[character->mGift.mItem.InventoryItem::mId].Add(1);
        mCharacter->SetState(0);
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x66) {
        character->SetState(0);
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x4B) {
        PlayMusic(character->ChooseMusic());
        gSoundManager.MoveSeqVolume(0, 127, 120);
        gSoundManager.LoadGroup(77);
        mCharacter->SetState(0);
        mProfilePage->ShowHadItemMarks();
        mNextState = STATE_RESET;
        return;
    }
    if (character->mState == 0x4C) {
        int interior = character->mInterior;
        character->mOwnedInteriors[interior >> 5] |= 1 << (interior & 31);
        character = mCharacter;
        u8 newInterior = character->mGift.mItem.InventoryItem::mId;
        character->mInterior = newInterior;
        InteractionScratch *scratch = &gSceneScratch;
        scratch->mUnknown00 = 0;
        for (int i = 0; i < 5; i++) {
            scratch->mMenuAvailable[i] = mContext->mMenuAvailable[i];
        }
        gSceneManager.RequestScene(0x40);
        return;
    }
    if (character->mState == 0x73) {
        if (character->IsInTrouble() && GetTrouble(character)->kind == 15) {
            SetValue(GetTrouble(mCharacter)->satisfaction);
            mCharacter->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(mCharacter)->cooldownMinutes * 60;
            mCharacter->mTroubleState = 3;
            mCharacter->mMood = 0;
            mCharacter->ClearLongActOfPair();
            mCharacter->SetState(0x74);
            AddTroublesSolved(1);
            SetLucky(TRUE, 400);
            mExcludedRewardItemId = 205;
        } else {
            SetValue(0);
            mCharacter->SetState(0x76);
        }
        mNextState = STATE_APPLY_REACTION;
        return;
    }
    if (character->mState == 0x77) {
        if (character->IsInTrouble() && GetTrouble(character)->kind == 16) {
            SetValue(GetTrouble(mCharacter)->satisfaction);
            mCharacter->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(mCharacter)->cooldownMinutes * 60;
            mCharacter->mTroubleState = 3;
            mCharacter->mMood = 0;
            mCharacter->ClearLongActOfPair();
            mCharacter->SetState(0x78);
            AddTroublesSolved(1);
            SetLucky(TRUE, 400);
            mExcludedRewardItemId = 204;
        } else {
            SetValue(0);
            mCharacter->SetState(0x7A);
        }
        mNextState = STATE_APPLY_REACTION;
        return;
    }
}

void InteractionGiftPage::UpdateApplyReaction() {
    if (mCharacter->mState != 0x33) {
        return;
    }
    mProfilePage->ShowFavoriteFoods();
    mProfilePage->ShowFavoriteItem();
    mProfilePage->ShowDislikedItem();

    {
        InteractionCharacter *character = mCharacter;
        if (character->IsInTrouble() && GetTrouble(character)->kind == 8 &&
            (mItemReaction == 18 || mItemReaction == 0 || mItemReaction == 1 || mItemReaction == 5 || mItemReaction == 6 ||
             mCharacter->mPrevState == 0x71 || mCharacter->mPrevState == 0x7E || mCharacter->mPrevState == 0x85)) {
            mCharacter->SetState(0xA4);
            return;
        }
    }
    {
        InteractionCharacter *character = mCharacter;
        if (character->IsInTrouble() && GetTrouble(character)->kind == 8 &&
            static_cast<u32>(mCharacter->mPrevState - 0x5D) <= 1) {
            gSoundManager.MoveSeqVolume(0, 0, 60);
            mCharacter->SetState(0xA3);
            return;
        }
    }
    if (mProfilePage->mMeterKind == InteractionProfilePage::METER_TROUBLE) {
        if (mCharacter->mPrevState == 0x36) {
            mCharacter->mTroubleProgress = 200;
        } else {
            mCharacter->AddTroubleProgress(mValue);
        }
        mProfilePage->MoveMeters(mSatisfactionMeterFilled);
        mCharacter->FinishTroubleIfFull(mContext->mClock->mSeconds);
        mNextState = STATE_WAIT_TROUBLE_METER;
        mStep = 0;
        return;
    }
    {
        InteractionCharacter *character = mCharacter;
        if (character->IsInTrouble() && GetTrouble(character)->kind == 15) {
            InteractionCharacter *reacting = mCharacter;
            if (reacting->mPrevState == 0x36) {
                SetValue(GetTrouble(reacting)->satisfaction);
                mCharacter->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(mCharacter)->cooldownMinutes * 60;
                mCharacter->mTroubleState = 3;
                mCharacter->mMood = 0;
                mCharacter->ClearLongActOfPair();
                AddTroublesSolved(1);
                SetLucky(TRUE, 400);
                mExcludedRewardItemId = 205;
                mCharacter->SetState(0x75);
                mStep = 0;
                return;
            }
        }
    }
    {
        InteractionCharacter *character = mCharacter;
        if (character->IsInTrouble() && GetTrouble(character)->kind == 16) {
            InteractionCharacter *reacting = mCharacter;
            if (reacting->mPrevState == 0x36) {
                SetValue(GetTrouble(reacting)->satisfaction);
                mCharacter->mTroubleEnd = mContext->mClock->mSeconds + GetTrouble(mCharacter)->cooldownMinutes * 60;
                mCharacter->mTroubleState = 3;
                mCharacter->mMood = 0;
                mCharacter->ClearLongActOfPair();
                AddTroublesSolved(1);
                SetLucky(TRUE, 400);
                mExcludedRewardItemId = 204;
                mCharacter->SetState(0x79);
                mStep = 0;
                return;
            }
        }
    }
    mSatisfactionMeterFilled = mCharacter->AddSatisfaction(mValue);
    mProfilePage->MoveMeters(mSatisfactionMeterFilled);
    mCounter->AddTimes60(mValue);
    mNextState = STATE_FINISH_REACTION;
    mStep = 0;
}

void InteractionGiftPage::UpdateFinishReaction() {
    switch (mStep) {
    case 0:
        if (mProfilePage->mSatisfactionMeter.mLevelChanged) {
            mCharacter->SetState(0x8D);
            mStep = 1;
            return;
        }
        if (mProfilePage->mSatisfactionMeter.mState != InteractionMeter::STATE_ARRIVED ||
            mProfilePage->mSatisfactionMeter.mLevelChanged) {
            return;
        }
        if (mProfilePage->mSatisfactionMeter.mDistance != 0) {
            mStep = 2;
            mFrames = 0;
        } else {
            mStep = 3;
            mCounter->mState = InteractionCounterDisplay::STATE_START;
        }
        return;
    case 1:
        if (mCharacter->mState != 0x8E) {
            return;
        }
        mStep = 0;
        mProfilePage->mSatisfactionMeter.Start();
        return;
    case 2:
        mFrames++;
        mWaitFrames = 45;
        if (mFrames <= mWaitFrames) {
            return;
        }
        mStep = 3;
        mCounter->mState = InteractionCounterDisplay::STATE_START;
        return;
    case 3:
        if (mCounter->mState != InteractionCounterDisplay::STATE_ARRIVED) {
            return;
        }
        if (mCounter->mChange != 0) {
            mStep = 4;
            mFrames = 0;
            return;
        }
        mStep = 5;
        mFrames = 0;
        return;
    case 4:
        mFrames++;
        mWaitFrames = 45;
        if (mFrames <= mWaitFrames) {
            return;
        }
        mStep = 5;
        mFrames = 0;
        return;
    case 5: {
        BOOL restartMusic = TRUE;
        if (mContext->mSceneId == 0x40) {
            if (mGotTarget && !mSatisfactionMeterFilled) {
                InteractionGift reward;
                reward.Set(0, ChooseItem(1, 3, -1));
                mCharacter->SetGift(&reward);
                mCharacter->SetState(0x8A);
                mNextState = STATE_RECEIVE_REWARD;
                mStep = 0;
            } else if (mLucky && !mSatisfactionMeterFilled) {
                InteractionGift reward;
                reward.Set(0, ChooseItem(1, 3, mExcludedRewardItemId));
                mCharacter->SetGift(&reward);
                mCharacter->SetState(0x89);
                mNextState = STATE_RECEIVE_REWARD;
                mStep = 0;
            } else if (!GetGameFlags(0x10) && mSatisfactionMeterFilled) {
                mCharacter->SetState(0);
                mContext->mMessageSequence->mReturnState = STATE_RESET;
                mNextState = STATE_WAIT_MESSAGES;
                mContext->mMessageSequence->mEntry = 13;
                mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
            } else if (mCharacter->IsProgressingTrouble()) {
                mProfilePage->ChooseMeterKind();
                mProfilePage->ShowMeterLabel();
                mProfilePage->MoveMeters(FALSE);
                mNextState = STATE_WAIT_TROUBLE_METER;
                mStep = 0;
                restartMusic = FALSE;
            } else {
                mCharacter->SetState(0);
                mNextState = STATE_RESET;
            }
        } else if (mContext->mSceneId == 0x6C) {
            if (gSceneMemory.mTutorialStep == 12) {
                mContext->mSpeechWindow->Hide();
                mCharacter->SetState(0);
                mStep = 0;
                mFrames = 0;
                mNextState = STATE_LEAVE_A;
            } else if (gSceneMemory.mTutorialStep == 22) {
                mContext->mSpeechWindow->Hide();
                mCharacter->SetState(0);
                mStep = 0;
                mFrames = 0;
                mNextState = STATE_LEAVE_B;
            }
        }
        if (!restartMusic) {
            return;
        }
        if (mSatisfactionMeterFilled) {
            gSceneManager.SetSoundGroup(14);
            gSoundManager.StartSeqIfNotPlaying(0, 21);
            gSoundManager.MoveSeqVolume(0, 127, 120);
            gSoundManager.LoadGroup(77);
        } else {
            PlayMusic(mCharacter->ChooseMusic());
            gSoundManager.MoveSeqVolume(0, 127, 120);
            gSoundManager.LoadGroup(77);
        }
        break;
    }
    }
}

void InteractionGiftPage::UpdateAfterTroubleMeter() {
    switch (mStep) {
    case 0:
        if (mProfilePage->mTroubleMeter.mState == InteractionMeter::STATE_ARRIVED) {
            mStep++;
            mFrames = 0;
        }
        break;
    case 1:
        mFrames++;
        mWaitFrames = 45;
        if (mFrames <= mWaitFrames) {
            return;
        }
        if (mContext->mCharacter->mTroubleCategory != 4 || mContext->mCharacter->mTroubleState != 4) {
            PlayMusic(mCharacter->ChooseMusic());
            gSoundManager.MoveSeqVolume(0, 127, 120);
        }
        gSoundManager.LoadGroup(77);
        mCharacter->SetState(0);
        mNextState = STATE_RESET;
        break;
    }
}

void InteractionGiftPage::UpdateReceiveReward() {
    mFrames++;
    switch (mStep) {
    case 0: {
        if (mCharacter->mState != 0x8C) {
            return;
        }
        wchar_t name[16];
        wcscpy(name, mContext->mItemMessages->GetText(mCharacter->mGift.mItem.InventoryItem::mId));
        mContext->mSpeechWindow->SetStringArg(name, 0);
        mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
        mContext->mSpeechWindow->mText[0].mHAlign = 1;
        if (gGoodsTable[mCharacter->mGift.mItem.InventoryItem::mId].mKind == 3) {
            mContext->mSpeechWindow->Show(463, 2, 120);
        } else {
            mContext->mSpeechWindow->Show(456, 2, 120);
        }
        gSoundManager.StartSeqArc(1, 10, 7);
        mStep++;
        mFrames = 0;
        return;
    }
    case 1:
        if (!gTouchInput.mTouched) {
            return;
        }
        gSoundManager.StartSeqArc(1, 26, 12);
        mStep++;
        mFrames = 0;
        return;
    case 2: {
        mCharacter->mHeldItem->mVisible = FALSE;
        if (mFrames < 31) {
            return;
        }
        mContext->mInventory->mItems[mCharacter->mGift.mItem.InventoryItem::mId].Add(1);
        InteractionCharacter *character = mCharacter;
        character->mHeldItem->Hide();
        character->mHeldItem = NULL;
        mStep++;
        mFrames = 0;
        return;
    }
    case 3:
        if (mFrames < 45) {
            return;
        }
        mContext->mSpeechWindow->Hide();
        if (gGoodsTable[mCharacter->mGift.mItem.InventoryItem::mId].mKind == 3) {
            mCharacter->SetState(0);
            if (GetGameFlags(0x200)) {
                mNextState = STATE_RESET;
                return;
            }
            SetGameFlags(0x200, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_RESET;
            mNextState = STATE_WAIT_MESSAGES;
            mContext->mMessageSequence->mEntry = 19;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        } else if (GetGameFlags(0x400)) {
            if (mResumeReactionAfterReward) {
                mNextState = STATE_APPLY_REACTION;
                mCharacter->SetState(0x85);
            } else {
                mCharacter->SetState(0);
                mNextState = STATE_RESET;
            }
        } else {
            if (!mResumeReactionAfterReward) {
                mCharacter->SetState(0);
            }
            SetGameFlags(0x400, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_RECEIVE_REWARD;
            mNextState = STATE_WAIT_MESSAGES;
            mContext->mMessageSequence->mEntry = 20;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
            mStep++;
        }
        return;
    case 4:
        if (!mResumeReactionAfterReward) {
            mNextState = STATE_RESET;
            return;
        }
        mNextState = STATE_APPLY_REACTION;
        mCharacter->SetState(0x85);
        break;
    }
}

void InteractionGiftPage::UpdateWaitMessages() {
    if (mContext->mMessageSequence->mReturnState == STATE_HOLD_THEN_B) {
        mTouch->Update();
        PlaceItemModel();
    }
    InteractionMessageSequence *sequence = mContext->mMessageSequence;
    if (sequence->mLastState == InteractionMessageSequence::STATE_DONE) {
        mNextState = sequence->mReturnState;
        mFrames = 0;
    }
}

void InteractionGiftPage::UpdateLeaveA() {
    switch (mStep) {
    case 0:
        mContext->mMessageSequence->mReturnState = STATE_LEAVE_A;
        mNextState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 2;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        mContext->mCharacter->SetState(InteractionCharacter::STATE_TUTORIAL_VISIT_NEIGHBOR);
        mStep++;
        break;
    case 2:
        if (mContext->mCharacter->mState != InteractionCharacter::STATE_TUTORIAL_VISIT_NEIGHBOR_DONE) {
            return;
        }
        gSceneManager.RequestScene(0x69);
        break;
    }
}

void InteractionGiftPage::UpdateHoldThenB() {
    mTouch->Update();
    PlaceItemModel();
    switch (mStep) {
    case 0:
        mContext->mMessageSequence->mReturnState = STATE_HOLD_THEN_B;
        mNextState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 5;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        mNextState = STATE_HOLD_ITEM;
        break;
    }
}

void InteractionGiftPage::UpdateLeaveB() {
    switch (mStep) {
    case 0:
        mContext->mMessageSequence->mReturnState = STATE_LEAVE_B;
        mNextState = STATE_WAIT_MESSAGES;
        mContext->mMessageSequence->mEntry = 6;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        mStep++;
        break;
    case 1:
        gSceneManager.RequestScene(0x69);
        break;
    }
}

void InteractionGiftPage::Draw() {
}

void InteractionGiftPage::SetLucky(BOOL lucky) {
    SetLucky(lucky, 1000);
}

// Lucky with a chance of chance in a thousand
void InteractionGiftPage::SetLucky(BOOL lucky, int chance) {
    if (chance > MATH_Rand16(&gRandom, 1000) && lucky) {
        mLucky = TRUE;
        return;
    }
    mLucky = FALSE;
}

void InteractionGiftPage::SetValue(int value) {
    mValue = value;
}

void InteractionGiftPage::SetItemReaction(int reaction, int value) {
    mItemReaction = reaction;
    mValue = value;
}

// Whether the gift solves the character's trouble (kind 1 for goods, 3 for clothes); if so the trouble ends, and with
// a count above 0 it counts as solved and makes the character lucky with a chance of 400 in a thousand
#pragma push
#pragma opt_propagation off
BOOL InteractionGiftPage::SolveTrouble(InteractionGift *gift, int count) {
    s64 now = mContext->mClock->mSeconds;
    BOOL solved = FALSE;
    switch (gift->mGiftKind) {
    case 0:
        solved = IsInTroubleOfKind(mCharacter, 1);
        break;
    case 1:
        solved = IsInTroubleOfKind(mCharacter, 3);
        break;
    }
    if (solved) {
        InteractionCharacter *character = mCharacter;
        u8 id = character->mTroubleId;
        u8 category = character->mTroubleCategory;
        const TroubleInfo *trouble = &gTroubleInfoTables[category][id];
        if (trouble->hasTarget != 0 && gift->mItem.InventoryItem::mId == character->mTroubleTarget) {
            if (trouble->kind == 1 && gift->mGiftKind == 0) {
                mGotTarget = TRUE;
            } else if (trouble->kind == 3 && gift->mGiftKind == 1) {
                mGotTarget = TRUE;
            }
        }
        mCharacter->mTroubleEnd = now + GetTrouble(mCharacter)->cooldownMinutes * 60;
        mCharacter->mTroubleState = 3;
        if (count > 0) {
            AddTroublesSolved(1);
            SetLucky(TRUE, 400);
        }
    }
    return solved;
}
#pragma pop

void InteractionGiftPage::StartCharacterReaction() {
    mCharacter->mGiftReaction = mItemReaction;
    switch (mItemReaction) {
    case 18:
        mCharacter->SetState(InteractionCharacter::GIFT_FAVORITE_FOOD_REACTION);
        break;
    case 19:
        mCharacter->SetState(InteractionCharacter::GIFT_LEAST_FAVORITE_FOOD_REACTION);
        break;
    case 0:
        mCharacter->SetState(InteractionCharacter::GIFT_LOVE_FOOD_REACTION);
        break;
    case 1:
        mCharacter->SetState(InteractionCharacter::GIFT_LIKE_FOOD_REACTION);
        break;
    case 2:
        mCharacter->SetState(InteractionCharacter::GIFT_NEUTRAL_FOOD_REACTION);
        break;
    case 3:
        mCharacter->SetState(InteractionCharacter::GIFT_DISLIKE_FOOD_REACTION);
        break;
    case 4:
        mCharacter->SetState(InteractionCharacter::GIFT_HATE_FOOD_REACTION);
        break;
    case 5:
        mCharacter->SetState(InteractionCharacter::GIFT_LOVE_CLOTHES_REACTION);
        break;
    case 6:
        mCharacter->SetState(InteractionCharacter::GIFT_LIKE_CLOTHES_REACTION);
        break;
    case 7:
        mCharacter->SetState(InteractionCharacter::GIFT_NEUTRAL_CLOTHES_REACTION);
        break;
    case 8:
        mCharacter->SetState(InteractionCharacter::GIFT_DISLIKE_CLOTHES_REACTION);
        break;
    case 9:
        mCharacter->SetState(InteractionCharacter::GIFT_HATE_CLOTHES_REACTION);
        break;
    case 10:
        mCharacter->SetState(InteractionCharacter::GIFT_SUCCESSFUL_REACTION);
        break;
    case 11:
        mCharacter->SetState(InteractionCharacter::GIFT_UNSUCCESSFUL_REACTION);
        break;
    case 12:
        mCharacter->SetState(InteractionCharacter::GIFT_SATISFIED_REACTION);
        break;
    case 17:
        mCharacter->SetState(InteractionCharacter::STATE_TUTORIAL_NEW_NEIGHBOR);
        break;
    default:
        mCharacter->SetState(InteractionCharacter::GIFT_PLAY_REACTION_SCRIPT);
        break;
    }
}

void InteractionGiftPage::PlayReactionMusic() {
    int sequence;
    int group = 107;
    switch (mItemReaction) {
    case 18:
        sequence = 118;
        break;
    case 0:
        sequence = 118;
        break;
    case 1:
        sequence = 119;
        break;
    case 2:
        sequence = 120;
        break;
    case 3:
        sequence = 121;
        break;
    case 4:
        sequence = 122;
        break;
    case 19:
        sequence = 123;
        break;
    case 5:
        sequence = 118;
        break;
    case 6:
        sequence = 119;
        break;
    case 7:
        sequence = 120;
        break;
    case 8:
        sequence = 121;
        break;
    case 9:
        sequence = 122;
        break;
    case 10:
        sequence = 125;
        break;
    case 11:
        sequence = 126;
        break;
    case 13:
        sequence = 119;
        break;
    case 14:
        sequence = 121;
        break;
    case 15:
        sequence = 119;
        break;
    case 16:
        sequence = 121;
        break;
    case 17:
        sequence = 119;
        break;
    default:
        sequence = 120;
        break;
    }
    if (sequence == 125) {
        group = 109;
    } else if (sequence == 126) {
        group = 110;
    }
    gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, 0);
    gSceneManager.SetSoundGroup(group);
    gSoundManager.StartSeq(0, sequence);
    gSoundManager.LoadGroup(77);
}

void InteractionGiftPage::PlaceItemModel() {
    Camera_UpdateEye(&gCamera);
    VecFx32 position;
    ProjectTouchBetween(&sItemScreenPoint, &position, 0x3000, 0x4000);
    mItemModel->SetPosition(position);
}

// --- The present page (pages+0x1E1C) -------------------------------------------------------------------------------

void InteractionPresentPage::Init(InteractionContext *context, InteractionCharacterTouch *touch) {
    mContext = context;
    mCharacter = context->mCharacter;
    mBoxes[0] = context->mModels[0];
    mBoxes[1] = context->mModels[1];
    mBoxes[2] = context->mModels[2];
    mActive = TRUE;
    Sprite_Init(&mSprite, 0, 30, 128, 96, TRUE);
    mSprite.mVisible = FALSE;
    mSprite.mOverwritePalette = 1;
    mTouch = touch;
    mAlwaysShowPrizeIcon = FALSE;
}

void InteractionPresentPage::Update() {
    mState = mNextState;
    mTouch->Update();
    switch (mState) {
    case STATE_NONE:
        break;
    case STATE_START:
        UpdateStart();
        break;
    case STATE_SHOW_BOXES:
        UpdateShowBoxes();
        break;
    case STATE_CHOOSE:
        UpdateChoose();
        break;
    case STATE_OPEN:
        UpdateOpen();
        break;
    case STATE_RISE:
        UpdateRise();
        break;
    case STATE_AWARD_PRIZE:
        UpdateAwardPrize();
        break;
    case STATE_END:
        UpdateEnd();
        break;
    case STATE_WAIT_MESSAGES:
        UpdateWaitMessages();
        break;
    case STATE_DONE:
        mAlwaysShowPrizeIcon = FALSE;
        break;
    }
}

// Puts an item of each group in the boxes
void InteractionPresentPage::Start() {
    mNextState = STATE_START;
    for (int i = 0; i < 3; i++) {
        mItems[i] = ChooseItemInGroup(1, 4, i);
        if (mContext->mPhysics->TakeFreeItem(&mItemModels[i])) {
            mItemModels[i]->ChangeItem(mItems[i]);
        }
    }
}

void InteractionPresentPage::UpdateStart() {
    mCharacter->SetState(0xB4);
    mNextState = STATE_SHOW_BOXES;
}

// The box layout and scale factors, measured from the scene's read-only data.
extern "C" {
extern const ScreenPoint sPresentCenterPoint;
extern const ScreenPoint sPresentBoxPoints[3];
extern const fx32 sPresentBoxScales[3];
BOOL LineMeetsSphere(const VecFx32 *origin, const VecFx32 *dir, fx32 radius);
extern VecFx32 gTouchLineDirection;
}

static inline void SetPresentPosition(Model *model, const VecFx32 &position) {
    model->mPosition.x = position.x;
    model->mPosition.y = position.y;
    model->mPosition.z = position.z;
}

static inline void SetPresentScale(Model *model, fx32 scale) {
    model->mScale.x = scale;
    model->mScale.y = scale;
    model->mScale.z = scale;
}

static inline void SetPresentAnimation(AnimModel *box, const char *name) {
    box->SetAnimation(RESOURCE_BCA0, ResourceSet_FindIndexByName((void *)box->mUnknown04, RESOURCE_BCA0, name));
}

static inline ModelAnimation *GetPresentBoxAnimation(AnimModel *box, const char *name) {
    return AnimModel_FindAnimation(box, RESOURCE_BCA0,
                                  ResourceSet_FindIndexByName((void *)box->mUnknown04, RESOURCE_BCA0, name));
}

// The character has set out the boxes. Project their screen positions into the room and keep their hit radii.
void InteractionPresentPage::UpdateShowBoxes() {
    if (mCharacter->mState != 0xB6) {
        return;
    }
    VecFx32 center;
    MtxFx33 rotation;
    VecFx32 position;
    ProjectTouchBetween(&sPresentCenterPoint, &center, 0x3000, 0x4000);
    MakeFacingMatrixX(&rotation, 0x2C7, 0xFC2);
    for (int i = 0; i < 3; i++) {
        ProjectTouchBetween(&sPresentBoxPoints[i], &position, 0x3000, 0x4000);
        mScale = GetCameraDistanceScale(&center);
        fx32 scale = FX_Mul(mScale, sPresentBoxScales[i]);
        mBoxTouchRadii[i] = FX_Mul(scale, 0x733);
        SetPresentPosition(mBoxes[i], position);
        MI_Copy36B(&rotation, &mBoxes[i]->mRotation);
        SetPresentScale(mBoxes[i], scale);
        SetPresentAnimation(mBoxes[i], "open");
        GetPresentBoxAnimation(mBoxes[i], "open")->mFinished = TRUE;
        mBoxes[i]->mVisible = TRUE;
    }
    gSoundManager.StartSeqArc(1, 10, 9);
    mNextState = STATE_CHOOSE;
}

void InteractionPresentPage::UpdateChoose() {
    if (!gTouchInput.mTouched) {
        return;
    }
    int chosen = -1;
    for (int i = 0; i < 3; i++) {
        VecFx32 offset;
        fx32 radius = mBoxTouchRadii[i];
        VecFx32 position = mBoxes[i]->mPosition;
        position.y += mBoxTouchRadii[i];
        VecFx32 direction = gTouchLineDirection;
        VEC_Subtract(&gCamera.mEye, &position, &offset);
        if (LineMeetsSphere(&offset, &direction, radius)) {
            chosen = i;
            break;
        }
    }
    if (chosen == -1) {
        return;
    }
    if (!mContext->mTtsPlayer->IsEngineIdle()) {
        mContext->mTtsPlayer->StopEngine();
        mCharacter->SetState(0xB7);
    }
    GetPresentBoxAnimation(mBoxes[chosen], "open")->mFinished = FALSE;
    GetPresentBoxAnimation(mBoxes[chosen], "open")->mPlayOnce = TRUE;
    mItemModels[chosen]->mMotion.mHeld = TRUE;
    SetPresentPosition(mItemModels[chosen], mBoxes[chosen]->mPosition);
    mItemModels[chosen]->SetScale(mScale);
    mItemModels[chosen]->mVisible = TRUE;
    gSoundManager.StartSeqArc(1, 10, 10);
    mChosenBox = chosen;
    mNextState = STATE_OPEN;
    mStep = 0;
}

// Open the chosen box first, then the other two; wait for the last opening animation before lifting the items.
void InteractionPresentPage::UpdateOpen() {
    switch (mStep) {
    case 0:
        if (!GetPresentBoxAnimation(mBoxes[mChosenBox], "open")->mFinished) {
            return;
        }
        for (int i = 0; i < 3; i++) {
            if (i == mChosenBox) {
                continue;
            }
            GetPresentBoxAnimation(mBoxes[i], "open")->mFinished = FALSE;
            GetPresentBoxAnimation(mBoxes[i], "open")->mPlayOnce = TRUE;
            mItemModels[i]->mMotion.mHeld = TRUE;
            SetPresentPosition(mItemModels[i], mBoxes[i]->mPosition);
            mItemModels[i]->SetScale(mScale);
            mItemModels[i]->mVisible = TRUE;
            mOpenedBox = i;
        }
        gSoundManager.StartSeqArc(1, 10, 10);
        mStep++;
        break;
    case 1:
        if (!GetPresentBoxAnimation(mBoxes[mOpenedBox], "open")->mFinished) {
            return;
        }
        mFrames = 0;
        mWaitFrames = 20;
        for (int i = 0; i < 3; i++) {
            mItemPoints[i].x = sPresentBoxPoints[i].x;
            mItemPoints[i].y = sPresentBoxPoints[i].y;
        }
        mNextState = STATE_RISE;
        gSoundManager.StartSeqArc(1, 10, 11);
        break;
    }
}

void InteractionPresentPage::UpdateRise() {
    mFrames++;
    VecFx32 position;
    int i;
    fx32 nearDepth = 0x3000;
    fx32 farDepth = 0x4000;
    for (i = 0; i < 3; i++) {
        if (i == mChosenBox) {
            mItemPoints[i].y -= 2;
        } else {
            mItemPoints[i].y--;
        }
        ProjectTouchBetween(&mItemPoints[i], &position, nearDepth, farDepth);
        SetPresentPosition(mItemModels[i], position);
    }
    int chosen = mChosenBox;
    if (mContext->mInventory->mItems[mItems[chosen]].mOwned == FALSE) {
        fx32 size = (gGoodsTable[mItemModels[chosen]->mId].mScale << FX32_SHIFT) / 10;
        ScreenPoint point = mItemPoints[chosen];
        point.y -= ((size * 5) >> FX32_SHIFT) + 10;
        mSprite.mVisible = TRUE;
        mSprite.SetPosition(FxVec2(point.x << FX32_SHIFT, point.y << FX32_SHIFT));
    }
    if (mFrames < 25) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        mBoxes[i]->mVisible = FALSE;
    }
    mFrames = 0;
    mWaitFrames = 30;
    mNextState = STATE_AWARD_PRIZE;
}

static inline void GetPrizeIconDirection(FloorPos &delta, FloorPos camera, const VecFx32 &prize) {
    camera.x -= prize.x;
    camera.z -= prize.z;
    delta = camera;
}

static inline void GetPrizeIconDirection(FloorPos &delta, const VecFx32 &camera, const VecFx32 &prize) {
    FloorPos origin = {camera.x, camera.z};
    GetPrizeIconDirection(delta, origin, prize);
}

void InteractionPresentPage::UpdateAwardPrize() {
    if (++mFrames < mWaitFrames) {
        return;
    }
    mContext->mInventory->mItems[mItems[mChosenBox]].Add(1);
    wchar_t itemName[21];
    MI_CpuClear16(itemName, sizeof(itemName));
    wcscpy(itemName, mContext->mItemMessages->GetText(mItems[mChosenBox]));
    mContext->mSpeechWindow->SetStringArg(itemName, 0);
    mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
    mContext->mSpeechWindow->mText[0].mHAlign = 1;
    mContext->mSpeechWindow->Show(456, 2, 120);
    BOOL valuable = FALSE;
    u16 id = mItems[mChosenBox];
    if (gGoodsTable[id].mPrice >= 10000) {
        gSoundManager.StartSeqArc(1, 10, 8);
        valuable = TRUE;
    } else {
        gSoundManager.StartSeqArc(1, 10, 7);
    }
    if (valuable || mAlwaysShowPrizeIcon) {
        VecFx32 camera = mContext->mCamera->mPosition;
        FloorPos delta;
        GetPrizeIconDirection(delta, camera, mItemModels[mChosenBox]->mPosition);
        u16 angle = FX_Atan2Idx(delta.z, delta.x);
        VecFx32 position = mItemModels[mChosenBox]->mPosition;
        mContext->mHeadIcon->SetPos(position.x, position.y, position.z);
        mContext->mHeadIcon->mAngle = angle;
        HeadIcon *icon = mContext->mHeadIcon;
        icon->Show();
        icon->mIconId = 2;
        icon->Reload();
        mContext->mHeadIcon->SetMode(3);
    }
    mFrames = 0;
    mStep = 0;
    mNextState = STATE_END;
}

void InteractionPresentPage::UpdateEnd() {
    mFrames++;
    switch (mStep) {
    case 0:
        if (gTouchInput.mTouched) {
            mFrames = 0;
            mStep++;
            gSoundManager.StartSeqArc(1, 26, 13);
            for (int i = 0; i < 3; i++) {
                if (i != mChosenBox) {
                    mItemModels[i]->mVisible = FALSE;
                }
            }
        }
        if (mFrames >= 0x7FFF) {
            mContext->mHeadIcon->SetMode(1);
        }
        break;
    case 1:
        if (mFrames < 35) {
            return;
        }
        gSoundManager.StartSeqArc(1, 26, 14);
        mSprite.mVisible = FALSE;
        for (int i = 0; i < 3; i++) {
            mItemModels[i]->Hide();
            mItemModels[i] = NULL;
        }
        mStep = 3;
        mFrames = 0;
        break;
    case 2:
        break;
    case 3:
        if (mFrames < 45) {
            return;
        }
        mContext->mSpeechWindow->Hide();
        PlayMusic(mCharacter->ChooseMusic());
        gSoundManager.MoveSeqVolume(0, 127, 120);
        gSoundManager.LoadGroup(77);
        mCharacter->SetState(0);
        if (GetGameFlags(0x400)) {
            mNextState = STATE_DONE;
        } else {
            SetGameFlags(0x400, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_END;
            mNextState = STATE_WAIT_MESSAGES;
            mContext->mMessageSequence->mEntry = 20;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
            mStep++;
        }
        break;
    case 4:
        if (mFrames < 30) {
            return;
        }
        mContext->mHeadIcon->SetMode(1);
        mNextState = STATE_DONE;
        break;
    }
}

void InteractionPresentPage::UpdateWaitMessages() {
    InteractionMessageSequence *sequence = mContext->mMessageSequence;
    if (sequence->mLastState == InteractionMessageSequence::STATE_DONE) {
        mNextState = sequence->mReturnState;
        mFrames = 0;
    }
}

void InteractionPresentPage::Draw() {
    for (int i = 0; i < 3; i++) {
        mBoxes[i]->Draw();
    }
    Sprite_Draw(&mSprite);
}

// --- The list page (pages+0x1F44) ----------------------------------------------------------------------------------


void InteractionListPage::Init(InteractionContext *context, int *charOffset) {
    mContext = context;
    mState = mNextState = STATE_NONE;
    mMode = MODE_GIVE;
    mTab = 0;
    mActive = TRUE;
    mChosenId = 0;
    mChosen = FALSE;
    mItemCount = 0;
    mSortGoods = FALSE;
    mSortClothes = FALSE;
    mSortInteriors = FALSE;
    mClothesList = context->mClothesList;
    mInventory = context->mInventory;
    mInteriors = context->mInteriors;
    mMannequin = context->mMannequin;
    mGift.Set(0, 0);

    mTitle.InitObjForMessage(mContext->mMiiTouchMessages, 188, &gFonts[0].mFont, 0x1000, *charOffset, 0, 1, 0, 0, 15,
                             NULL);
    mTitle.mMessageFile = mContext->mMiiTouchMessages;
    mTitle.SetPositionFromVec((128 - mTitle.mCanvas.areaWidth * 8 / 2) << FX32_SHIFT,
                              (15 - mTitle.mCanvas.areaHeight * 8 / 2) << FX32_SHIFT);
    mTitle.mSprite.mOverwritePalette = 1;
    mTitle.mHAlign = mTitle.mMessageFile->GetAlignment(mTitle.mMessage);
    *charOffset += mTitle.GetCharCount();
    mTitle.mSprite.mVisible = FALSE;

    mList.Init();
    mList.SetBackground(0x100, 56);
    PaletteLoader_SetBackdrop(&gPaletteLoader, 0x77DC, 0x100);
    mList.InitRows(2, 8, 9, charOffset);
    mList.InitCounts(charOffset);
    mList.InitMarks(2, 36);
    mList.InitUpButton(2, 2, 3);
    mList.InitDownButton(2, 4, 5);
    mList.InitScrollBar(2, 6, 7);
    mList.SetUpScrollBar(2, 6, 7);
    mList.mCharacter = context->mCharacter;
    mList.SetMessageFile(context->mItemMessages);
    mList.SetMode(ItemListView::MODE_COUNT);
    mList.mMarkKind = InteractionListView::MARK_NONE;
    mList.SetVisible(FALSE);

    mListTabs.Init(2);
    mGoodsTabs.Init(2);
    mClothesTabs.Init(2);

    Sprite_Init(&mOkButton, 2, 10, 128, 96, TRUE);
    SpriteButton_SetSequences(&mOkButton, 10, 11);
    mOkButton.SetPositionFromVec(192 << FX32_SHIFT, 173 << FX32_SHIFT);
    SpriteButton_SetTouchRect(&mOkButton, 72, 30);
    *charOffset += TextButton_SetMessage(&mOkButton, context->mTroubleMessages, 476, &gFonts[2].mFont, 0x1000, *charOffset);
    SpriteButton_Reset(&mOkButton);
    SpriteButton_SetKind(&mOkButton, 4);
    mOkButton.mSoundSeqArc = 1;
    mOkButton.mSounds.mSounds[0] = 10;
    mOkButton.mSounds.mSounds[2] = 0;
    TextButton_SetOverwritePalette(&mOkButton, 1);
    mOkButton.mVisible = FALSE;

    Sprite_Init(&mShopButton, 2, 10, 128, 96, TRUE);
    SpriteButton_SetSequences(&mShopButton, 10, 11);
    mShopButton.SetPositionFromVec(64 << FX32_SHIFT, 173 << FX32_SHIFT);
    SpriteButton_SetTouchRect(&mShopButton, 72, 30);
    *charOffset += TextButton_SetMessage(&mShopButton, context->mTroubleMessages, 478, &gFonts[2].mFont, 0x1000, *charOffset);
    SpriteButton_Reset(&mShopButton);
    SpriteButton_SetKind(&mShopButton, 4);
    mShopButton.mSoundSeqArc = 1;
    mShopButton.mSounds.mSounds[0] = 10;
    mShopButton.mSounds.mSounds[2] = 0;
    TextButton_SetOverwritePalette(&mShopButton, 1);
    mShopButton.mVisible = FALSE;

    Sprite_Init(&mCloseButton, 2, 0, 128, 96, TRUE);
    SpriteButton_SetSequences(&mCloseButton, 0, 1);
    mCloseButton.SetPositionFromVec(242 << FX32_SHIFT, 13 << FX32_SHIFT);
    SpriteButton_SetTouchRect(&mCloseButton, 24, 22);
    SpriteButton_Reset(&mCloseButton);
    SpriteButton_SetKind(&mCloseButton, 4);
    mCloseButton.mSoundSeqArc = 1;
    mCloseButton.mSounds.mSounds[0] = 12;
    mCloseButton.mSounds.mSounds[2] = 0;
    mCloseButton.mOverwritePalette = 1;
    mCloseButton.mVisible = FALSE;
}

void InteractionListPage::Update() {
    switch (mState = mNextState) {
    case STATE_NONE:
        break;
    case STATE_OPEN:
        Open();
        break;
    case STATE_CHOOSE:
        Choose();
        break;
    case STATE_CHOSEN:
        mNextState = STATE_CLOSE;
        break;
    case STATE_CLOSE:
        Close();
        break;
    }
}

void InteractionListPage::Open() {
    mContext->mPhysics->TakeFreeItem(&mItemModel);
    mContext->mSpeechWindow->Hide();
    PaletteLoader_SetBackdrop(&gPaletteLoader, 0x77DC, 0x100);
    if (mSortClothes) {
        mClothesList->SortHeldFirst();
        mSortClothes = FALSE;
    }
    if (mSortGoods) {
        mInventory->SortHeldFirst();
        mSortGoods = FALSE;
    }
    if (mSortInteriors) {
        mInteriors->SortHeldFirst();
        mSortInteriors = FALSE;
    }

    switch (mMode) {
    case MODE_GIVE:
    case MODE_GIVE_FROM_SHOP: {
        mTitle.mSprite.mVisible = FALSE;
        mCloseButton.mVisible = TRUE;
        mListTabs.UpdateAvailable(mContext);
        mListTabs.SetVisible(TRUE);
        mListTabs.Select(mTab);
        mOkButton.mVisible = TRUE;
        SpriteButton_SetDisabled(&mOkButton, TRUE);
        NNS_G2dCharCanvasClear(&mOkButton.mText.mCanvas, 0);
        mOkButton.mText.mMessage = 476;
        mOkButton.mText.DrawAll();
        NNS_G2dCharCanvasClear(&mShopButton.mText.mCanvas, 0);
        mShopButton.mText.DrawAll();
        mList.SetMode(ItemListView::MODE_COUNT);
        mList.SetVisible(TRUE);
        mList.mTouchable = TRUE;
        int tab = 0;
        int filterTab = 0;
        if (mMode == MODE_GIVE_FROM_SHOP) {
            mContext->mCharacter->SetState(0);
            u16 *bought = &gSceneScratch.mShopItem;
            const u16 boughtId = *bought;
            int item = boughtId;
            int shownTab = mTab;
            if (item != 0xFFFF) {
                switch (shownTab) {
                case 0:
                    filterTab = InteractionGoodsTabs::FindTab(GetGoodsInfo(static_cast<u16>(item))->mFlags);
                    break;
                case 1:
                    break;
                case 2:
                    filterTab = InteractionClothesTabs::FindTab(GetClothesInfo(static_cast<u16>(item))->mKind);
                    break;
                case 3:
                    break;
                }
            }
            ShowList(shownTab, filterTab);
            if (item != 0xFFFF) {
                int index = mList.FindItem(boughtId);
                if (index != -1) {
                    mList.Select(index);
                    mList.ScrollToSelected();
                    ShowItem(*bought);
                }
            }
        } else {
            InteractionCharacter *character = mContext->mCharacter;
            if (character->mTroubleState == 2) {
                switch (character->mTroubleCategory) {
                case 0:
                    tab = 0;
                    break;
                case 1:
                    tab = 1;
                    break;
                case 2:
                    tab = 2;
                    if (MiiData_GetSex(character) != 0) {
                        filterTab = 1;
                    }
                    break;
                case 8:
                    tab = 3;
                    break;
                }
            }
            mTab = tab;
            mListTabs.Select(tab);
            ShowList(tab, filterTab);
        }
        break;
    }
    case MODE_DRESS:
    case MODE_CONFESSION_OUTFIT: {
        wchar_t name[12];
        MiiData_GetName(mContext->mCharacter, name);
        mTitle.SetStringArg(name, 0);
        mTitle.mSprite.mVisible = TRUE;
        NNS_G2dCharCanvasClear(&mTitle.mCanvas, 0);
        mTitle.DrawAll();
        mShopButton.mVisible = FALSE;
        if (mMode == MODE_DRESS) {
            mCloseButton.mVisible = TRUE;
        } else {
            mCloseButton.mVisible = FALSE;
        }
        mListTabs.SetVisible(FALSE);
        mGoodsTabs.SetVisible(FALSE);
        mClothesTabs.SetVisible(TRUE);
        mOwnClothes.LoadOwnedBy(mContext->mCharacter);
        mOwnClothes.Sort();
        if (MiiData_GetSex(mContext->mCharacter) == 0) {
            mClothesTabs.Select(0);
            mOwnClothes.GetOwned(mItems, &mItemCount, 0);
        } else {
            mClothesTabs.Select(1);
            mOwnClothes.GetOwned(mItems, &mItemCount, 1);
        }
        mOkButton.mVisible = TRUE;
        SpriteButton_SetDisabled(&mOkButton, TRUE);
        NNS_G2dCharCanvasClear(&mOkButton.mText.mCanvas, 0);
        mOkButton.mText.mMessage = 479;
        mOkButton.mText.DrawAll();
        mList.SetMode(ItemListView::MODE_NAME);
        mList.SetMessageFile(mContext->mCostumeMessages);
        mList.mMarkKind = InteractionListView::MARK_NONE;
        mList.SetVisible(TRUE);
        mList.SetItems(mItems, mItemCount);
        mList.mTouchable = TRUE;
        mGift.Set(1, 0);
        break;
    }
    }
    mNextState = STATE_CHOOSE;
}

void InteractionListPage::Choose() {
    mListTabs.Update();
    if (mListTabs.mPressed != 0) {
        ShowList(mListTabs.mSelected, -1);
        SpriteButton_SetDisabled(&mOkButton, TRUE);
    }
    mGoodsTabs.Update();
    if (mGoodsTabs.mPressed != -1) {
        mInventory->GetOwned(mItems, &mItemCount, 1, mGoodsTabs.GetFilter());
        mList.SetItems(mItems, mItemCount);
        SpriteButton_SetDisabled(&mOkButton, TRUE);
    }
    mClothesTabs.Update();
    if (mClothesTabs.mPressed != -1) {
        switch (mMode) {
        case MODE_GIVE:
        case MODE_GIVE_FROM_SHOP:
            mClothesList->GetOwned(mItems, &mItemCount, mClothesTabs.GetKind());
            mList.SetItems(mItems, mItemCount);
            break;
        case MODE_DRESS:
        case MODE_CONFESSION_OUTFIT:
            mOwnClothes.GetOwned(mItems, &mItemCount, mClothesTabs.GetKind());
            mList.SetItems(mItems, mItemCount);
            break;
        }
        SpriteButton_SetDisabled(&mOkButton, TRUE);
    }
    mList.Update();
    if (mList.mTouched && mList.mSelected != -1) {
        ShowItem(mList.mItems[mList.mSelected]->mId);
    }

    if (mActive && SpriteButton_Update(&mOkButton)) {
        if (mList.mSelected != -1) {
            Item *item = mList.mItems[mList.mSelected];
            mChosenId = item->mId;
            switch (mMode) {
            case MODE_GIVE:
            case MODE_GIVE_FROM_SHOP:
                item->Add(-1);
                if (item->mCount <= 0) {
                    switch (mListTabs.mSelected) {
                    case 0:
                    case 1:
                        mSortGoods = TRUE;
                        break;
                    case 2:
                        mSortClothes = TRUE;
                        break;
                    case 3:
                        mSortInteriors = TRUE;
                        break;
                    }
                }
                break;
            case MODE_DRESS:
                mContext->mCharacter->mClothesId = (u16)mChosenId;
                mContext->mCharacter->AddUnknown1C4Once2();
                mContext->mCharacter->SetState(0x55);
                break;
            case MODE_CONFESSION_OUTFIT:
                mContext->mCharacter->mClothesId = (u16)mChosenId;
                mContext->mCharacter->AddUnknown1C4Once2();
                mContext->mCharacter->SetState(0x9A);
                break;
            }
            mChosen = TRUE;
        } else {
            mChosen = FALSE;
        }
        mNextState = STATE_CHOSEN;
    }
    if (mActive && SpriteButton_Update(&mCloseButton)) {
        mChosen = FALSE;
        mNextState = STATE_CHOSEN;
    }
    if (mActive && SpriteButton_Update(&mShopButton)) {
        gSceneMemory.mUnknown2C[0] = 0xFFFF;
        if (mList.mSelected != -1) {
            gSceneMemory.mUnknown2C[0] = mList.mItems[mList.mSelected]->mId;
        }
        switch (mListTabs.mSelected) {
        case 0:
            if (gIslandState.GetUnknown44(3) == 2) {
                gIslandState.SetUnknown44(3, 1);
            }
            gSceneManager.RequestScene(0x68);
            break;
        case 1:
            if (gIslandState.GetUnknown44(8) == 2) {
                gIslandState.SetUnknown44(8, 1);
            }
            gSceneManager.RequestScene(0x2F);
            break;
        case 2:
            if (gIslandState.GetUnknown44(10) == 2) {
                gIslandState.SetUnknown44(10, 1);
            }
            gSceneManager.RequestScene(0x1E);
            break;
        case 3:
            if (gIslandState.GetUnknown44(11) == 2) {
                gIslandState.SetUnknown44(11, 1);
            }
            gSceneManager.RequestScene(0x35);
            break;
        }
    }
    if (mMannequin->mHead.mVisible) {
        PlaceMannequin();
    }
    if (mItemModel->mVisible) {
        PlaceItemModel();
    }
}

void InteractionListPage::Close() {
    mItemModel->Hide();
    mItemModel = NULL;
    mMannequin->SetVisible(FALSE);
    mOkButton.mVisible = FALSE;
    mShopButton.mVisible = FALSE;
    mCloseButton.mVisible = FALSE;
    mListTabs.SetVisible(FALSE);
    mGoodsTabs.SetVisible(FALSE);
    mClothesTabs.SetVisible(FALSE);
    mList.SetVisible(FALSE);
    mContext->mSpeechWindow->Hide();
    mNextState = STATE_NONE;
}

void InteractionListPage::Draw() {
    mTitle.Draw();
    mList.Draw();
    TextButton_Draw(&mOkButton);
    TextButton_Draw(&mShopButton);
    SpriteButton_Draw(&mCloseButton);
    mListTabs.Draw();
    mGoodsTabs.Draw();
    mClothesTabs.Draw();
}

// The list of a tab: filterTab chooses the goods' filter or the kind of clothes, -1 for the first (for clothes, the
// character's sex's)
void InteractionListPage::ShowList(int tab, int filterTab) {
    if (filterTab == -1) {
        filterTab = 0;
        if (tab == 2 && MiiData_GetSex(mContext->mCharacter) != 0) {
            filterTab = 1;
        }
    }
    switch (tab) {
    case 0:
        mGoodsTabs.SetVisible(TRUE);
        mGoodsTabs.Select(filterTab);
        mClothesTabs.SetVisible(FALSE);
        mInventory->GetOwned(mItems, &mItemCount, 1, mGoodsTabs.GetFilter());
        mList.SetMessageFile(mContext->mItemMessages);
        mList.mMarkKind = InteractionListView::MARK_ITEMS;
        mList.SetItems(mItems, mItemCount);
        if (mContext->mSceneId == 0x40) {
            mShopButton.mVisible = TRUE;
        } else {
            mShopButton.mVisible = FALSE;
        }
        mGift.Set(0, 0);
        break;
    case 1:
        mGoodsTabs.SetVisible(FALSE);
        mClothesTabs.SetVisible(FALSE);
        mInventory->GetOwned(mItems, &mItemCount, 3);
        mList.SetMessageFile(mContext->mItemMessages);
        mList.mMarkKind = InteractionListView::MARK_ITEMS;
        mList.SetItems(mItems, mItemCount);
        mShopButton.mVisible = FALSE;
        mGift.Set(0, 0);
        break;
    case 2:
        mGoodsTabs.SetVisible(FALSE);
        mClothesTabs.SetVisible(TRUE);
        mClothesTabs.Select(filterTab);
        mClothesList->GetOwned(mItems, &mItemCount, mClothesTabs.GetKind());
        mList.SetMessageFile(mContext->mCostumeMessages);
        mList.mMarkKind = InteractionListView::MARK_CLOTHES;
        mList.SetItems(mItems, mItemCount);
        if (gIslandState.GetUnknown44(10)) {
            mShopButton.mVisible = TRUE;
        } else {
            mShopButton.mVisible = FALSE;
        }
        mGift.Set(1, 0);
        break;
    case 3:
        mGoodsTabs.SetVisible(FALSE);
        mClothesTabs.SetVisible(FALSE);
        mInteriors->GetOwnedFrom8(mItems, &mItemCount);
        mList.SetMessageFile(mContext->mRoomMessages);
        mList.mMarkKind = InteractionListView::MARK_INTERIORS;
        mList.SetItems(mItems, mItemCount);
        if (gIslandState.GetUnknown44(11)) {
            mShopButton.mVisible = TRUE;
        } else {
            mShopButton.mVisible = FALSE;
        }
        mGift.Set(2, 0);
        break;
    }
}

// Shows the item touched: goods on an item model, clothes on the mannequin
void InteractionListPage::ShowItem(u16 id) {
    SpriteButton_SetDisabled(&mOkButton, mList.mItems[mList.mSelected]->mCount <= 0);
    switch (mGift.mKind) {
    case 0:
        mItemModel->ChangeItem(id);
        mItemModel->mVisible = TRUE;
        mItemModel->mMotion.mHeld = TRUE;
        mMannequin->SetVisible(FALSE);
        mGift.Set(0, id);
        break;
    case 1:
        DressMannequin(id);
        mMannequin->SetVisible(TRUE);
        mItemModel->mVisible = FALSE;
        mGift.Set(1, id);
        break;
    case 2:
        mItemModel->mVisible = FALSE;
        mMannequin->SetVisible(FALSE);
        mGift.Set(2, id);
        break;
    }
}

void InteractionListPage::DressMannequin(u16 clothes) {
    ModelResources_ReleaseModel(gModelResources, 12);
    ArchiveManager_Unmount(&gArchiveManager, "3MM");
    mMannequin->SetArchive("3MM", clothes, MiiData_GetSex(mContext->mCharacter));
    ArchiveManager_MountCompressed(&gArchiveManager, "3MM", mMannequin->mArchivePath, TRUE);
    ModelResources_SetModel(gModelResources, 12, mMannequin->mModelPath);
    mMannequin->MakeModel(12, 0);
    mMannequin->SetPaletteColors(NFL_GetFavoriteColor(MiiData_GetFavoriteColor(mContext->mCharacter)), 0x5FBE);
    mMannequin->SetAnimFlags(TRUE, TRUE);
}

// Puts the mannequin where the screen point shows, turned a little and sized by its distance from the camera
void InteractionListPage::PlaceMannequin() {
    VecFx32 position;
    ProjectTouchBetween(&sMannequinScreenPoint, &position, 0x3000, 0x4000);
    fx32 distance = GetCameraDistanceScale(&position);
    MtxFx33 rotation;
    MakeFacingMatrixY(&rotation, -0x1F3, 0xFE1);
    MI_Copy36B(&rotation, &mMannequin->mAnim.mRotation);
    fx32 scale = FX_Mul(distance, 0xF33);
    SetBodyPosition(mMannequin, position);
    SetBodyScaleX(FX_Mul(scale, gMannequinBodyScale.x), mMannequin);
    SetBodyScaleY(FX_Mul(scale, gMannequinBodyScale.y), mMannequin);
    SetBodyScaleZ(FX_Mul(scale, gMannequinBodyScale.z), mMannequin);
    mMannequin->mHeadScale.x = FX_Mul(scale, gMannequinHeadScale.x);
    mMannequin->mHeadScale.y = FX_Mul(scale, gMannequinHeadScale.y);
    mMannequin->mHeadScale.z = FX_Mul(scale, gMannequinHeadScale.z);
}

void InteractionListPage::PlaceItemModel() {
    Camera_UpdateEye(&gCamera);
    VecFx32 position;
    ProjectTouchBetween(&sItemScreenPoint, &position, 0x3000, 0x4000);
    mItemModel->SetPosition(position);
}

void InteractionListPage::GetGift(InteractionGift *gift) {
    gift->Set(mGift.mKind, mGift.mItem.InventoryItem::mId);
}

void InteractionKeyboardPage::Init(InteractionContext *context, int *charOffset) {
    mNextState = STATE_NONE;
    mState = STATE_NONE;
    mPurpose = 0;
    mContext = context;
    MI_CpuClear16(mText, sizeof(mText));
    MI_CpuClear16(mInitialText, sizeof(mInitialText));
    mLength = mMaxLength = 0;

    mCharBox.InitText(&gFonts[0].mFont, 0x1000, 32, 2, *charOffset, -1, 0, 0, 0, 15, NULL, 2, NNS_G2D_CHARA_COLORMODE_16);
    ObjCharBox *box = &mCharBox;
    box->mColor = 8;
    mCharBox.SetPositionFromVec(18 * FX32_ONE, 38 * FX32_ONE);
    const int vramMode = mCharBox.mVramMode;
    const int tileCount = box->mCanvas.areaWidth * box->mCanvas.areaHeight;
    *charOffset += ((tileCount - 1) >> vramMode) + 1;

    mTitle.InitObjForMessage(mContext->mMiiTouchMessages, 183, &gFonts[0].mFont, 0x1000, *charOffset, 0, 1, 0, 0, 15, NULL);
    mTitle.mMessageFile = mContext->mMiiTouchMessages;
    mTitle.SetPositionFromVec((128 - mTitle.mCanvas.areaWidth * 8 / 2) << FX32_SHIFT,
                             (15 - mTitle.mCanvas.areaHeight * 8 / 2) << FX32_SHIFT);
    mTitle.mSprite.mOverwritePalette = 0;
    mTitle.mHAlign = mTitle.mMessageFile->GetAlignment(mTitle.mMessage);
    *charOffset += mTitle.GetCharCount();
}

void InteractionKeyboardPage::Update() {
    mState = mNextState;
    switch (mState) {
    case STATE_OPEN:
        Open();
        return;
    case STATE_TYPING:
        Type();
        return;
    case STATE_CLOSING:
        mNextState = STATE_DONE;
        return;
    case STATE_DONE:
        MI_CpuClear16(mInitialText, sizeof(mInitialText));
        mNextState = STATE_NONE;
        return;
    }
}

static const ScreenPoint sKeyboardEntryPositions[4] = {{65, 38}, {18, 38}, {91, 38}, {78, 38}};
static const u32 sKeyboardEntryTitles[8] = {183, 183, 183, 183, 184, 185, 186, 187};
static char sKeyboardArchiveName[] = "KBD";

void InteractionKeyboardPage::Open() {
    s16 layout;
    switch (mPurpose) {
    case PURPOSE_EDIT_MOTTO:
    case PURPOSE_TEACH_MOTTO:
    case PURPOSE_EDIT_MOTTO_FROM_OPTIONS:
    case 3:
        wcscpy(mInitialText, mContext->mCharacter->mMotto);
        mMaxLength = 16;
        layout = 1;
        break;
    case PURPOSE_TEACH_HAPPY_MOTTO:
        wcscpy(mInitialText, mContext->mCharacter->mMottos[0]);
        mMaxLength = 8;
        layout = 3;
        break;
    case PURPOSE_TEACH_ANGRY_MOTTO:
        wcscpy(mInitialText, mContext->mCharacter->mMottos[1]);
        mMaxLength = 8;
        layout = 3;
        break;
    case PURPOSE_TEACH_SAD_MOTTO:
        wcscpy(mInitialText, mContext->mCharacter->mMottos[2]);
        mMaxLength = 8;
        layout = 3;
        break;
    case PURPOSE_TEACH_WORRIED_MOTTO:
        wcscpy(mInitialText, mContext->mCharacter->mMottos[3]);
        mMaxLength = 8;
        layout = 3;
        break;
    }

    MI_CpuClear16(mText, sizeof(mText));
    mLength = 0;
    ShowText(mInitialText);
    mKeyboard.SetArchiveName(sKeyboardArchiveName);
    mKeyboard.InitBg(0x100, 0);
    mKeyboard.SetMode(0, FALSE);
    mKeyboard.InitObj(3, mContext->mCommonMessages, mObjCharOffset, 0x14000, layout, 13);
    mKeyboard.SetButtonSounds(0, 1, 1, 0, 10);
    mKeyboard.SetButtonSounds(1, 1, 1, 0, 12);
    KeyboardButton *keyboardButtons = mKeyboard.mButtons;
    keyboardButtons[1].SetVisible(FALSE);
    mKeyboard.EnableTabs();

    int cursor = wcslen(mInitialText) * 13;
    mKeyboard.mLayoutSprite.mPosition.x += MATH_CLAMP(cursor, 0, (mMaxLength - 1) * 13) << FX32_SHIFT;
    wchar_t speech[65];
    wcscpy(speech, mText);
    RemoveSpeechSymbols(speech);
    if (CountSyllables(speech) < 1) {
        mKeyboard.mButtons[0].SetVisible(FALSE);
    } else {
        mKeyboard.mButtons[0].SetVisible(TRUE);
    }

    ScreenPoint textPosition = sKeyboardEntryPositions[layout];
    mCharBox.SetPositionFromVec(textPosition.x << FX32_SHIFT, textPosition.y << FX32_SHIFT);
    mContext->mSpeechWindow->Hide();
    mNextState = STATE_TYPING;
    mTitle.mSprite.mVisible = TRUE;
    mTitle.mMessage = sKeyboardEntryTitles[mPurpose];
    NNS_G2dCharCanvasClear(&mTitle.mCanvas, 0);
    mTitle.DrawAll();

    Sprite_Init(&mSpeechPreviewButton, 3, 12, 0x80, 0x60, TRUE);
    SpriteButton_SetSequences(&mSpeechPreviewButton, 12, 13);
    mSpeechPreviewButton.SetPosition(Sprite::MakeVec(236 << FX32_SHIFT, 44 << FX32_SHIFT));
    SpriteButton_SetTouchRect(&mSpeechPreviewButton, 16, 16);
    SpriteButton_Reset(&mSpeechPreviewButton);
    SpriteButton_SetKind(&mSpeechPreviewButton, 4);
    mSpeechPreviewButton.mSoundSeqArc = 1;
    mSpeechPreviewButton.mSounds.mSounds[2] = 0;
    mSpeechPreviewButton.mOverwritePalette = 0;

    Sprite_Init(&mCancelButton, 3, 10, 0x80, 0x60, TRUE);
    SpriteButton_SetSequences(&mCancelButton, 10, 11);
    mCancelButton.SetPosition(Sprite::MakeVec(242 << FX32_SHIFT, 13 << FX32_SHIFT));
    SpriteButton_SetTouchRect(&mCancelButton, 24, 22);
    SpriteButton_Reset(&mCancelButton);
    SpriteButton_SetKind(&mCancelButton, 4);
    mCancelButton.mSoundSeqArc = 1;
    mCancelButton.mSounds.mSounds[2] = 0;
    mCancelButton.mSounds.mSounds[0] = 12;
    mCancelButton.mOverwritePalette = 0;
}

static inline KeyboardButton *GetKeyboardButton(SoftKeyboard &keyboard, int index) {
    return &keyboard.mButtons[index];
}

extern "C" u16 KeyboardCore_GetChar();

void InteractionKeyboardPage::Type() {
    enum Key {
        KEY_DAKUTEN = 7,
        KEY_BACKSPACE = 8,
        KEY_HANDAKUTEN = 9,
        KEY_NEWLINE = 10,
        KEY_SMALL_KANA = 11,
    };
    BOOL textChanged = FALSE;
    mKeyboard.Update(0, gTouchInput.mTp);
    if (gTouchInput.mTp.touch || gTouchInput.mReleased || !gPadInput.mActive) {
        mKeyboard.TransferCharData();
    }
    if (gTouchInput.mTouched) {
        ScreenPoint point = gTouchInput.mPoint;
        if (!mKeyboard.mButtons[0].Contains(point) && !GetKeyboardButton(mKeyboard, 1)->Contains(point)) {
            u16 key = KeyboardCore_GetChar();
            if (key >= L' ') {
                if (mLength < mMaxLength) {
                    mText[mLength] = key;
                    int x = mLength * 13 + 5;
                    const NNSG2dFont *font = mCharBox.mFont;
                    const NNSG2dCharWidths *widths = NNS_G2dFontGetCharWidths(font, key);
                    mCharBox.mCharX = x - (widths->charWidth >> 1);
                    mCharBox.SetChar(key);
                    mCharBox.Redraw();
                    mLength++;
                    textChanged = TRUE;
                    if (mLength < mMaxLength) {
                        mKeyboard.mLayoutSprite.mPosition.x += 13 * FX32_ONE;
                    }
                }
            } else if (key == KEY_BACKSPACE) {
                if (mLength > 0) {
                    if (mLength < mMaxLength) {
                        mKeyboard.mLayoutSprite.mPosition.x -= 13 * FX32_ONE;
                    }
                    mLength--;
                    mText[mLength] = 0;
                    wchar_t text[17];
                    wcscpy(text, mText);
                    ShowText(text);
                    textChanged = TRUE;
                }
            } else if (key == KEY_NEWLINE) {
            } else if (key == KEY_DAKUTEN) {
                int last = mLength - 1;
                if (last < 0) {
                    return;
                }
                u16 kana = mText[last];
                BOOL changed = FALSE;
                if (kana == 0x304B || kana == 0x304D || kana == 0x304F || kana == 0x3051 || kana == 0x3053 || kana == 0x30AB ||
                    kana == 0x30AD || kana == 0x30AF || kana == 0x30B1 || kana == 0x30B3 || kana == 0x3055 || kana == 0x3057 ||
                    kana == 0x3059 || kana == 0x305B || kana == 0x305D || kana == 0x30B5 || kana == 0x30B7 || kana == 0x30B9 ||
                    kana == 0x30BB || kana == 0x30BD || kana == 0x305F || kana == 0x3061 || kana == 0x3064 || kana == 0x3066 ||
                    kana == 0x3068 || kana == 0x30BF || kana == 0x30C1 || kana == 0x30C4 || kana == 0x30C6 || kana == 0x30C8 ||
                    kana == 0x306F || kana == 0x3072 || kana == 0x3075 || kana == 0x3078 || kana == 0x307B || kana == 0x30CF ||
                    kana == 0x30D2 || kana == 0x30D5 || kana == 0x30D8 || kana == 0x30DB) {
                    mText[last] = kana + 1;
                    changed = TRUE;
                } else if (kana == 0x304C || kana == 0x304E || kana == 0x3050 || kana == 0x3052 || kana == 0x3054 ||
                           kana == 0x30AC || kana == 0x30AE || kana == 0x30B0 || kana == 0x30B2 || kana == 0x30B4 ||
                           kana == 0x3056 || kana == 0x3058 || kana == 0x305A || kana == 0x305C || kana == 0x305E ||
                           kana == 0x30B6 || kana == 0x30B8 || kana == 0x30BA || kana == 0x30BC || kana == 0x30BE ||
                           kana == 0x3060 || kana == 0x3062 || kana == 0x3065 || kana == 0x3067 || kana == 0x3069 ||
                           kana == 0x30C0 || kana == 0x30C2 || kana == 0x30C5 || kana == 0x30C7 || kana == 0x30C9 ||
                           kana == 0x3070 || kana == 0x3073 || kana == 0x3076 || kana == 0x3079 || kana == 0x307C ||
                           kana == 0x30D0 || kana == 0x30D3 || kana == 0x30D6 || kana == 0x30D9 || kana == 0x30DC) {
                    mText[last] = kana - 1;
                    changed = TRUE;
                } else if (kana == 0x30A6) {
                    mText[last] = 0x30F4;
                    changed = TRUE;
                } else if (kana == 0x30F4) {
                    mText[last] = 0x30A6;
                    changed = TRUE;
                }
                if (changed) {
                    wchar_t text[17];
                    wcscpy(text, mText);
                    ShowText(text);
                    textChanged = TRUE;
                }
            } else if (key == KEY_HANDAKUTEN) {
                int last = mLength - 1;
                if (last < 0) {
                    return;
                }
                u16 kana = mText[last];
                BOOL changed = FALSE;
                if (kana == 0x306F || kana == 0x3072 || kana == 0x3075 || kana == 0x3078 || kana == 0x307B || kana == 0x30CF ||
                    kana == 0x30D2 || kana == 0x30D5 || kana == 0x30D8 || kana == 0x30DB) {
                    mText[last] = kana + 2;
                    changed = TRUE;
                } else if (kana == 0x3071 || kana == 0x3074 || kana == 0x3077 || kana == 0x307A || kana == 0x307D ||
                           kana == 0x30D1 || kana == 0x30D4 || kana == 0x30D7 || kana == 0x30DA || kana == 0x30DD) {
                    mText[last] = kana - 2;
                    changed = TRUE;
                }
                if (changed) {
                    wchar_t text[17];
                    wcscpy(text, mText);
                    ShowText(text);
                    textChanged = TRUE;
                }
            } else if (key == KEY_SMALL_KANA) {
                int last = mLength - 1;
                if (last < 0) {
                    return;
                }
                u16 kana = mText[last];
                BOOL changed = FALSE;
                if (kana == 0x3042 || kana == 0x3044 || kana == 0x3046 || kana == 0x3048 || kana == 0x304A || kana == 0x30A2 ||
                    kana == 0x30A4 || kana == 0x30A6 || kana == 0x30A8 || kana == 0x30AA || kana == 0x3064 || kana == 0x30C4 ||
                    kana == 0x3084 || kana == 0x30E4 || kana == 0x3086 || kana == 0x30E6 || kana == 0x3088 || kana == 0x30E8 ||
                    kana == 0x308F || kana == 0x30EF) {
                    mText[last] = kana - 1;
                    changed = TRUE;
                } else if (kana == 0x3041 || kana == 0x3043 || kana == 0x3045 || kana == 0x3047 || kana == 0x3049 ||
                           kana == 0x30A1 || kana == 0x30A3 || kana == 0x30A5 || kana == 0x30A7 || kana == 0x30A9 ||
                           kana == 0x3063 || kana == 0x30C3 || kana == 0x3083 || kana == 0x30E3 || kana == 0x3085 ||
                           kana == 0x30E5 || kana == 0x3087 || kana == 0x30E7 || kana == 0x308E || kana == 0x30EE) {
                    mText[last] = kana + 1;
                    changed = TRUE;
                } else if (kana == 0x30F5) {
                    mText[last] = 0x30AB;
                    changed = TRUE;
                } else if (kana == 0x30AB) {
                    mText[last] = 0x30F5;
                    changed = TRUE;
                } else if (kana == 0x30F6) {
                    mText[last] = 0x30B1;
                    changed = TRUE;
                } else if (kana == 0x30B1) {
                    mText[last] = 0x30F6;
                    changed = TRUE;
                }
                if (changed) {
                    wchar_t text[17];
                    wcscpy(text, mText);
                    ShowText(text);
                    textChanged = TRUE;
                }
            }
        }
    }
    if (mKeyboard.mButtons[0].Update()) {
        mResult = 0;
        mNextState = STATE_CLOSING;
    } else if (GetKeyboardButton(mKeyboard, 1)->Update()) {
        mResult = 1;
        mNextState = STATE_CLOSING;
    }
    if (textChanged) {
        wchar_t speech[65];
        MI_CpuClear16(speech, sizeof(speech));
        wcscpy(speech, mText);
        MakeSpeechText(speech, speech, sizeof(speech));
        RemoveSpeechSymbols(speech);
        if (CountSyllables(speech) < 1) {
            mKeyboard.mButtons[0].SetVisible(FALSE);
        } else {
            mKeyboard.mButtons[0].SetVisible(TRUE);
        }
    }
    if (SpriteButton_Update(&mSpeechPreviewButton)) {
        wchar_t speech[65];
        wcscpy(speech, mText);
        MakeSpeechText(speech, speech, sizeof(speech));
        mContext->mTtsPlayer->Speak(reinterpret_cast<const u16 *>(speech), 0);
        mContext->mCharacter->SetFace(8);
    }
    if (!mActive) {
        return;
    }
    if (SpriteButton_Update(&mCancelButton)) {
        mResult = 1;
        mNextState = STATE_CLOSING;
    }
}

void InteractionKeyboardPage::ShowText(const wchar_t *text) {
    MI_CpuClear16(mText, sizeof(mText));
    mLength = 0;
    NNS_G2dCharCanvasClear(&mCharBox.mCanvas, 0);
    while (mLength < 16) {
        u16 character = text[mLength];
        if (character == 0) {
            return;
        }
        mText[mLength] = character;
        int x = mLength * 13 + 5;
        const NNSG2dFont *font = mCharBox.mFont;
        mCharBox.mCharX = x - (NNS_G2dFontGetCharWidths(font, character)->charWidth >> 1);
        mCharBox.SetChar(character);
        mCharBox.Redraw();
        mCharBox.Transfer();
        mLength++;
    }
}

void InteractionKeyboardPage::Draw() {
    if (static_cast<u32>(mState - STATE_TYPING) > STATE_CLOSING - STATE_TYPING) {
        return;
    }
    mKeyboard.Draw();
    mCharBox.Draw();
    mTitle.Draw();
    SpriteButton_Draw(&mSpeechPreviewButton);
    SpriteButton_Draw(&mCancelButton);
}

// --- Page 9 (pages+0x214B0) ---------------------------------------------------------------------------------------

void InteractionOptionPage::Update() {
    mState = mNextState;
    switch (mState) {
    case STATE_OPEN:
        UpdateOpen();
        return;
    case STATE_OVERVIEW:
        UpdateOverview();
        return;
    case STATE_CHOOSE_ACTIVITIES:
        UpdateChooseActivity();
        return;
    case STATE_CHOOSE_GOODS:
        UpdateChooseGoods();
        return;
    case STATE_CHANGE_ROOM:
        UpdateChangeRoom();
        return;
    case STATE_CLOSE_FROM_OVERVIEW:
        CloseFromOverview();
        return;
    case STATE_FADE_OUT: {
        mFrames++;
        int brightness = MATH_CLAMP(mFrames * 2, 0, 16);
        ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F00, brightness);
        if (mFrames >= 8) {
            ShowPanel(mNextPanel);
            mNextState = STATE_FADE_IN;
            mFrames = 0;
        }
        return;
    }
    case STATE_FADE_IN: {
        mFrames++;
        int brightness = MATH_CLAMP(mFrames * 2, 0, 16);
        ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F00, 16 - brightness);
        if (mFrames >= 8) {
            mNextState = mNextPanel;
            mFrames = 0;
        }
        return;
    }
    case STATE_WAIT_MESSAGES:
        UpdateWaitMessages();
        return;
    case STATE_CLOSE:
        mNextState = STATE_DONE;
        return;
    case STATE_DONE:
        return;
    }
}

void InteractionOptionPage::Draw() {
    mTitle.Draw();
    for (int i = 0; i < 4; i++) {
        Sprite_Draw(&mSpritesA[i]);
        mTextsA[i].Draw();
        SpriteButton_Draw(&mButtonsA[i]);
    }
    SpriteButton_Draw(&mBackButton);
    for (int i = 0; i < 6; i++) {
        Sprite_Draw(&mSpritesB[i]);
        mTextsB[i].Draw();
        SpriteButton_Draw(&mButtonsB[i]);
    }
    for (int i = 0; i < 8; i++) {
        Sprite_Draw(&mSpritesC[i]);
        mTextsC[i].Draw();
        SpriteButton_Draw(&mButtonsC[i]);
    }
}

// The goods of the third panel
static const int sOptionGoods[8] = {236, 241, 243, 242, 239, 240, 237, 238};

void InteractionOptionPage::UpdateOpen() {
    if (mResetCharacterOnOpen == 1) {
        mContext->mCharacter->SetState(0);
    }

    for (int i = 0; i < 4; i++) {
        if (mDoneA[i]) {
            mButtonsA[i].SetDone(TRUE);
            mTextsA[i].mColor = 9;
        }
    }
    for (int i = 0; i < 6; i++) {
        if (mDoneB[i]) {
            mButtonsB[i].SetDone(TRUE);
            mTextsB[i].mColor = 9;
        }
    }
    for (int i = 0; i < 8; i++) {
        if (mDoneC[i]) {
            mButtonsC[i].SetDone(TRUE);
            mTextsC[i].mColor = 9;
        }
    }

    mTitle.mSprite.mVisible = TRUE;
    mTitle.mMessage = 137;
    NNS_G2dCharCanvasClear(&mTitle.mCanvas, 0);
    mTitle.DrawAll();
    mBackButton.mVisible = FALSE;
    for (int i = 0; i < 4; i++) {
        mButtonsA[i].mVisible = TRUE;
        mTextsA[i].mSprite.mVisible = TRUE;
        NNS_G2dCharCanvasClear(&mTextsA[i].mCanvas, 0);
        mTextsA[i].DrawAll();
        mSpritesA[i].mVisible = mDoneA[i] != FALSE;
    }
    for (int i = 0; i < 6; i++) {
        mButtonsB[i].mVisible = FALSE;
        mTextsB[i].mSprite.mVisible = FALSE;
        NNS_G2dCharCanvasClear(&mTextsB[i].mCanvas, 0);
        mTextsB[i].DrawAll();
        mSpritesB[i].mVisible = FALSE;
    }
    for (int i = 0; i < 8; i++) {
        mButtonsC[i].mVisible = FALSE;
        mTextsC[i].mSprite.mVisible = FALSE;
        NNS_G2dCharCanvasClear(&mTextsC[i].mCanvas, 0);
        mTextsC[i].DrawAll();
        mSpritesC[i].mVisible = FALSE;
    }

    if (GetGameFlags(0x10)) {
        mNextState = STATE_OVERVIEW;
        mFrames = 0;
    } else {
        SetGameFlags(0x10, TRUE);
        mContext->mMessageSequence->mReturnState = STATE_OVERVIEW;
        mNextState = STATE_WAIT_MESSAGES;
        mFrames = 0;
        mContext->mMessageSequence->mEntry = 14;
        mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
    }
}

void InteractionOptionPage::UpdateOverview() {
    int chosen = -1;
    for (int i = 0; i < 4; i++) {
        if (mActive && SpriteButton_Update(&mButtonsA[i])) {
            chosen = i;
        }
    }
    switch (chosen) {
    case 0:
        if (GetGameFlags(0x20)) {
            mNextState = STATE_FADE_OUT;
            mFrames = 0;
            mNextPanel = STATE_CHOOSE_ACTIVITIES;
        } else {
            SetGameFlags(0x20, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_FADE_OUT;
            mNextPanel = STATE_CHOOSE_ACTIVITIES;
            mNextState = STATE_WAIT_MESSAGES;
            mFrames = 0;
            mContext->mMessageSequence->mEntry = 15;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        }
        return;
    case 1:
        if (GetGameFlags(0x40)) {
            mNextState = STATE_FADE_OUT;
            mFrames = 0;
            mNextPanel = STATE_CHOOSE_GOODS;
        } else {
            SetGameFlags(0x40, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_FADE_OUT;
            mNextPanel = STATE_CHOOSE_GOODS;
            mNextState = STATE_WAIT_MESSAGES;
            mFrames = 0;
            mContext->mMessageSequence->mEntry = 16;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        }
        return;
    case 2:
        if (GetGameFlags(0x80)) {
            mNextState = STATE_CHANGE_ROOM;
            mFrames = 0;
        } else {
            SetGameFlags(0x80, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_CHANGE_ROOM;
            mNextState = STATE_WAIT_MESSAGES;
            mFrames = 0;
            mContext->mMessageSequence->mEntry = 17;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        }
        return;
    case 3:
        if (GetGameFlags(0x100)) {
            mNextState = STATE_CLOSE_FROM_OVERVIEW;
            mFrames = 0;
        } else {
            SetGameFlags(0x100, TRUE);
            mContext->mMessageSequence->mReturnState = STATE_CLOSE_FROM_OVERVIEW;
            mNextState = STATE_WAIT_MESSAGES;
            mFrames = 0;
            mContext->mMessageSequence->mEntry = 18;
            mContext->mMessageSequence->mState = InteractionMessageSequence::STATE_START;
        }
        return;
    }
}

void InteractionOptionPage::UpdateChooseActivity() {
    if (SpriteButton_Update(&mBackButton)) {
        mNextState = 7;
        mFrames = 0;
        mNextPanel = 2;
    }
    int chosen = -1;
    for (int i = 0; i < 6; i++) {
        if (SpriteButton_Update(&mButtonsB[i])) {
            chosen = i;
        }
    }
    if (chosen == -1) {
        return;
    }
    mResult = 0;
    mGift.Set(3, chosen);
    mNextState = 10;
    mFrames = 0;
}

void InteractionOptionPage::UpdateChooseGoods() {
    if (SpriteButton_Update(&mBackButton)) {
        mNextState = 7;
        mFrames = 0;
        mNextPanel = 2;
    }
    int chosen = -1;
    for (int i = 0; i < 8; i++) {
        if (SpriteButton_Update(&mButtonsC[i])) {
            chosen = i;
        }
    }
    if (chosen == -1) {
        return;
    }
    mResult = 1;
    mGift.Set(0, sOptionGoods[chosen]);
    mNextState = 10;
    mFrames = 0;
}

void InteractionOptionPage::UpdateChangeRoom() {
    InteractionCharacter *character = mContext->mCharacter;
    int interior = character->mInterior;
    character->mOwnedInteriors[interior >> 5] |= 1 << (interior & 31);
    MI_CpuFill8(&gSceneScratch, 0, 100);
    InteractionScratch *scratch = &gSceneScratch;
    scratch->mUnknown00 = 0;
    for (int i = 0; i < 5; i++) {
        scratch->mMenuAvailable[i] = mContext->mMenuAvailable[i];
    }
    gSceneMemory.mCharacters[0] = mContext->mCharacter->mIndex;
    gSceneManager.RequestScene(0x38);
}

void InteractionOptionPage::CloseFromOverview() {
    mResult = 3;
    mNextState = 10;
    mFrames = 0;
}

void InteractionOptionPage::UpdateWaitMessages() {
    InteractionMessageSequence *sequence = mContext->mMessageSequence;
    if (sequence->mLastState == InteractionMessageSequence::STATE_DONE) {
        mNextState = sequence->mReturnState;
        mFrames = 0;
    }
}

void InteractionOptionPage::ShowPanel(int panel) {
    switch (panel) {
    case STATE_OVERVIEW:
        mTitle.mMessage = 137;
        NNS_G2dCharCanvasClear(&mTitle.mCanvas, 0);
        mTitle.DrawAll();
        for (int i = 0; i < 4; i++) {
            mButtonsA[i].mVisible = TRUE;
            mTextsA[i].mSprite.mVisible = TRUE;
            mSpritesA[i].mVisible = mDoneA[i] != FALSE;
        }
        for (int i = 0; i < 6; i++) {
            mButtonsB[i].mVisible = FALSE;
            mTextsB[i].mSprite.mVisible = FALSE;
            mSpritesB[i].mVisible = FALSE;
        }
        for (int i = 0; i < 8; i++) {
            mButtonsC[i].mVisible = FALSE;
            mTextsC[i].mSprite.mVisible = FALSE;
            mSpritesC[i].mVisible = FALSE;
        }
        mBackButton.mVisible = FALSE;
        return;
    case STATE_CHOOSE_ACTIVITIES:
        mTitle.mMessage = 142;
        NNS_G2dCharCanvasClear(&mTitle.mCanvas, 0);
        mTitle.DrawAll();
        mBackButton.mVisible = TRUE;
        for (int i = 0; i < 4; i++) {
            mButtonsA[i].mVisible = FALSE;
            mTextsA[i].mSprite.mVisible = FALSE;
            mSpritesA[i].mVisible = FALSE;
        }
        for (int i = 0; i < 6; i++) {
            mButtonsB[i].mVisible = TRUE;
            mTextsB[i].mSprite.mVisible = TRUE;
            mSpritesB[i].mVisible = mDoneB[i] != FALSE;
        }
        return;
    case STATE_CHOOSE_GOODS:
        mNextState = STATE_CHOOSE_GOODS;
        mTitle.mMessage = 156;
        NNS_G2dCharCanvasClear(&mTitle.mCanvas, 0);
        mTitle.DrawAll();
        mBackButton.mVisible = TRUE;
        for (int i = 0; i < 4; i++) {
            mButtonsA[i].mVisible = FALSE;
            mTextsA[i].mSprite.mVisible = FALSE;
            mSpritesA[i].mVisible = FALSE;
        }
        for (int i = 0; i < 8; i++) {
            mButtonsC[i].mVisible = TRUE;
            mTextsC[i].mSprite.mVisible = TRUE;
            mSpritesC[i].mVisible = mDoneC[i] != FALSE;
        }
        return;
    case STATE_CLOSE:
        return;
    }
}

// The goods of the third panel the marks are of
static const int sOptionDoneGoods[8] = {236, 241, 243, 242, 239, 240, 237, 238};

// Marks what the character has done
void InteractionOptionPage::UpdateDone() {
    InteractionCharacter *character = mContext->mCharacter;
    int count = 0;
    for (int i = 0; i < 6; i++) {
        if ((character->mUnknown299 >> (i & 31)) & 1) {
            mDoneB[i] = TRUE;
            count++;
        }
    }
    if (count >= 6) {
        mDoneA[0] = TRUE;
    }
    int had = 0;
    for (int i = 0; i < 8; i++) {
        int item = sOptionDoneGoods[i];
        if ((character->mReceivedGoods.m[item >> 5] >> (item & 31)) & 1) {
            mDoneC[i] = TRUE;
            had++;
        }
    }
    if (had >= 8) {
        mDoneA[1] = TRUE;
    }
    BOOL all = TRUE;
    for (int i = 0; i < 78; i++) {
        if (!(character->mOwnedInteriors[i >> 5] & (1 << (i & 31))) && gInteriorTable[i].mKind == 13) {
            all = FALSE;
            break;
        }
    }
    if (all) {
        mDoneA[2] = TRUE;
    }
    if ((wcslen(character->mMotto) != 0 ? TRUE : FALSE)) {
        mDoneA[3] = TRUE;
    }
}

BOOL InteractionOptionPage::IsAllDone() {
    BOOL all = TRUE;
    for (int i = 0; i < 4; i++) {
        if (!mDoneA[i]) {
            all = FALSE;
        }
    }
    return all;
}

void InteractionButton::SetSequences(u16 sequence, u16 pressedSequence, u16 doneSequence) {
    mSequence = sequence;
    mPressedSequence = pressedSequence;
    mDoneSequence = doneSequence;
    Sprite_SetSequence(this, mSequence, TRUE);
}

// A button marked done shows its done sequence
void InteractionButton::SetDone(BOOL done) {
    SpriteButton_Reset(this);
    if (done) {
        Sprite_SetSequence(this, mDoneSequence, TRUE);
    } else {
        Sprite_SetSequence(this, mSequence, TRUE);
    }
    mUnknownB8 = done;
}

// --- The list page's tabs ------------------------------------------------------------------------------------------

static const u16 sListTabSequences[InteractionListTabs::TAB_COUNT] = {41, 47, 43, 45};

static const ScreenPoint sLevelMeterPosition = {151, 33};

static const u16 sListTabPressedSequences[InteractionListTabs::TAB_COUNT] = {42, 48, 44, 46};

static const ScreenPoint sListTabPositions[InteractionListTabs::TAB_COUNT] = {{23, 13}, {158, 13}, {68, 13}, {113, 13}};

void InteractionListTabs::Init(int resource) {
    mPressed = 0;
    mSelected = 0;
    for (int i = 0; i < TAB_COUNT; i++) {
        Sprite_Init(&mTabs[i], resource, sListTabSequences[i], 128, 96, TRUE);
        SpriteButton_SetSequences(&mTabs[i], sListTabSequences[i], sListTabPressedSequences[i]);
        mTabs[i].SetPositionFromVec(sListTabPositions[i].x << FX32_SHIFT, sListTabPositions[i].y << FX32_SHIFT);
        SpriteButton_SetTouchRect(&mTabs[i], 44, 22);
        SpriteButton_Reset(&mTabs[i]);
        SpriteButton_SetKind(&mTabs[i], 3);
        mTabs[i].mOverwritePalette = 1;
        mTabs[i].mSoundSeqArc = 1;
        mTabs[i].mSounds.mSounds[0] = 3;
    }
    SetVisible(FALSE);
}

// A list's tab is there when the player owns some of it or the island has the shop that sells it
void InteractionListTabs::UpdateAvailable(InteractionContext *context) {
    u8 built = gIslandState.GetUnknown44(3);
    BOOL owned = context->mInventory->HasAnyOwnedKind1();
    mAvailable[0] = owned | (built != 0);
    u8 level = gGameData.mUnknownB2[0];
    owned = context->mInventory->HasAnyOwnedKind3();
    mAvailable[1] = owned | (level >= 5);
    built = gIslandState.GetUnknown44(10);
    owned = context->mClothesList->HasAnyOwned();
    mAvailable[2] = owned | (built != 0);
    built = gIslandState.GetUnknown44(11);
    owned = context->mInteriors->HasAnyOwned();
    mAvailable[3] = owned | (built != 0);
}

void InteractionListTabs::Update() {
    mPressed = 0;
    if (SpriteButton_Update(&mTabs[0])) {
        mPressed = 1 << 0;
        SpriteButton_SetSelected(&mTabs[mSelected], FALSE);
        mSelected = 0;
    } else if (SpriteButton_Update(&mTabs[1])) {
        mPressed = 1 << 1;
        SpriteButton_SetSelected(&mTabs[mSelected], FALSE);
        mSelected = 1;
    } else if (SpriteButton_Update(&mTabs[2])) {
        mPressed = 1 << 2;
        SpriteButton_SetSelected(&mTabs[mSelected], FALSE);
        mSelected = 2;
    } else if (SpriteButton_Update(&mTabs[3])) {
        mPressed = 1 << 3;
        SpriteButton_SetSelected(&mTabs[mSelected], FALSE);
        mSelected = 3;
    }
}

void InteractionListTabs::Draw() {
    for (int i = 0; i < TAB_COUNT; i++) {
        SpriteButton_Draw(&mTabs[i]);
    }
}

void InteractionListTabs::SetVisible(BOOL visible) {
    for (int i = 0; i < TAB_COUNT; i++) {
        mTabs[i].mVisible = visible & mAvailable[i];
    }
}

void InteractionListTabs::Select(int tab) {
    for (int i = 0; i < TAB_COUNT; i++) {
        SpriteButton_SetSelected(&mTabs[i], FALSE);
    }
    mSelected = tab;
    SpriteButton_SetSelected(&mTabs[tab], TRUE);
}

static const u16 sGoodsTabSequences[InteractionGoodsTabs::TAB_COUNT] = {37, 39, 20, 22};

static const u16 sGoodsTabPressedSequences[InteractionGoodsTabs::TAB_COUNT] = {38, 40, 21, 23};

static const ScreenPoint sGoodsTabPositions[InteractionGoodsTabs::TAB_COUNT] = {{32, 41}, {88, 41}, {144, 41}, {200, 41}};

static const u32 sGoodsTabFilters[InteractionGoodsTabs::TAB_COUNT] = {1, 2, 8, 16};

void InteractionGoodsTabs::Init(int resource) {
    for (int i = 0; i < TAB_COUNT; i++) {
        Sprite_Init(&mTabs[i], resource, sGoodsTabSequences[i], 128, 96, TRUE);
        SpriteButton_SetSequences(&mTabs[i], sGoodsTabSequences[i], sGoodsTabPressedSequences[i]);
        mTabs[i].SetPositionFromVec(sGoodsTabPositions[i].x << FX32_SHIFT, sGoodsTabPositions[i].y << FX32_SHIFT);
        SpriteButton_SetTouchRect(&mTabs[i], 52, 24);
        SpriteButton_Reset(&mTabs[i]);
        SpriteButton_SetKind(&mTabs[i], 3);
        mTabs[i].mOverwritePalette = 1;
        mTabs[i].mSoundSeqArc = 1;
        mTabs[i].mSounds.mSounds[0] = 3;
    }
    SetVisible(FALSE);
    Select(0);
}

void InteractionGoodsTabs::Update() {
    mPressed = -1;
    for (int i = 0; i < TAB_COUNT; i++) {
        if (SpriteButton_Update(&mTabs[i])) {
            SpriteButton_SetSelected(&mTabs[mSelected], FALSE);
            mSelected = i;
            mPressed = i;
        }
    }
}

void InteractionGoodsTabs::Draw() {
    for (int i = 0; i < TAB_COUNT; i++) {
        SpriteButton_Draw(&mTabs[i]);
    }
}

void InteractionGoodsTabs::SetVisible(BOOL visible) {
    for (int i = 0; i < TAB_COUNT; i++) {
        mTabs[i].mVisible = visible;
    }
}

void InteractionGoodsTabs::Select(int tab) {
    for (int i = 0; i < TAB_COUNT; i++) {
        SpriteButton_SetSelected(&mTabs[i], FALSE);
    }
    SpriteButton_SetSelected(&mTabs[tab], TRUE);
    mSelected = tab;
}

u32 InteractionGoodsTabs::GetFilter() {
    return sGoodsTabFilters[mSelected];
}

int InteractionGoodsTabs::FindTab(u32 filter) {
    int tab = 0;
    switch (filter & 0x1F) {
    case 1:
        tab = 0;
        break;
    case 2:
        tab = 1;
        break;
    case 8:
        tab = 2;
        break;
    case 16:
        tab = 3;
        break;
    }
    return tab;
}

static const u16 sClothesTabSequences[InteractionClothesTabs::TAB_COUNT] = {24, 26, 28, 30, 32};

static const u16 sClothesTabPressedSequences[InteractionClothesTabs::TAB_COUNT] = {25, 27, 29, 31, 33};

static const ScreenPoint sClothesTabPositions[InteractionClothesTabs::TAB_COUNT] = {
    {26, 41}, {72, 41}, {118, 41}, {164, 41}, {210, 41},
};

static const int sClothesTabKinds[InteractionClothesTabs::TAB_COUNT] = {0, 1, 2, 3, 4};

void InteractionClothesTabs::Init(int resource) {
    for (int i = 0; i < TAB_COUNT; i++) {
        Sprite_Init(&mTabs[i], resource, sClothesTabSequences[i], 128, 96, TRUE);
        SpriteButton_SetSequences(&mTabs[i], sClothesTabSequences[i], sClothesTabPressedSequences[i]);
        mTabs[i].SetPositionFromVec(sClothesTabPositions[i].x << FX32_SHIFT, sClothesTabPositions[i].y << FX32_SHIFT);
        SpriteButton_SetTouchRect(&mTabs[i], 42, 24);
        SpriteButton_Reset(&mTabs[i]);
        SpriteButton_SetKind(&mTabs[i], 3);
        mTabs[i].mOverwritePalette = 1;
        mTabs[i].mSoundSeqArc = 1;
        mTabs[i].mSounds.mSounds[0] = 3;
    }
    SetVisible(FALSE);
    Select(0);
}

void InteractionClothesTabs::Update() {
    mPressed = -1;
    for (int i = 0; i < TAB_COUNT; i++) {
        if (SpriteButton_Update(&mTabs[i])) {
            SpriteButton_SetSelected(&mTabs[mSelected], FALSE);
            mSelected = i;
            mPressed = i;
        }
    }
}

void InteractionClothesTabs::Draw() {
    for (int i = 0; i < TAB_COUNT; i++) {
        SpriteButton_Draw(&mTabs[i]);
    }
}

void InteractionClothesTabs::SetVisible(BOOL visible) {
    for (int i = 0; i < TAB_COUNT; i++) {
        mTabs[i].mVisible = visible;
    }
}

void InteractionClothesTabs::Select(int tab) {
    for (int i = 0; i < TAB_COUNT; i++) {
        SpriteButton_SetSelected(&mTabs[i], FALSE);
    }
    SpriteButton_SetSelected(&mTabs[tab], TRUE);
    mSelected = tab;
}

int InteractionClothesTabs::GetKind() {
    return sClothesTabKinds[mSelected];
}

int InteractionClothesTabs::FindTab(int kind) {
    int tab = 0;
    switch (kind) {
    case 0:
        tab = 0;
        break;
    case 1:
        tab = 1;
        break;
    case 2:
        tab = 2;
        break;
    case 3:
        tab = 3;
        break;
    case 4:
        tab = 4;
        break;
    }
    return tab;
}

// --- The scene's speech window (scene+0x163B0) ---------------------------------------------------------------------

void InteractionSpeechWindow::Update() {
    SpeechWindow::Update();
    if (mEnabled && gScreenControl.mUnknown44 == 0) {
        return;
    }
    Hide();
}

void InteractionSpeechWindow::Show(u32 message, int mode, int frames) {
    if (!mEnabled) {
        return;
    }
    if (gScreenControl.mUnknown44 != 0) {
        return;
    }
    SpeechWindow::Show(message, mode, frames);
}

// --- The scene's menu (scene+0x6947C) ------------------------------------------------------------------------------

// Each button's sequence, pressed sequence, place and touch rectangle in pixels and sound; the first button's
// values are written out in Init as well
static const u16 sMenuSequences[InteractionMenuBar::BUTTON_COUNT] = {4, 7, 2, 11, 9, 28, 0};

static const u16 sMenuPressedSequences[InteractionMenuBar::BUTTON_COUNT] = {6, 8, 3, 12, 10, 29, 1};

static const ScreenPoint sMenuPositions[InteractionMenuBar::BUTTON_COUNT] = {
    {18, 13}, {18, 109}, {18, 37}, {18, 85}, {18, 61}, {207, 13}, {242, 13},
};

static const ScreenPoint sMenuTouchSizes[InteractionMenuBar::BUTTON_COUNT] = {
    {32, 22}, {32, 22}, {32, 22}, {32, 22}, {32, 22}, {32, 22}, {24, 22},
};

static const int sMenuSounds[InteractionMenuBar::BUTTON_COUNT] = {10, 10, 10, 10, 10, 10, 12};

void InteractionCallButton::Reset() {
    SpriteButton_Reset(this);
    mCallState = CALL_NONE;
    mCallFrames = 0;
}

void InteractionCallButton::SetSequences(u16 sequence, u16 pressedSequence, u16 callSequence) {
    SpriteButton_SetSequences(this, sequence, pressedSequence);
    mCallSequence = callSequence;
}

void InteractionCallButton::StartCall() {
    if (!mVisible) {
        return;
    }
    mCallState = CALL_WAITING;
    mCallFrames = 0;
}

// Whether it was pressed; a touch stops the call
BOOL InteractionCallButton::Update() {
    BOOL pressed = SpriteButton_Update(this);
    BOOL selected = func_02031d00(this);
    if (pressed | selected) {
        mCallState = CALL_NONE;
    }
    return pressed;
}

void InteractionCallButton::UpdateCall() {
    switch (mCallState) {
    case CALL_NONE:
        break;
    case CALL_WAITING:
        if (++mCallFrames < 120) {
            break;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            break;
        }
        Sprite_SetSequence(this, mCallSequence, TRUE);
        gSoundManager.StartSeqArc(1, 10, 14);
        mCallState = CALL_CALLING;
        mCallFrames = 0;
        break;
    case CALL_CALLING:
        if (++mCallFrames < 160) {
            if (mCallFrames % 20 == 0 && (mCallFrames / 20) % 2 == 0) {
                gSoundManager.StartSeqArc(1, 10, 15);
            }
        } else if (mCallFrames >= 160) {
            Sprite_SetSequence(this, mSequence, TRUE);
            mCallState = CALL_NONE;
            mCallFrames = 0;
        }
        break;
    }
}

void InteractionCallButton::SetDisabled(BOOL disabled) {
    SpriteButton_SetDisabled(this, disabled);
    if (disabled) {
        mCallState = CALL_NONE;
    }
}

void InteractionButtonFlash::Update() {
    if (!mVisible) {
        return;
    }
    if (!mAnim.animCtrl.bActive) {
        mVisible = FALSE;
    }
}

void InteractionButtonFlash::Play() {
    if (mVisible) {
        return;
    }
    mVisible = TRUE;
    Sprite_SetPlaying(this, TRUE);
}

void InteractionMenuBar::Init(InteractionContext *context) {
    mUnknown000 = 0;
    mUnknown004 = 0;
    mTouchedButton = -1;
    mPressedButton = -1;
    mContext = context;
    mCharacter = context->mCharacter;
    mEnabled = FALSE;

    Sprite_Init(&mCallButton, 0, 4, 128, 96, TRUE);
    mCallButton.SetSequences(4, 6, 5);
    mCallButton.mTtsPlayer = mContext->mTtsPlayer;
    mCallButton.SetPositionFromVec(18 << FX32_SHIFT, 13 << FX32_SHIFT);
    SpriteButton_SetTouchRect(&mCallButton, 32, 22);
    mCallButton.Reset();
    SpriteButton_SetKind(&mCallButton, 4);
    mCallButton.mOverwritePalette = 1;
    mCallButton.mSoundSeqArc = 1;
    mCallButton.mSounds.mSounds[0] = 10;
    mCallButton.mSounds.mSounds[2] = 0;
    mButtonList[0] = &mCallButton;

    for (int i = 1; i < BUTTON_COUNT; i++) {
        Sprite_Init(&mButtons[i], 0, sMenuSequences[i], 128, 96, TRUE);
        SpriteButton_SetSequences(&mButtons[i], sMenuSequences[i], sMenuPressedSequences[i]);
        mButtons[i].SetPositionFromVec(sMenuPositions[i].x << FX32_SHIFT, sMenuPositions[i].y << FX32_SHIFT);
        SpriteButton_SetTouchRect(&mButtons[i], sMenuTouchSizes[i].x, sMenuTouchSizes[i].y);
        SpriteButton_Reset(&mButtons[i]);
        SpriteButton_SetKind(&mButtons[i], 4);
        mButtons[i].mOverwritePalette = 1;
        mButtons[i].mSoundSeqArc = 1;
        mButtons[i].mSounds.mSounds[0] = sMenuSounds[i];
        mButtons[i].mSounds.mSounds[2] = 0;
        mButtonList[i] = &mButtons[i];
    }
    for (int i = 0; i < 5; i++) {
        mButtonList[i]->mVisible = FALSE;
    }

    Sprite_Init(&mFlash, 0, 31, 128, 96, TRUE);
    mFlash.mOverwritePalette = 1;
    mFlash.mVisible = FALSE;
}

void InteractionMenuBar::Update() {
    mTouchedButton = -1;
    mPressedButton = -1;
    mFlash.Update();
    mCallButton.UpdateCall();
    if (mEnabled && SpriteButton_IsTouched(&mCallButton)) {
        mTouchedButton = 0;
    }
    if (mEnabled && mCallButton.Update()) {
        mPressedButton = 0;
    }
    for (int i = 1; i < BUTTON_COUNT; i++) {
        if (mEnabled && SpriteButton_IsTouched(mButtonList[i])) {
            mTouchedButton = i;
        }
        if (mEnabled && SpriteButton_Update(mButtonList[i])) {
            mPressedButton = i;
        }
    }
}

void InteractionMenuBar::SetEnabled(BOOL enabled) {
    if (enabled != mEnabled) {
        mEnabled = enabled;
    }
}

// Shows the buttons whose offer is there; coming back from scene 0x38 or 0x40, the first five are as that scene
// left them
void InteractionMenuBar::Refresh() {
    UpdateAvailable();
    if (gSceneManager.mPreviousSceneId == 0x38) {
        for (int i = 0; i < 5; i++) {
            mAvailable[i] = gSceneScratch.mMenuAvailable[i];
        }
    } else if (gSceneManager.mPreviousSceneId == 0x40) {
        for (int i = 0; i < 5; i++) {
            mAvailable[i] = gSceneScratch.mMenuAvailable[i];
        }
    }
    for (int i = 0; i < BUTTON_COUNT; i++) {
        mButtonList[i]->mVisible = mAvailable[i] ? TRUE : FALSE;
    }
}

void InteractionMenuBar::UpdateAvailable() {
    mAvailable[0] = mContext->mSceneId != 0x6C;
    mAvailable[1] = MATH_CountPopulation(mCharacter->mUnknown299) != 0;
    mAvailable[2] = mCharacter->CountOwnedClothes() > 1;
    mAvailable[3] = wcslen(mCharacter->mMotto) != 0;
    mAvailable[4] = mCharacter->CountOwnedInteriors() > 1;
    mAvailable[5] = TRUE;
    mAvailable[6] = TRUE;
}

void InteractionMenuBar::Draw() {
    Sprite_Draw(&mFlash);
    for (int i = 0; i < BUTTON_COUNT; i++) {
        SpriteButton_Draw(mButtonList[i]);
    }
}

void InteractionMenuBar::StartCall() {
    mCallButton.StartCall();
}

// Shows the button chosen and plays the flash over it
void InteractionMenuBar::Choose(int button) {
    SetButtonVisible(button, TRUE);
    ScreenPoint position = mButtonList[button]->GetPixelPosition();
    mFlash.SetPositionFromVec(position.x << FX32_SHIFT, position.y << FX32_SHIFT);
    mFlash.Play();
    gSoundManager.StartSeqArc(1, 10, 17);
}

void InteractionMenuBar::SetButtonVisible(int button, BOOL visible) {
    mButtonList[button]->mVisible = visible;
}

void InteractionMenuBar::SetVisible(BOOL visible) {
    for (int i = 0; i < BUTTON_COUNT; i++) {
        mButtonList[i]->mVisible = visible;
    }
}

void InteractionMenuBar::SetDisabled(BOOL disabled) {
    mCallButton.SetDisabled(disabled);
    for (int i = 1; i < BUTTON_COUNT; i++) {
        SpriteButton_SetDisabled(mButtonList[i], disabled);
    }
}

void InteractionMenuBar::SetLeftDisabled(BOOL disabled) {
    mCallButton.SetDisabled(disabled);
    for (int i = 1; i < 5; i++) {
        SpriteButton_SetDisabled(mButtonList[i], disabled);
    }
}

void InteractionMenuBar::SetRightDisabled(BOOL disabled) {
    for (int i = 5; i <= 6; i++) {
        SpriteButton_SetDisabled(mButtonList[i], disabled);
    }
}





extern "C" {
void ParticleSystem_Draw(ParticleSystem *particles, int unknown); // Draws the particles
void GameData_WriteCharacter(GameData *game, int index, SavedCharacter *character); // Writes a saved character
void DestroyMainFrameHeap(void);
BOOL ArchiveManager_IsIdle(ArchiveLoader *loader);
extern int gGameClock[];
s64 Clock_GetDateTime(int offset, RTCDate *date, RTCTime *time); // The date and time now, and the same in seconds

void GameData_ReadCharacter(GameData *game, int index, SavedCharacter *character);
void MiiData_GetName(CharacterRecord *character, wchar_t *name);
void MiiData_GetCreatorName(CharacterRecord *character, wchar_t *name);
BOOL func_02031ccc(SpriteButton *button);
BOOL GameData_IsCharacterSlotUsed(GameData *game, int index);
struct ScreenLoader;
extern ScreenLoader gScreenLoader;
void *ScreenLoader_LoadFile(ScreenLoader *loader, const char *name, int plane, int a, int b, int c, int d, int e); // Whether the button's press has played out
void TextButton_SetOverwritePalette(TextButton *button, int palette);

// Not decompiled yet
extern const char *const sWaitAnimations[4][5]; // The standing animations ("wait00".."wait09"), by personality kind and mood
extern const char *const sWalkAnimations[4][5]; // The walking animations ("walk00".."walk10"), by personality kind and mood
extern MATHRandContext16 gRandom;
void func_ov075_0214fc00(void *object);                       // Draws the object at 0x30B50 of the scene
void func_ov075_02174a14(InteractionCharacter *character);
void func_ov075_02174b38(InteractionCharacter *character, int item);
}

static inline int Random(int max) {
    return MATH_Rand16(&gRandom, max);
}

// The head icon of each mood
extern const s16 sMoodHeadIcons[5];

// The answers of the talk page
extern const InteractionChoiceSet sChoiceSets[];

// By set
extern const int sTroubleChoiceSets[];

// The set of each kind of trouble
extern const InteractionChoiceSet sTroubleChoices[];

// Set 10's answers, by trouble id
extern const InteractionChoiceSet sSpecialChoiceSets[];

// Puts a text canvas at a point in pixels (as src/shop/Shop.cpp's)
static inline void SetCanvasPosition(ObjTextCanvas *canvas, ScreenPoint position) {
    canvas->SetPosition(position.x << FX32_SHIFT, position.y << FX32_SHIFT);
}

// Clears a message text's canvas
static inline void ClearMessageText(MessageText *text) { NNS_G2dCharCanvasClear(&text->mCanvas, 0); }

// A text button's text: cleared, and drawn again
static inline void ClearButtonText(TextButton *button) { NNS_G2dCharCanvasClear(&button->mText.mCanvas, 0); }

static inline void DrawButtonText(TextButton *button) { button->mText.DrawAll(); }

// A model's scale, given by value. The copy of the parameter is the original's: ShowBed has the call's result,
// the parameter and this copy on its stack.
static inline void SetModelScale(Model *model, VecFx32 scale) {
    VecFx32 s = scale;
    model->mScale.x = s.x;
    model->mScale.y = s.y;
    model->mScale.z = s.z;
}

// --- The talk page's answers --------------------------------------------------------------------------------------

void InteractionChoiceList::Init(int *charOffset, MessageFile *file) {
    mState = STATE_HIDDEN;
    mCount = 0;
    mSet = 0;
    mPressed = -1;
    mFinished = -1;
    mOpened = FALSE;
    mClosed = FALSE;
    mTimer = 0;
    for (int i = 0; i < 4; i++) {
        Sprite_Init(&mButtons[i], 0, 15, 0x80, 0x60, TRUE);
        SpriteButton_SetSequences(&mButtons[i], 15, 16);
        mButtons[i].SetPosition(FxVec2(208 << FX32_SHIFT, (i * 24 + 64) << FX32_SHIFT));
        SpriteButton_SetTouchRect(&mButtons[i], 96, 20);
        *charOffset += TextButton_SetMessage(&mButtons[i], file, 480, &gFonts[0].mFont, 16, *charOffset);
        SpriteButton_Reset(&mButtons[i]);
        SpriteButton_SetKind(&mButtons[i], 4);
        TextButton_SetOverwritePalette(&mButtons[i], 1);
        mButtons[i].mVisible = FALSE;
        mButtons[i].mSoundSeqArc = 1;
        mButtons[i].mSounds.mSounds[0] = 10;
        mButtons[i].mSounds.mSounds[2] = 0;
    }
}

void InteractionChoiceList::Update() {
    mPressed = -1;
    mFinished = -1;
    mOpened = FALSE;
    mClosed = FALSE;
    switch (mState) {
    case STATE_HIDDEN:
        break;
    case STATE_CHOOSING:
        for (int i = 0; i < mCount; i++) {
            if (SpriteButton_Update(&mButtons[i])) {
                mPressed = i;
            }
            if (func_02031ccc(&mButtons[i])) {
                mFinished = i;
            }
        }
        break;
    case STATE_OPENING:
        if (mTimer >= 100) {
            mState = STATE_CHOOSING;
            mOpened = TRUE;
            for (int i = 0; i < mCount; i++) {
                SpriteButton_Reset(&mButtons[i]);
                mButtons[i].mVisible = TRUE;
            }
        }
        mTimer++;
        break;
    case STATE_CLOSING:
        if (mTimer == 15) {
            for (int i = 0; i < mCount; i++) {
                mButtons[i].mVisible = FALSE;
            }
        } else if (mTimer > 15) {
            mState = STATE_HIDDEN;
            mClosed = TRUE;
        }
        mTimer++;
        break;
    }
}

void InteractionChoiceList::Draw() {
    for (int i = 0; i < mCount; i++) {
        TextButton_Draw(&mButtons[i]);
    }
}

// The buttons are 24 pixels apart, the last at y 136 however many there are. The three functions that place them
// write the position each in its own way (SetPosition of an FxVec2 or SetPositionFromVec): each form leaves the
// position's dead copies in other stack slots, and these are the forms that give the original's.
void InteractionChoiceList::SetChoices(int set) {
    mSet = set;
    mCount = sChoiceSets[set].mCount;
    for (int i = 0; i < mCount; i++) {
        ClearButtonText(&mButtons[i]);
        mButtons[i].mText.mMessage = sChoiceSets[mSet].mMessages[i];
        DrawButtonText(&mButtons[i]);
        mButtons[i].SetPosition(FxVec2(208 << FX32_SHIFT, ((i + (4 - mCount)) * 24 + 64) << FX32_SHIFT));
    }
}

// The answers to a trouble: the set of its kind; set 10 has answers of the trouble's own
void InteractionChoiceList::SetChoicesForTrouble(int category, int id) {
    mTroubleKind = gTroubleInfoTables[category][id].kind;
    mSet = sTroubleChoiceSets[mTroubleKind];
    mCount = sChoiceSets[mSet].mCount;
    if (mSet == 10) {
        for (int i = 0; i < mCount; i++) {
            ClearButtonText(&mButtons[i]);
            mButtons[i].mText.mMessage = sTroubleChoices[id].mMessages[i];
            DrawButtonText(&mButtons[i]);
            mButtons[i].SetPositionFromVec(208 << FX32_SHIFT, ((i + (4 - mCount)) * 24 + 64) << FX32_SHIFT);
        }
    } else {
        for (int i = 0; i < mCount; i++) {
            ClearButtonText(&mButtons[i]);
            mButtons[i].mText.mMessage = sChoiceSets[mSet].mMessages[i];
            DrawButtonText(&mButtons[i]);
            mButtons[i].SetPositionFromVec(208 << FX32_SHIFT, ((i + (4 - mCount)) * 24 + 64) << FX32_SHIFT);
        }
    }
}

void InteractionChoiceList::SetSpecialChoices(int index) {
    mSet = 23;
    mCount = sSpecialChoiceSets[index].mCount;
    for (int i = 0; i < mCount; i++) {
        ClearButtonText(&mButtons[i]);
        mButtons[i].mText.mMessage = sSpecialChoiceSets[index].mMessages[i];
        DrawButtonText(&mButtons[i]);
        mButtons[i].SetPosition(FxVec2(208 << FX32_SHIFT, ((i + (4 - mCount)) * 24 + 64) << FX32_SHIFT));
    }
}

void InteractionChoiceList::Open() {
    mTimer = 0;
    mState = STATE_OPENING;
}

void InteractionChoiceList::Close() {
    mTimer = 0;
    mState = STATE_CLOSING;
}

// --- The scene's list: the shops' item list with a mark beside each row ------------------------------------------

void InteractionListView::Init() {
    ItemListView::Init();
    mMarkKind = MARK_NONE;
}

void InteractionListView::InitMarks(int resource, int sequence) {
    for (int i = 0; i < mRowCount; i++) {
        Sprite_Init(&mMarks[i], resource, sequence, 0x80, 0x60, TRUE);
        mMarks[i].SetPosition(FxVec2(0, 0));
        mMarks[i].mOverwritePalette = 3;
    }
}

#define sListTextOffset INTERACTION_POOL(ScreenPoint, 0x1AC)
#define sListPriceOffset INTERACTION_POOL(ScreenPoint, 0x1C4)
#define sListPriceIconOffset INTERACTION_POOL(ScreenPoint, 0x1CC)
#define sListCountOffset INTERACTION_POOL(ScreenPoint, 0x7C)
#define sListMarkOffset INTERACTION_POOL(ScreenPoint, 0x24)

static inline ScreenPoint AddPoints(ScreenPoint a, ScreenPoint b) {
    ScreenPoint sum;
    sum.x = a.x + b.x;
    sum.y = a.y + b.y;
    return sum;
}

static inline ScreenPoint MakePoint(int x, int y) {
    ScreenPoint point;
    point.x = x;
    point.y = y;
    return point;
}

static inline void SetSpritePosition(Sprite *sprite, const ScreenPoint &position) {
    sprite->SetPosition(position.x << FX32_SHIFT, position.y << FX32_SHIFT);
}

void InteractionListView::Refresh() {
    for (int i = 0; i < mRowCount; i++) {
        ScreenPoint row = AddPoints(mPosition, MakePoint(0, GetRowItem(i) * 20 - mScroll));
        SetSpritePosition(&mRowButtons[i], row);
        SetCanvasPosition(&mRowTexts[i], AddPoints(row, sListTextOffset));
        SetCanvasPosition(&mRowPrices[i], AddPoints(row, sListPriceOffset));
        SetSpritePosition(&mRowPriceIcons[i], AddPoints(row, sListPriceIconOffset));
        SetCanvasPosition(&mRowCounts2[i], AddPoints(row, sListCountOffset));
        SetSpritePosition(&mMarks[i], AddPoints(row, sListMarkOffset));
    }
    ScreenLoader_SetScrollY(&gScreenLoader, mBgPlane, mScroll % 20 - mBgOffset);
}

// --- The clothes the character owns, for the list page -------------------------------------------------------------

void InteractionClothesList::LoadOwnedBy(SavedCharacter *character) {
    int i;
    mCount = 0;
    for (i = 0; i < CLOTHES_SIZE; i++) {
        mItems[i].Clear();
    }
    mCount = CLOTHES_SIZE;
    for (i = 0; i < mCount; i++) {
        mItems[i].mId = i;
        if ((character->mOwnedClothes.m[i >> 5] >> (i & 31)) & 1) {
            mItems[i].mOwned = TRUE;
            mItems[i].mUnknown0C = 1;
            mItems[i].mCount = 1;
        }
        mList[i] = &mItems[i];
    }
}

void InteractionClothesList::GetOwned(Item **list, int *count, int kind) {
    *count = 0;
    int n = 0;
    for (int i = 0; i < mCount; i++) {
        ClothesItem *item = mList[i];
        if (item->mOwned && kind == gClothesTable[item->mId].mKind) {
            list[n] = item;
            (*count)++;
            n++;
        }
    }
}

static s32 CompareClothesSortKeys(void *a, void *b);

void InteractionClothesList::Sort() {
    u32 buffer[200];
    MATH_QSort(mList, mCount, sizeof(ClothesItem *), CompareClothesSortKeys, buffer);
}

static s32 CompareClothesSortKeys(void *a, void *b) {
    return gClothesTable[(*(ClothesItem **)a)->mId].mSortKey - gClothesTable[(*(ClothesItem **)b)->mId].mSortKey;
}

// --- The meters of the character's status page -------------------------------------------------------------------

void InteractionMeter::Init() {
    mTarget = 0;
    mValue = 0;
    mFull = FALSE;
    mState = STATE_IDLE;
    mRiseStep = 1;
    mFallStep = 1;
    mSeqArc = 27;
    mRiseSound = 0;
    mFallSound = 1;
    mRiseEndSound = 2;
    mFallEndSound = 3;
}

// One frame of moving the value to the target
void InteractionMeter::Update() {
    mFull = FALSE;
    mEmpty = FALSE;
    switch (mState) {
    case STATE_IDLE:
        break;
    case STATE_START:
        if (mValue < mTarget) {
            gSoundManager.StartSeqArc(1, mSeqArc, mRiseSound);
            mState = STATE_MOVING;
            mFalling = FALSE;
        } else if (mValue <= mTarget) {
            mState = STATE_ARRIVED;
        } else {
            gSoundManager.StartSeqArc(1, mSeqArc, mFallSound);
            mState = STATE_MOVING;
            mFalling = TRUE;
        }
        break;
    case STATE_MOVING:
        if (mValue == mTarget) {
            gSoundManager.StopSeqArc(1, 0);
            if (!mFalling) {
                gSoundManager.StartSeqArc(1, mSeqArc, mRiseEndSound);
            } else {
                gSoundManager.StartSeqArc(1, mSeqArc, mFallEndSound);
            }
            mState = STATE_ARRIVED;
            if (mValue == 100) {
                mFull = TRUE;
            }
            if (mValue == 0) {
                mEmpty = TRUE;
            }
        } else if (mValue < mTarget) {
            mValue += mRiseStep;
            if (mValue > mTarget) {
                mValue = mTarget;
            }
            Show(mValue);
            mFalling = FALSE;
        } else if (mTarget < mValue) {
            mValue -= mFallStep;
            if (mValue < mTarget) {
                mValue = mTarget;
            }
            Show(mValue);
            mFalling = TRUE;
        }
        break;
    case STATE_ARRIVED:
        mState = STATE_IDLE;
        break;
    }
}

void InteractionMeter::SetMoveSounds(int seqArc, int riseSound, int fallSound) {
    mSeqArc = seqArc;
    mRiseSound = riseSound;
    mFallSound = fallSound;
}

void InteractionMeter::SetArriveSounds(int seqArc, int riseSound, int fallSound) {
    mSeqArc = seqArc;
    mRiseEndSound = riseSound;
    mFallEndSound = fallSound;
}

void InteractionMeter::SetSteps(int riseStep, int fallStep) {
    mRiseStep = riseStep;
    mFallStep = fallStep;
}

// Shows a value at once
void InteractionMeter::SetValue(int value) {
    if (value > 100) {
        value = 100;
    } else if (value < 0) {
        value = 0;
    }
    mTarget = mValue = value;
    Show(value);
}

// Where Update moves the value to
void InteractionMeter::SetTarget(int value) {
    if (value > 100) {
        value = 100;
    } else if (value < 0) {
        value = 0;
    }
    mTarget = value;
}

#define sSegmentMeterPosition INTERACTION_POOL(ScreenPoint, 0x6C) // TEMP pool

// Sets the meter's sprites up, 2 pixels a segment apart, at the default position, showing 0
void InteractionSegmentMeter::Init(int resource, int sequence) {
    InteractionMeter::Init();
    ScreenPoint position = sSegmentMeterPosition;
    mSpacing = 2;
    for (int i = 0; i < 10; i++) {
        Sprite_Init(&mSegments[i], resource, sequence, 0x80, 0x60, TRUE);
        int offset = mSpacing * (i * 10 - 50);
        mSegments[i].SetPosition(FxVec2((offset + position.x) << FX32_SHIFT, position.y << FX32_SHIFT));
        mSegments[i].mOverwritePalette = 1;
        Sprite_SetFrame(&mSegments[i], 0);
        NNS_G2dStopAnimCtrl(NNS_G2dGetCellAnimationAnimCtrl(&mSegments[i].mAnim));
    }
}

void InteractionSegmentMeter::Draw() {
    for (int i = 0; i < 10; i++) {
        Sprite_Draw(&mSegments[i]);
    }
}

void InteractionSegmentMeter::SetPosition(ScreenPoint position) {
    for (int i = 0; i < 10; i++) {
        int offset = mSpacing * (i * 10 - 50);
        mSegments[i].SetPosition(FxVec2((offset + position.x) << FX32_SHIFT, position.y << FX32_SHIFT));
    }
}

// Each segment shows up to 10 of the value, as its frame
void InteractionSegmentMeter::Show(int value) {
    value = MATH_CLAMP(value, 0, 100);
    for (int i = 0; i < 10; i++) {
        int frame = MATH_CLAMP(value - i * 10, 0, 10);
        Sprite_SetFrame(&mSegments[i], (u16)frame);
    }
}

void InteractionSegmentMeter::SetVisible(BOOL visible) {
    for (int i = 0; i < 10; i++) {
        mSegments[i].mVisible = visible;
    }
}

#define sLevelTextPosition INTERACTION_POOL(ScreenPoint, 0x2C) // TEMP pool

// The profile page's trouble meter stands where the level meter's segments do. A copy made at run time by the file's
// static initialiser (0x02182aa4), so it is in .data and zero in the ROM; InteractionProfilePage::Init passes it.
static ScreenPoint sTroubleMeterPosition = INTERACTION_POOL(ScreenPoint, 0x5C);

// Level 1 with no points; the level's text box and the segments (resource 1, sequence 1)
void InteractionLevelMeter::Init(int *charOffset) {
    mLevel = mTargetLevel = 1;
    mPoints = mTargetPoints = 0;
    mTotal = mTargetTotal = mLevel * 100 + mPoints;
    mDistance = 0;
    mLevelText.Init(0x1000, 8, 2, *charOffset, 0, 1, 0, 0, NULL);
    SetCanvasPosition(&mLevelText, sLevelTextPosition);
    mLevelText.mColor = 8;
    mLevelText.mSprite.mOverwritePalette = 0;
    mLevelText.mSprite.mVisible = TRUE;
    *charOffset += mLevelText.GetCharCount();
    InteractionSegmentMeter::Init(1, 1);
    InteractionSegmentMeter::SetPosition(sLevelMeterPosition);
}

// When the points arrive at the target, a full meter goes on to the next level
void InteractionLevelMeter::Update() {
    mLevelChanged = FALSE;
    InteractionMeter::Update();
    if (mState != STATE_ARRIVED) {
        return;
    }
    mPoints = mTarget;
    mTotal = mLevel * 100 + mPoints;
    if (mFull) {
        mLevelChanged = TRUE;
        mLevel++;
        ShowLevel(mLevel);
    }
}

void InteractionLevelMeter::Draw() {
    InteractionSegmentMeter::Draw();
    mLevelText.Draw();
}

// Shows a level and its points at once
void InteractionLevelMeter::SetLevel(int level, int points) {
    mLevel = mTargetLevel = level;
    mPoints = mTargetPoints = points;
    mTotal = mTargetTotal = mLevel * 100 + points;
    mDistance = 0;
    ShowLevel(mLevel);
    SetValue(points);
}

// Sets where the meter goes: to the end of the meter if the target is in another level, else to its points. With
// beyondTop, a character at level 99 may go on to 100.
void InteractionLevelMeter::SetTargetLevel(int level, int points, BOOL beyondTop) {
    mTargetLevel = level;
    mTargetPoints = points;
    mTargetTotal = mTargetLevel * 100 + points;
    if (beyondTop && mTargetLevel >= 99 && mLevel == 99) {
        mTargetLevel++;
        mTargetTotal += 100;
    }
    mDistance = mTargetTotal - mTotal;
    if (mDistance > 0) {
        if (mTargetPoints < mPoints || mTargetTotal - mTotal >= 100) {
            SetTarget(100);
        } else {
            SetTarget(mTargetPoints);
        }
    } else if (mDistance < 0) {
        if (mPoints < mTargetPoints || mTotal - mTargetTotal >= 100) {
            SetTarget(0);
        } else {
            SetTarget(mTargetPoints);
        }
    }
}

// Starts the meter moving; after a level went up it starts from empty
void InteractionLevelMeter::Start() {
    if (mTotal <= mTargetTotal) {
        SetValue(mPoints = 0);
        if (mTargetTotal - mTotal >= 100) {
            SetTarget(100);
        } else {
            SetTarget(mTargetPoints);
        }
    }
    mState = STATE_START;
}

// "Ｌｖ" and the level, at most 99
void InteractionLevelMeter::ShowLevel(int level) {
    wchar_t text[10] = L"Ｌｖ";
    wchar_t number[10];
    if (level > 99) {
        level = 99;
    } else if (level < 0) {
        level = 0;
    }
    FormatNumber(level, number, sizeof(number), 2, TRUE);
    wcscat(text, number);
    mLevelText.SetText((const NNSG2dChar *)text);
    mLevelText.Redraw();
}

void InteractionLevelMeter::SetVisible(BOOL visible) {
    InteractionSegmentMeter::SetVisible(visible);
    mLevelText.mSprite.mVisible = visible;
}

// Shows the frame of the value: the sprite has 33 of them
void InteractionSpriteMeter::Init(int resource, int sequence) {
    Sprite_Init(&mSprite, resource, sequence, 0x80, 0x60, TRUE);
    mSprite.mOverwritePalette = 1;
    Sprite_SetFrame(&mSprite, 0);
    NNS_G2dStopAnimCtrl(NNS_G2dGetCellAnimationAnimCtrl(&mSprite.mAnim));
}

void InteractionSpriteMeter::Draw() {
    Sprite_Draw(&mSprite);
}

void InteractionSpriteMeter::SetPosition(ScreenPoint position) {
    mSprite.SetPosition(FxVec2(position.x << FX32_SHIFT, position.y << FX32_SHIFT));
}

void InteractionSpriteMeter::Show(int value) {
    if (value > 100) {
        value = 100;
    } else if (value < 0) {
        value = 0;
    }
    int frame = value / 3;
    if (frame > 32) {
        frame = 32;
    } else if (frame < 0) {
        frame = 0;
    }
    Sprite_SetFrame(&mSprite, (u16)frame);
}

void InteractionSpriteMeter::SetVisible(BOOL visible) {
    mSprite.mVisible = visible;
}

// --- The present the character receives -------------------------------------------------------------------------

void InteractionGift::Set(int kind, int id) {
    mKind = kind;
    switch (kind) {
    case 0:
        mItem.InventoryItem::mId = id;
        mMessage = id;
        switch (gGoodsTable[mItem.InventoryItem::mId].mKind) {
        case 1:
            mGiftKind = 0;
            return;
        case 2:
            mGiftKind = 4;
            return;
        case 3:
            switch (mItem.InventoryItem::mId) {
            case 206:
                mGiftKind = 6;
                return;
            case 212:
                mGiftKind = 7;
                return;
            case 205:
                mGiftKind = 8;
                return;
            case 204:
                mGiftKind = 9;
                return;
            case 214:
                mGiftKind = 10;
                return;
            case 213:
                mGiftKind = 11;
                return;
            case 207:
                mGiftKind = 12;
                return;
            case 137:
                mGiftKind = 13;
                return;
            case 215:
                mGiftKind = 14;
                return;
            case 208:
                mGiftKind = 15;
                return;
            default:
                mGiftKind = 16;
                return;
            }
        default:
            mGiftKind = 16;
            return;
        }
    case 1:
        mItem.InventoryItem::mId = id;
        mGiftKind = 1;
        mMessage = 0xF7;
        return;
    case 2:
        mItem.InventoryItem::mId = id;
        mGiftKind = 2;
        mMessage = 0xF9;
        return;
    case 3:
        mItem.InventoryItem::mId = id;
        mGiftKind = 3;
        mMessage = 0xF4;
        return;
    case 4:
        mItem.InventoryItem::mId = id;
        mGiftKind = 5;
        mMessage = 0xF5;
        return;
    }
}

// --- The visited character's profile -------------------------------------------------------------------------------

// The goods whose marks the profile shows when the character has had them (0x0217ba2c)
extern const int sHadItemMarkItems[8];

// The last message in each group is used for trouble kinds 9 and 10.
extern const u32 sRelationMessages[][7];

extern const int sRelationRankKeys[];

// By RelationRank (0x0217bb08)
extern const int sMeterGrades[];

extern const u32 sGroupTitleMessages[];

// By relation group (0x0217ba70)                // Falling thresholds of the relation meter (0x0217b8f4)

void InteractionProfilePage::Update() {
    mSatisfactionMeter.Update();
    mTroubleMeter.Update();
    ShowFullness();
    switch (mScreen) {
    case SCREEN_PROFILE:
        if (!mSwitchable) {
            return;
        }
        if (gPadInput.mTrigger & PAD_BUTTON_R) {
            SwitchScreen();
            gSoundManager.StartSeqArc(1, 10, 13);
        } else if (gPadInput.mTrigger & PAD_BUTTON_L) {
            SwitchScreen();
            gSoundManager.StartSeqArc(1, 10, 12);
        }
        break;
    case SCREEN_REDRAW:
        UpdateRedraw();
        break;
    case SCREEN_RELATIONS:
        UpdateRelations();
        break;
    case SCREEN_NO_RELATIONS:
        UpdateNoRelations();
        break;
    }
}

void InteractionProfilePage::Draw() {
    mTitle.Draw();
    Sprite_Draw(&mMeterLabel);
    switch (mMeterKind) {
    case METER_SATISFACTION:
        mSatisfactionMeter.Draw();
        break;
    case METER_TROUBLE:
        mTroubleMeter.Draw();
        break;
    }
    mFullnessMeter.Draw();
    for (int i = 0; i < 3; i++) {
        mFavoriteFoods[i].Draw();
    }
    mFavoriteItem.Draw();
    mDislikedItem.Draw();
    Sprite_Draw(&mPartnerSexIcon);
    mPartnerName.Draw();
    mBestFriendName.Draw();
    for (int i = 0; i < 8; i++) {
        Sprite_Draw(&mHadItemMarks[i]);
    }
    Sprite_Draw(&mSprite0020);
    Sprite_Draw(&mScreenSwitchIcon);
    Sprite_Draw(&mCompleteMark);
    for (int i = 0; i < 11; i++) {
        mRelationNames[i].Draw();
        mRelationTexts[i].Draw();
    }
    for (int i = 0; i < 5; i++) {
        mGroupTitles[i].Draw();
    }
    mRelationsTitle.Draw();
    mNoRelationsMessage.Draw();
}

// The trouble meter while the character has a trouble that progresses, else the satisfaction meter
void InteractionProfilePage::ChooseMeterKind() {
    mMeterKind = METER_SATISFACTION;
    if (mCharacter->IsProgressingTrouble()) {
        mMeterKind = METER_TROUBLE;
    }
}

void InteractionProfilePage::ShowMeterLabel() {
    switch (mMeterKind) {
    case METER_SATISFACTION:
        Sprite_SetSequence(&mMeterLabel, 24, TRUE);
        break;
    case METER_TROUBLE:
        Sprite_SetSequence(&mMeterLabel, 25, TRUE);
        break;
    }
}

void InteractionProfilePage::Refresh() {
    ShowMeters();
    ShowFullness();
    ShowFavoriteFoods();
    ShowFavoriteItem();
    ShowDislikedItem();
    ShowPartner();
    ShowBestFriend();
    ShowHadItemMarks();
    wchar_t creator[11];
    BOOL complete = TRUE;
    MIi_CpuClear16(0, creator, sizeof(creator));
    MiiData_GetCreatorName(mCharacter, creator);
    SavedCharacter *character = mCharacter;
    if (wcslen(character->mFamilyName) == 0 || wcslen(character->mName) == 0 || wcslen(creator) == 0 ||
        character->mBirthYear == 0xFFF || character->GetParameter(PARAM_BIRTH_MONTH) == 0 ||
        mCharacter->GetParameter(PARAM_BIRTH_DAY) == 0 || mCharacter->mBloodType == 4) {
        complete = FALSE;
    }
    mCompleteMark.mVisible = complete;
    RedrawTexts();
}

void InteractionProfilePage::ShowMeters() {
    if (mMeterKind == METER_TROUBLE) {
        mTroubleMeter.SetValue(GetTroubleMeterValue());
    }
    mSatisfactionMeter.SetLevel(mCharacter->mSatisfyLevel, mCharacter->mSatisfyMeter);
}

// Starts the meters moving to the character's values now
void InteractionProfilePage::MoveMeters(BOOL beyondTop) {
    if (mMeterKind == METER_TROUBLE) {
        mTroubleMeter.SetTarget(GetTroubleMeterValue());
        mTroubleMeter.mState = InteractionMeter::STATE_START;
    }
    mSatisfactionMeter.SetTargetLevel(mCharacter->mSatisfyLevel, mCharacter->mSatisfyMeter, beyondTop);
    mSatisfactionMeter.mState = InteractionMeter::STATE_START;
}

void InteractionProfilePage::ShowFullness() {
    mFullnessMeter.SetValue(mCharacter->GetFullness(mContext->mClock->mSeconds));
}

// The trouble meter shows 100 less half the trouble's progress (0 to 200)
int InteractionProfilePage::GetTroubleMeterValue() {
    int value = 100;
    if (mCharacter->IsProgressingTroubleInState2()) {
        value = 100 - (int)mCharacter->GetTroubleProgress(mContext->mClock->mSeconds) / 2;
    } else if (mCharacter->IsProgressingTrouble()) {
        int progress = mCharacter->mTroubleProgress;
        const int roundedProgress = progress + (static_cast<u32>(progress) >> 31);
        value = 100 - (roundedProgress >> 1);
    }
    return value;
}

void InteractionProfilePage::ShowFavoriteFoods() {
    for (int i = 0; i < 3; i++) {
        u8 food = mCharacter->GetUnknown292(i);
        if (food != 0xFF) {
            mFavoriteFoods[i].mMessageFile = mContext->mItemMessages;
            mFavoriteFoods[i].mMessage = food;
            ClearMessageText(&mFavoriteFoods[i]);
            mFavoriteFoods[i].DrawAll();
        } else if (mShowUnknown) {
            mFavoriteFoods[i].mMessageFile = mContext->mMiiTouchMessages;
            mFavoriteFoods[i].mMessage = 15;
            ClearMessageText(&mFavoriteFoods[i]);
            mFavoriteFoods[i].DrawAll();
        }
    }
}

void InteractionProfilePage::ShowFavoriteItem() {
    u8 item = mCharacter->mFavoriteItem;
    if (mCharacter->mReceivedGoods.m[item >> 5] & (1 << (item & 31))) {
        mFavoriteItem.mMessageFile = mContext->mItemMessages;
        mFavoriteItem.mMessage = item;
        ClearMessageText(&mFavoriteItem);
        mFavoriteItem.DrawAll();
    } else if (mShowUnknown) {
        mFavoriteItem.mMessageFile = mContext->mMiiTouchMessages;
        mFavoriteItem.mMessage = 15;
        ClearMessageText(&mFavoriteItem);
        mFavoriteItem.DrawAll();
    }
}

void InteractionProfilePage::ShowDislikedItem() {
    u8 item = mCharacter->mDislikedItem;
    if (mCharacter->mReceivedGoods.m[item >> 5] & (1 << (item & 31))) {
        mDislikedItem.mMessageFile = mContext->mItemMessages;
        mDislikedItem.mMessage = item;
        ClearMessageText(&mDislikedItem);
        mDislikedItem.DrawAll();
    } else if (mShowUnknown) {
        mDislikedItem.mMessageFile = mContext->mMiiTouchMessages;
        mDislikedItem.mMessage = 15;
        ClearMessageText(&mDislikedItem);
        mDislikedItem.DrawAll();
    }
}

// The lover or spouse's name, and for a spouse the icon of their sex
void InteractionProfilePage::ShowPartner() {
    int partner = mCharacter->FindCouplePartner();
    if (partner != -1) {
        SavedCharacter other;
        wchar_t name[11];
        GameData_ReadCharacter(&gGameData, partner, &other);
        MiiData_GetName(&other, name);
        mPartnerName.SetText((const char *)name);
        mPartnerName.Redraw();
        u8 rank = mCharacter->mRelationRank[partner];
        if (rank != RELATION_SPOUSES && rank != RELATION_SPOUSES_FIGHTING) {
            return;
        }
        if (MiiData_GetSex(&other) == 0) {
            Sprite_SetSequence(&mPartnerSexIcon, 22, TRUE);
        } else {
            Sprite_SetSequence(&mPartnerSexIcon, 23, TRUE);
        }
    } else if (mShowUnknown) {
        mPartnerName.SetText((const char *)mContext->mMiiTouchMessages->GetText(12));
        mPartnerName.Redraw();
    }
}

void InteractionProfilePage::ShowBestFriend() {
    int friendIndex = mCharacter->FindBestFriend();
    if (friendIndex != -1) {
        SavedCharacter other;
        wchar_t name[11];
        GameData_ReadCharacter(&gGameData, friendIndex, &other);
        MiiData_GetName(&other, name);
        mBestFriendName.SetText((const char *)name);
        mBestFriendName.Redraw();
    } else if (mShowUnknown) {
        mBestFriendName.SetText((const char *)mContext->mMiiTouchMessages->GetText(12));
        mBestFriendName.Redraw();
    }
}

void InteractionProfilePage::ShowHadItemMarks() {
    for (int i = 0; i < 8; i++) {
        int item = sHadItemMarkItems[i];
        mHadItemMarks[i].mVisible = (mCharacter->mReceivedGoods.m[item >> 5] >> (item & 31)) & 1;
    }
}

void InteractionProfilePage::RedrawTexts() {
    for (int i = 0; i < 3; i++) {
        ClearMessageText(&mFavoriteFoods[i]);
        mFavoriteFoods[i].DrawAll();
    }
    ClearMessageText(&mFavoriteItem);
    mFavoriteItem.DrawAll();
    ClearMessageText(&mDislikedItem);
    mDislikedItem.DrawAll();
    ShowMeters();
    ShowPartner();
    ShowBestFriend();
}

void InteractionProfilePage::ShowTitle() {
    wchar_t name[11];
    mTitle.mMessage = 17;
    MiiData_GetName(mCharacter, name);
    mTitle.SetStringArg(name, 0);
    ClearMessageText(&mTitle);
    mTitle.DrawAll();
}

void InteractionProfilePage::ShowRelationsTitle() {
    wchar_t name[11];
    mTitle.mMessage = 18;
    MiiData_GetName(mCharacter, name);
    mTitle.SetStringArg(name, 0);
    ClearMessageText(&mTitle);
    mTitle.DrawAll();
    mRelationsTitle.mMessage = 19;
    ClearMessageText(&mRelationsTitle);
    mRelationsTitle.DrawAll();
}

void InteractionProfilePage::ShowProfile() {
    ShowProfileScreen();
    mScreenIndex = 0;
    if (mRelationsChanged) {
        FindRelations();
    }
}

void InteractionProfilePage::SetSwitchable(BOOL switchable) {
    mSwitchable = switchable;
    if (switchable) {
        Sprite_SetSequence(&mScreenSwitchIcon, 27, TRUE);
    } else {
        Sprite_SetSequence(&mScreenSwitchIcon, 28, TRUE);
    }
}

// The profile: its parts shown, the relations' hidden, and the upper screen's background
void InteractionProfilePage::ShowProfileScreen() {
    mScreen = SCREEN_REDRAW;
    ShowTitle();
    mSprite0020.mVisible = TRUE;
    mMeterLabel.mVisible = TRUE;
    switch (mMeterKind) {
    case METER_SATISFACTION:
        mSatisfactionMeter.SetVisible(TRUE);
        break;
    case METER_TROUBLE:
        mTroubleMeter.SetVisible(TRUE);
        break;
    }
    mFullnessMeter.SetVisible(TRUE);
    for (int i = 0; i < 3; i++) {
        mFavoriteFoods[i].mSprite.mVisible = TRUE;
    }
    mFavoriteItem.mSprite.mVisible = TRUE;
    mDislikedItem.mSprite.mVisible = TRUE;
    mPartnerSexIcon.mVisible = TRUE;
    mPartnerName.mSprite.mVisible = TRUE;
    mBestFriendName.mSprite.mVisible = TRUE;
    ShowHadItemMarks();
    for (int i = 0; i < 5; i++) {
        mGroupTitles[i].mSprite.mVisible = FALSE;
    }
    for (int i = 0; i < 11; i++) {
        mRelationNames[i].mSprite.mVisible = FALSE;
        mRelationTexts[i].mSprite.mVisible = FALSE;
    }
    mRelationsTitle.mSprite.mVisible = FALSE;
    mNoRelationsMessage.mSprite.mVisible = FALSE;
    ScreenLoader_LoadFile(&gScreenLoader, "SMT:/BG_up.nsc", 0x100, 0, 0, 0, 0, -1);
    mFirstGroup = 0;
    mPage = 0;
}

// The relations (or, without any, a message): the profile's parts hidden
void InteractionProfilePage::ShowRelationsScreen() {
    if (mHasRelations) {
        mScreen = SCREEN_RELATIONS;
    } else {
        mScreen = SCREEN_NO_RELATIONS;
    }
    ShowRelationsTitle();
    mSprite0020.mVisible = FALSE;
    mMeterLabel.mVisible = FALSE;
    switch (mMeterKind) {
    case METER_SATISFACTION:
        mSatisfactionMeter.SetVisible(FALSE);
        break;
    case METER_TROUBLE:
        mTroubleMeter.SetVisible(FALSE);
        break;
    }
    mFullnessMeter.SetVisible(FALSE);
    for (int i = 0; i < 3; i++) {
        mFavoriteFoods[i].mSprite.mVisible = FALSE;
    }
    mFavoriteItem.mSprite.mVisible = FALSE;
    mDislikedItem.mSprite.mVisible = FALSE;
    mPartnerSexIcon.mVisible = FALSE;
    mPartnerName.mSprite.mVisible = FALSE;
    mBestFriendName.mSprite.mVisible = FALSE;
    for (int i = 0; i < 8; i++) {
        mHadItemMarks[i].mVisible = FALSE;
    }
    for (int i = 0; i < 5; i++) {
        mGroupTitles[i].mSprite.mVisible = FALSE;
    }
    for (int i = 0; i < 11; i++) {
        mRelationNames[i].mSprite.mVisible = FALSE;
        mRelationTexts[i].mSprite.mVisible = FALSE;
    }
    mRelationsTitle.mSprite.mVisible = FALSE;
    ScreenLoader_LoadFile(&gScreenLoader, "SMT:/BG_relation.nsc", 0x100, 0, 0, 0, 0, -1);
}

void InteractionProfilePage::UpdateRedraw() {
    mScreen = SCREEN_PROFILE;
    RedrawTexts();
}

#define sFirstGroupTitlePosition INTERACTION_POOL(ScreenPoint, 0x13C) // TEMP pool

// Draws the relations' page mScreenIndex - 1: a title for each group, its relations' names and what they are
void InteractionProfilePage::UpdateRelations() {
    mScreen = SCREEN_PROFILE;
    int titles = 0;
    mFirstGroup = mGroups[mPage];
    mRelationsTitle.mSprite.mVisible = TRUE;
    SetCanvasPosition(&mGroupTitles[titles], sFirstGroupTitlePosition);
    mGroupTitles[titles].mSprite.mVisible = TRUE;
    mGroupTitles[titles].mMessage = sGroupTitleMessages[mFirstGroup];
    mGroupTitles[titles].mColor = 8;
    ClearMessageText(&mGroupTitles[titles]);
    mGroupTitles[titles].DrawAll();
    titles++;
    BOOL groupEnded = FALSE;
    int lines = 0;
    int y = 36;
    while (y < 180 && mPageStarts[mScreenIndex - 1] + lines < mRelationCount) {
        if (groupEnded) {
            if (mGroups[mPage] <= mLastGroup) {
                mFirstGroup = mGroups[mPage];
                mGroupTitles[titles].mSprite.SetPosition(FxVec2(20 << FX32_SHIFT, (y - 14) << FX32_SHIFT));
                mGroupTitles[titles].mSprite.mVisible = TRUE;
                mGroupTitles[titles].mMessage = sGroupTitleMessages[mFirstGroup];
                mGroupTitles[titles].mColor = 8;
                ClearMessageText(&mGroupTitles[titles]);
                mGroupTitles[titles].DrawAll();
                titles++;
            }
            groupEnded = FALSE;
        }
        mRelationNames[lines].mSprite.SetPosition(FxVec2(28 << FX32_SHIFT, y << FX32_SHIFT));
        mRelationTexts[lines].mSprite.SetPosition(FxVec2(138 << FX32_SHIFT, y << FX32_SHIFT));
        int lineHeight;
        lines++;
        if (mPageStarts[mScreenIndex - 1] + lines == mGroupStarts[mFirstGroup] + mGroupCounts[mFirstGroup]) {
            mPage++;
            groupEnded = TRUE;
            lineHeight = 28;
        } else {
            lineHeight = 14;
        }
        y += lineHeight;
    }
    for (; titles < 5; titles++) {
        mGroupTitles[titles].mSprite.mVisible = FALSE;
    }
    int i = 0;
    for (int relation = mPageStarts[mScreenIndex - 1]; i < 11 && i < lines && relation < mRelationCount; relation++) {
        mRelationNames[i].SetText((const char *)mRelations[relation].mName);
        int group = GetSortKeyGroup(mRelations[relation].mSortKey);
        mRelationTexts[i].mMessage =
            GetRelationMessage(group, GetMeterGrade(GetSortKeyMeter(mRelations[relation].mSortKey)));
        mRelationTexts[i].mColor = 8;
        mRelationNames[i].Redraw();
        mRelationNames[i].mSprite.mVisible = TRUE;
        ClearMessageText(&mRelationTexts[i]);
        mRelationTexts[i].DrawAll();
        mRelationTexts[i].mSprite.mVisible = TRUE;
        i++;
    }
    if (i >= 11) {
        return;
    }
    for (; i < 11; i++) {
        mRelationNames[i].mSprite.mVisible = FALSE;
        mRelationTexts[i].mSprite.mVisible = FALSE;
    }
}

void InteractionProfilePage::UpdateNoRelations() {
    mScreen = SCREEN_PROFILE;
    mNoRelationsMessage.mSprite.mVisible = TRUE;
    ClearMessageText(&mNoRelationsMessage);
    mNoRelationsMessage.DrawAll();
}

// L and R: the next screen, after the last the profile again
void InteractionProfilePage::SwitchScreen() {
    if (mScreenCount <= 0) {
        return;
    }
    if (mScreenIndex < mScreenCount - 1) {
        mScreenIndex = mScreenIndex + 1;
    } else {
        mScreenIndex = 0;
    }
    if (mScreenIndex < 1) {
        ShowProfileScreen();
    } else {
        ShowRelationsScreen();
    }
}

static s32 CompareRelations(void *a, void *b);

// Lists the characters the visited one has a relation with, sorted, grouped by rank and cut into pages
void InteractionProfilePage::FindRelations() {
    mRelationCount = 0;
    mRelationsChanged = FALSE;
    for (int i = 0; i < 100; i++) {
        if (!GameData_IsCharacterSlotUsed(&gGameData, i)) {
            continue;
        }
        if (i == mCharacter->mIndex || mCharacter->mRelationRank[i] == RELATION_NONE) {
            continue;
        }
        MIi_CpuClear16(0, mRelations[mRelationCount].mName, sizeof(mRelations[0].mName));
        SavedCharacter other;
        GameData_ReadCharacter(&gGameData, i, &other);
        MiiData_GetName(&other, mRelations[mRelationCount].mName);
        mRelations[mRelationCount].mSortKey =
            GetRelationSortKey(mCharacter->mRelationRank[i], mCharacter->mRelationMeter[i]);
        mRelations[mRelationCount].mIndex = i;
        mRelationCount++;
    }
    u32 buffer[200];
    MATH_QSort(mRelations, mRelationCount, sizeof(InteractionRelation), CompareRelations, buffer);
    for (int i = 0; i < 9; i++) {
        mGroups[i] = 0;
        mGroupCounts[i] = 0;
        mGroupStarts[i] = 0;
    }
    int group = -1;
    int n = -1;
    for (int i = 0; i < mRelationCount; i++) {
        int g = GetSortKeyGroup(mRelations[i].mSortKey);
        if (group < g) {
            n++;
            while (group < g) {
                group++;
            }
            mGroups[n] = group;
            mGroupStarts[group] = i;
        }
        mGroupCounts[mGroups[n]]++;
    }
    mLastGroup = group;
    if (mRelationCount > 0) {
        mHasRelations = TRUE;
        mScreenCount = 1;
        int k = 0;
        int current = mGroups[0];
        mFirstGroup = current;
        int page = 0;
        for (int start = 0; start < mRelationCount;) {
            mPageStarts[page] = start;
            int lines = 0;
            int height = 36;
            do {
                int lineHeight;
                lines++;
                if (start + lines == mGroupStarts[current] + mGroupCounts[current]) {
                    k++;
                    if (mGroups[k] <= mLastGroup) {
                        current = mGroups[k];
                    }
                    lineHeight = 28;
                } else {
                    lineHeight = 14;
                }
                height += lineHeight;
            } while (height < 180);
            mScreenCount++;
            start += lines;
            page++;
        }
    } else {
        mHasRelations = FALSE;
        mScreenCount = 2;
    }
    mPage = 0;
}

#pragma push
#pragma opt_propagation off
u32 InteractionProfilePage::GetRelationMessage(int group, int index) {
    if ((group == 0 || group == 2) && mCharacter->IsInTrouble()) {
        const SavedCharacter *character = mCharacter;
        u8 id = character->mTroubleId;
        u8 category = character->mTroubleCategory;
        const TroubleInfo *trouble = &gTroubleInfoTables[category][id];
        switch (trouble->kind) {
        case 9:
        case 10:
            return sRelationMessages[group][6];
        }
    }
    return sRelationMessages[group][index];
}
#pragma pop

// Sorts the relations by rank (in the order of sRelationRankKeys) and, within a rank, by the meter, highest first
int InteractionProfilePage::GetRelationSortKey(int rank, int meter) {
    return sRelationRankKeys[rank] - 1 - meter;
}

int InteractionProfilePage::GetSortKeyGroup(int key) {
    return key >> 14;
}

// The meter a sort key was made of
int InteractionProfilePage::GetSortKeyMeter(int key) {
    return ((GetSortKeyGroup(key) + 1) << 14) - key - 1;
}

// The grade of a meter: how many of sMeterGrades' (falling) thresholds it is below, at most 7
int InteractionProfilePage::GetMeterGrade(int meter) {
    int grade = 0;
    for (;;) {
        if (meter >= sMeterGrades[grade]) {
            break;
        }
        grade++;
        if (grade >= 7) {
            break;
        }
    }
    return grade;
}

static s32 CompareRelations(void *a, void *b) {
    return ((InteractionRelation *)a)->mSortKey - ((InteractionRelation *)b)->mSortKey;
}

// --- The scene's counter ------------------------------------------------------------------------------------------

#define sCounterTextPosition INTERACTION_POOL(ScreenPoint, 0x184) // TEMP pool

void InteractionCounterDisplay::Init(InteractionContext *context, int *charOffset) {
    mContext = context;
    mState = STATE_IDLE;
    mFalling = FALSE;
    mCounter = mContext->mMoney;
    mShown = *mCounter;
    mChange = 0;
    Sprite_Init(&mIcon, 0, 25, 0x80, 0x60, TRUE);
    mIcon.SetPosition(FxVec2(193 << FX32_SHIFT, 180 << FX32_SHIFT));
    mIcon.mOverwritePalette = 1;
    mText.mDrawFlags = NNS_G2D_VERTICALORIGIN_TOP | NNS_G2D_HORIZONTALORIGIN_RIGHT | NNS_G2D_HORIZONTALALIGN_LEFT;
    mText.mTextX = 64;
    mText.InitText(&gFonts[0].mFont, 16, 8, 2, *charOffset, -2, 1, 0, 0, 15, NULL, 2, NNS_G2D_CHARA_COLORMODE_16);
    mText.mColor = 1;
    NNS_G2dCharCanvasClear(&mText.mCanvas, 0);
    SetCanvasPosition(&mText, sCounterTextPosition);
    mText.mSprite.mOverwritePalette = 1;
    *charOffset += mText.GetCharCount();
    Redraw();
}

void InteractionCounterDisplay::Update() {
    switch (mState) {
    case STATE_IDLE:
        break;
    case STATE_START:
        if (mShown < *mCounter) {
            gSoundManager.StartSeqArc(1, 27, 4);
            mState = STATE_COUNTING;
            mFalling = FALSE;
        } else if (mShown <= *mCounter) {
            mState = STATE_ARRIVED;
        } else {
            gSoundManager.StartSeqArc(1, 27, 5);
            mState = STATE_COUNTING;
            mFalling = TRUE;
        }
        break;
    case STATE_COUNTING:
        if (mShown == *mCounter) {
            gSoundManager.StopSeqArc(1, 0);
            if (!mFalling) {
                gSoundManager.StartSeqArc(1, 27, 6);
            } else {
                gSoundManager.StartSeqArc(1, 27, 7);
            }
            mState = STATE_ARRIVED;
        } else if (mShown < *mCounter) {
            mShown += 50;
            if (mShown > *mCounter) {
                mShown = *mCounter;
            }
            Redraw();
            mFalling = FALSE;
        } else if (mShown > *mCounter) {
            mShown -= 50;
            if (mShown < *mCounter) {
                mShown = *mCounter;
            }
            Redraw();
            mFalling = TRUE;
        }
        break;
    case STATE_ARRIVED:
        mState = STATE_IDLE;
        break;
    }
}

void InteractionCounterDisplay::Draw() {
    if (mContext->mSpeechWindow->mShown) {
        return;
    }
    mText.Draw();
    Sprite_Draw(&mIcon);
}

// Changes the counter at once; the number shown follows
void InteractionCounterDisplay::Add(int amount) {
    *mCounter += amount;
    *mCounter = MATH_CLAMP(*mCounter, 0, 9999999);
    mChange = *mCounter - mShown;
    Redraw();
}

void InteractionCounterDisplay::AddTimes60(int count) {
    if (count < 0) {
        count = 0;
    }
    Add(count * 60);
}

void InteractionCounterDisplay::Redraw() {
    wchar_t text[10];
    FormatNumberWithCommas(mShown, text, sizeof(text), 0, FALSE);
    mText.mText = (const NNSG2dChar *)text;
    NNS_G2dCharCanvasClear(&mText.mCanvas, 0);
    mText.DrawText();
}

// --- The scene's character ------------------------------------------------------------------------------------------

void InteractionCharacter::Init(int resourceId, int unk, u32 defaultMii) {
    Character::Init(resourceId, unk, defaultMii);
    mMotion.Reset();
    mState = mNextState = 0;
    mEntered = TRUE;
    mHeldItem = NULL;
    mLipSync = TRUE;
    mPendingGiftTroubleCheck = FALSE;
    mSkipTroubleChoices = FALSE;
    mStartBeachChase = FALSE;
    mStartTroubleOuting = FALSE;
    mStartInsultExchange = FALSE;
    mUnknown1C4Added[0] = FALSE;
    mUnknown1C4Added[1] = FALSE;
    mUnknown1C4Added[2] = FALSE;
    mTroubleTargetRelationType = 0;
    mTroubleTargetMeterBand = 0;
    mTroubleTargetAnswer = 0;
    mUnknown3094 = TRUE;
}

// Both head icons show the icon of the mood, over the head
void InteractionCharacter::LoadHeadIcons(ParticleSystem *particles) {
    for (int i = 0; i < 2; i++) {
        mHeadIcons[i].Load(particles, sMoodHeadIcons[mMood]);
        mHeadIconPlaces[i] = ICON_AT_HEAD;
    }
}

void InteractionCharacter::PlaceHeadIcons() {
    for (int i = 0; i < 2; i++) {
        switch (mHeadIconPlaces[i]) {
        case ICON_AT_HEAD:
            PlaceHeadIconAtHead(i);
            break;
        case ICON_AT_BODY:
            PlaceHeadIconAtBody(i);
            break;
        case ICON_AT_FEET:
            PlaceHeadIconAtFeet(i);
            break;
        case ICON_AT_HAND:
            PlaceHeadIconAtHand(i);
            break;
        }
    }
}

void InteractionCharacter::PlaceHeadIconAtHead(int icon) {
    mHeadIcons[icon].mAngle = 0x4000 - mAngle + mHeadYawNow;
    MtxFx43 *matrices = mJointMatrices;
    mHeadIcons[icon].SetPos(matrices[JOINT_NECK]._30, matrices[JOINT_NECK]._31, matrices[JOINT_NECK]._32);
}

void InteractionCharacter::PlaceHeadIconAtBody(int icon) {
    mHeadIcons[icon].mAngle = 0x4000 - mAngle;
    MtxFx43 *matrices = mJointMatrices;
    mHeadIcons[icon].SetPos(matrices[JOINT_BODY]._30, matrices[JOINT_BODY]._31, matrices[JOINT_BODY]._32);
}

void InteractionCharacter::PlaceHeadIconAtFeet(int icon) {
    mHeadIcons[icon].mAngle = 0x4000 - mAngle;
    VecFx32 *pos = &mPos;
    mHeadIcons[icon].SetPos(pos->x, pos->y, pos->z);
}

void InteractionCharacter::PlaceHeadIconAtHand(int icon) {
    mHeadIcons[icon].mAngle = 0x4000 - mAngle;
    MtxFx43 *matrices = mJointMatrices;
    mHeadIcons[icon].SetPos(matrices[JOINT_R_HAND]._30, matrices[JOINT_R_HAND]._31, matrices[JOINT_R_HAND]._32);
}

// The first head icon shows the mood's icon over the head, from its start; none in the first mood
void InteractionCharacter::ShowMoodHeadIcon() {
    mHeadIconPlaces[0] = ICON_AT_HEAD;
    if (mMood == 0) {
        mHeadIcons[0].SetMode(1);
        return;
    }
    mHeadIcons[0].mAngle = 0x4000 - mAngle + mHeadYawNow;
    s16 id = sMoodHeadIcons[mMood];
    if (mHeadIcons[0].mIconId != id) {
        mHeadIcons[0].Show();
        mHeadIcons[0].mIconId = id;
        mHeadIcons[0].Reload();
        mHeadIcons[0].SetMode(3);
    } else {
        mHeadIcons[0].Restart();
        mHeadIcons[0].SetMode(3);
    }
}

void InteractionCharacter::InitBalloon(int resourceId, int unk, CharacterBase *face) {
    mBalloon.Init(resourceId, unk, face, this);
}

// 0: the bed, 1: the dressing curtain
void InteractionCharacter::InitCover(int kind) {
    mCover.Init(kind);
}

// Puts the bed where the character lies down, at the character's scale
void InteractionCharacter::ShowBed(VecFx32 position, u16 angle, GXRgb color) {
    if (mCover.mKind != InteractionCover::KIND_BED) {
        return;
    }
    mCover.SetPosition(position, angle);
    mCover.SetDiffuse(color);
    mCover.mModel.mVisible = TRUE;
    SetModelScale(&mCover.mModel, GetHeldItemScale());
}

void InteractionCharacter::SetContext(InteractionContext *context) {
    mContext = context;
    mTtsPlayer = mContext->mTtsPlayer;
    mSpeechWindow = (InteractionSpeechWindow *)mContext->mSpeechWindow;
}

// Runs the group function of the state's range
void InteractionCharacter::UpdateState() {
    mState = mNextState;
    if (mState <= 0x19) {
        UpdateIdleSleepAndTouchStates();
    } else if (mState <= 0x1C) {
        UpdateTouchDialogueStates();
    } else if (mState <= 0x27) {
        UpdateOfferedItemStates();
    } else if (mState <= 0x2D) {
        UpdateStates28To2D();
    } else if (mState <= GIFT_UNSUCCESSFUL_REACTION) {
        UpdateGiftReactionStates();
    } else if (mState <= 0x47) {
        UpdateStates44To47();
    } else if (mState <= 0x4E) {
        UpdateStates48To4E();
    } else if (mState <= 0x66) {
        UpdateStates4FTo66();
    } else if (mState <= 0x85) {
        UpdateStates67To85();
    } else if (mState <= 0xB2) {
        UpdateStates86ToB2();
    } else if (mState <= 0xBC) {
        UpdateGameAndPresentStates();
    } else if (mState <= 0xC5) {
        UpdateGiftFollowUpStates();
    } else if (mState <= STATE_TUTORIAL_VISIT_NEIGHBOR_DONE) {
        UpdateOpeningTutorialStates();
    }
    mFrame++;
}

enum OfferedItemState {
    OFFERED_ITEM_WAIT_FOR_OFFER = 0x1D,
    OFFERED_ITEM_CHECK_DISTANCE = 0x1E,
    OFFERED_ITEM_FOLLOW_MOVING_ITEM = 0x1F,
    OFFERED_ITEM_WAIT_BEFORE_PICKUP = 0x20,
    OFFERED_ITEM_LOOK_TOWARD_ITEM = 0x21,
    OFFERED_ITEM_PICK_UP_MOVING_ITEM = 0x22,
    OFFERED_ITEM_FADE_ITEM_TO_CHARACTER = 0x23,
    OFFERED_ITEM_PLACE_ITEM_AT_HAND_HEIGHT = 0x24,
    OFFERED_ITEM_WALK_TO_RESTING_ITEM = 0x25,
    OFFERED_ITEM_PICK_UP_RESTING_ITEM = 0x26,
    OFFERED_ITEM_REACT_TO_HELD_ITEM = 0x27,
};

static const int sSleepingSounds[4] = {10, 11, 12, 13};
static const int sLoungingSounds[4] = {10, 11, 12, 13};
struct WakeUpMessages {
    u32 ids[6];
};
static const WakeUpMessages sWakeUpMessages = {{440, 440, 442, 442, 444, 446}};

void InteractionCharacter::UpdateIdleSleepAndTouchStates() {
    enum State {
        IDLE = 0,
        DRAGGED = 1,
        FALLING = 2,
        PRESSED_DOWN = 3,
        FLICKED_UP = 4,
        FLICKED_DOWN = 5,
        SITTING = 6,
        RUBBED_STANDING = 7,
        RUBBED_SITTING = 8,
        RUBBED_REACTION = 9,
        GLANCE_STANDING = 10,
        TRACK_BRIEF_TOUCH_STANDING = 11,
        TRACK_HELD_TOUCH_STANDING = 12,
        GLANCE_SITTING = 13,
        TRACK_BRIEF_TOUCH_SITTING = 14,
        TRACK_HELD_TOUCH_SITTING = 15,
        START_SLEEPING = 16,
        SLEEPING = 17,
        WAKE_UP = 18,
        LOUNGING = 19,
        GET_UP_FROM_LOUNGING = 20,
        FINISH_LOUNGE_TURN = 21,
        TURN_AFTER_LEFT_FLICK = 22,
        TURN_AFTER_RIGHT_FLICK = 23,
        WALK_TO_ROOM_CENTER = 24,
        WALK_TO_FACE_CAMERA = 25,
    };

    switch (mState) {
    case IDLE:
        if (mEntered) {
            mEntered = FALSE;
            mMotion.mHeld = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            GetAnimation()->mPlayOnce = FALSE;
            UpdateAnimSpeed();
            mShadowVisible = TRUE;
            ShowMoodHeadIcon();
            mHeadIcons[1].SetMode(1);
            UpdateCameraAngle();
            if (IsFacingCamera()) {
                TurnHeadToCamera();
            }
            return;
        }
        if (mHeldItem == NULL) {
            TakeOfferedItem();
        }
        if (mFrame >= 10 && mBalloon.mState == 0 && mHeldItem == NULL) {
            ShowBalloon(2);
        }
        if (mFrame >= 20) {
            if (mHeldItem != NULL) {
                TurnHeadToHeldItem(0x2000, 0x3F00);
                if (!mHeldItem->mMotion.mHeld && mHeldItem->mMotion.mAtRest) {
                    SetState(OFFERED_ITEM_WALK_TO_RESTING_ITEM);
                }
            } else if (WalkToMiddleIfAway()) {
                SetState(WALK_TO_ROOM_CENTER);
            }
        }
        if (mFrame == 60) {
            TurnHeadToCamera();
        }
        if (mFrame == 150 && WalkToCameraIfNotFacing()) {
            SetState(WALK_TO_FACE_CAMERA);
        }
        return;
    case DRAGGED:
        if (!mEntered) {
            return;
        }
        mEntered = FALSE;
        mMotion.mHeld = TRUE;
        BlendToNamedAnimation("hold00");
        UpdateAnimSpeed();
        ResetHeadTurn();
        StopHeadTurn();
        mTtsPlayer->StopEngine();
        mContext->mSpeechWindow->Hide();
        SetFace(1);
        if (mHeldItem != NULL) {
            mHeldItem->mMotion.mHeld = FALSE;
            mHeldItem = NULL;
        }
        mShadowAtHeight = TRUE;
        ShowBalloon(3);
        mHeadIcons[1].SetMode(1);
        return;
    case FALLING:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("idle00");
            SetAnimSpeed(FX32_ONE);
            mMotion.mHeld = FALSE;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mMotion.mAtRest) {
                gSoundManager.StartSeqArc(1, 35, 4);
                mShadowAtHeight = FALSE;
                SetNamedAnimation("land00");
                GetAnimation()->mPlayOnce = TRUE;
                mHeadIcons[1].Show();
                mHeadIcons[1].mIconId = 5;
                mHeadIcons[1].Reload();
                mHeadIcons[1].SetMode(3);
                mHeadIconPlaces[1] = ICON_AT_FEET;
                mFrame = 0;
                mStep++;
            }
            return;
        case 1:
            if (GetAnimation()->mFinished) {
                BlendToNamedAnimation("idle00");
                mStep++;
            }
            return;
        case 2:
            if (CharacterModel::mBlendFrames <= 0) {
                SetState(IDLE);
            }
            return;
        }
        return;
    case PRESSED_DOWN:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("press00");
            UpdateAnimSpeed();
            ResetHeadTurn();
            mShadowAtHeight = FALSE;
            ShowBalloon(3);
        }
        return;
    case FLICKED_UP:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("happy00");
            GetAnimation()->mPlayOnce = TRUE;
            UpdateAnimSpeed();
            ResetHeadTurn();
            ShowBalloon(3);
            gSoundManager.StartSeqArc(1, 31, 0);
        } else if (GetAnimation()->mFinished) {
            SetState(IDLE);
        }
        return;
    case FLICKED_DOWN:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("sit00");
            UpdateAnimSpeed();
            mStep = 0;
            gSoundManager.StartSeqArc(1, 30, 0);
            ResetHeadTurn();
        } else {
            SetState(SITTING);
        }
        return;
    case SITTING:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            ResetHeadTurn();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame >= 10 && mBalloon.mState == 0) {
                ShowBalloon(2);
            }
            if (mFrame >= 45) {
                TurnHeadToCamera();
                mFrame = 0;
                mStep++;
            }
            return;
        case 1:
            mWait = 300;
            if (mFrame >= mWait) {
                gSoundManager.StartSeqArc(1, 30, 3);
                TakeOfferedItem();
                SetState(IDLE);
            }
            return;
        }
        return;
    case RUBBED_STANDING:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("idle00");
            SetFace(6);
            mHeadTurn = 1;
            mHeadPitch = 0x800;
            mHeadYaw = 0;
            mHeadRoll = 0;
        } else if (mFrame >= 80) {
            SetState(RUBBED_REACTION);
        }
        return;
    case RUBBED_SITTING:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(6);
            mHeadTurn = 1;
            mHeadPitch = 0x800;
            mHeadYaw = 0;
            mHeadRoll = 0;
        } else if (mFrame >= 80) {
            SetState(RUBBED_REACTION);
        }
        return;
    case RUBBED_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(2);
        }
        return;
    case GLANCE_STANDING:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mFrame >= 0 && mBalloon.mState == 0) {
            ShowBalloon(2);
        }
        if (mFrame > 100) {
            SetState(IDLE);
        }
        return;
    case TRACK_BRIEF_TOUCH_STANDING:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mFrame >= 0 && mBalloon.mState == 0) {
            ShowBalloon(2);
        }
        if (mFrame > 100) {
            SetState(IDLE);
        }
        return;
    case TRACK_HELD_TOUCH_STANDING:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mFrame >= 0 && mBalloon.mState == 0) {
            ShowBalloon(2);
        }
        if (mFrame > 100) {
            SetState(IDLE);
        }
        return;
    case GLANCE_SITTING:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mFrame >= 0 && mBalloon.mState == 0) {
            ShowBalloon(2);
        }
        if (mFrame > 100) {
            SetState(SITTING);
        }
        return;
    case TRACK_BRIEF_TOUCH_SITTING:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mFrame >= 0 && mBalloon.mState == 0) {
            ShowBalloon(2);
        }
        if (mFrame > 100) {
            SetState(SITTING);
        }
        return;
    case TRACK_HELD_TOUCH_SITTING:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mFrame >= 0 && mBalloon.mState == 0) {
            ShowBalloon(2);
        }
        if (mFrame > 100) {
            SetState(SITTING);
        }
        return;
    case START_SLEEPING:
        if (mEntered) {
            mEntered = FALSE;
            SetNamedAnimation("sleep01");
            SetFace(6);
            UpdateAnimSpeed();
            mCover.SetKind(InteractionCover::KIND_BED);
            GXRgb color = NFL_GetFavoriteColor(MiiData_GetFavoriteColor(this));
            ShowBed(CharacterModel::mPos, mAnim.mRotY, color);
            mCover.mModel.mVisible = TRUE;
            const u16 yaw = MATH_Rand16(&gRandom, 0x4000) - 0x2000;
            mHeadTurn = 1;
            mHeadPitchNow = 0;
            mHeadPitch = 0;
            mHeadYawNow = yaw;
            mHeadYaw = yaw;
            mHeadRollNow = 0;
            mHeadRoll = 0;
            SetState(SLEEPING);
        }
        return;
    case SLEEPING:
        if (mEntered) {
            mEntered = FALSE;
            SetNamedAnimation("sleep01");
            UpdateAnimSpeed();
            mWait = MATH_Rand16(&gRandom, 300) + 200;
            ResetSoundPhase(0);
            mRestSoundFrames = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame == 10) {
                ShowBalloon(2);
                mStep++;
            }
            break;
        case 1:
            if (mFrame >= mWait) {
                const u16 yaw = MATH_Rand16(&gRandom, 0x4000);
                const u16 roll = MATH_Rand16(&gRandom, 0x1200);
                mHeadTurn = 1;
                mHeadYaw = yaw - 0x2000;
                mHeadRoll = roll - 0x900;
                mFrame = 0;
                mWait = MATH_Rand16(&gRandom, 300) + 1100;
            }
            break;
        }
        if (mRestSoundFrames % 80 == 5) {
            gSoundManager.StartSeqArc(1, 34, sSleepingSounds[RandomFromCreateId(4)]);
        }
        mRestSoundFrames++;
        return;
    case WAKE_UP:
        if (mEntered) {
            mEntered = FALSE;
            SetNamedAnimation("sleep02");
            SetFace(6);
            SetAnimSpeed(FX32_ONE);
            GetAnimation()->mPlayOnce = TRUE;
            ResetHeadTurn();
            StopHeadTurn();
            mCover.SetKind(InteractionCover::KIND_BED);
            GXRgb color = NFL_GetFavoriteColor(MiiData_GetFavoriteColor(this));
            ShowBed(CharacterModel::mPos, mAnim.mRotY, color);
            mCover.mModel.mVisible = TRUE;
            gSoundManager.StartSeqArc(1, 30, 4);
            return;
        }
        PlaceCoverAtHands();
        switch (mStep) {
        case 0:
            if (mFrame == 15) {
                SetFace(5);
                mStep++;
            }
            return;
        case 1:
            if (GetAnimation()->mFinished) {
                SetFace(13);
                mFrame = 0;
                mStep++;
            }
            return;
        case 2:
            if (mFrame >= 120) {
                SetFace(8);
                mFrame = 0;
                mStep++;
            }
            return;
        case 3:
            if (mFrame >= 90) {
                SetFace(8);
                WakeUpMessages messages = sWakeUpMessages;
                int choice = MATH_Rand16(&gRandom, 7);
                if (choice < 6) {
                    Speak(0, messages.ids[choice], 2);
                }
                mFrame = 0;
                mStep++;
            }
            return;
        case 4:
            if (mTtsPlayer->IsEngineIdle()) {
                mFrame = 0;
                mStep++;
            }
            return;
        case 5:
            if (mFrame >= 30) {
                mSpeechWindow->Hide();
                mFrame = 0;
                mStep++;
            }
            // Fall through.
        case 6:
            if (mFrame >= 30) {
                SetAnimSpeed(-1365);
                mAnim.RestartAnims();
                mFrame = 0;
                mStep++;
            }
            return;
        case 7:
            if (mFrame >= 10) {
                SetFace(6);
                mStep++;
            }
            return;
        case 8:
            if (GetAnimation()->mFinished) {
                BlendToNamedAnimation("sleep01");
                SetAnimSpeed(FX32_ONE);
                mStep++;
            }
            return;
        case 9:
            if (CharacterModel::mBlendFrames <= 0) {
                SetState(SLEEPING);
            }
            return;
        }
        break;
    case LOUNGING:
        if (mEntered) {
            mEntered = FALSE;
            mMotion.mHeld = FALSE;
            SetNamedAnimation("spraw00");
            GetAnimation()->mPlayOnce = FALSE;
            SetFace(6);
            UpdateAnimSpeed();
            mShadowVisible = TRUE;
            ResetHeadTurn();
            StopHeadTurn();
            mRestSoundFrames = 0;
            return;
        }
        if (mFrame == 10) {
            ShowBalloon(2);
        }
        if (mRestSoundFrames % 80 == 5) {
            gSoundManager.StartSeqArc(1, 34, sLoungingSounds[RandomFromCreateId(4)]);
        }
        mRestSoundFrames++;
        return;
    case GET_UP_FROM_LOUNGING:
        if (mEntered) {
            mEntered = FALSE;
            SetNamedAnimation("spraw00");
            GetAnimation()->mPlayOnce = FALSE;
            SetFace(6);
            UpdateAnimSpeed();
            mShadowVisible = TRUE;
            ResetHeadTurn();
            StopHeadTurn();
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame == 30) {
                gSoundManager.StartSeqArc(1, 34, 14);
                SetFace(5);
                mStep++;
                mFrame = 0;
            }
            return;
        case 1:
            if (mFrame == 90) {
                SetFace(8);
                mStep++;
                mFrame = 0;
            }
            return;
        case 2:
            if (mFrame == 27) {
                gSoundManager.StartSeqArc(1, 30, 3);
                BlendToNamedAnimation("sit00");
                mStep++;
                mFrame = 0;
            }
            return;
        case 3:
            if (CharacterModel::mBlendFrames <= 0) {
                BlendToNamedAnimation("idle00");
                mStep++;
            }
            return;
        case 4:
            if (CharacterModel::mBlendFrames <= 0) {
                mCameraWalkTarget = mContext->mCamera->GetEyeFloorPos();
                SetTargetFloorPos(mCameraWalkTarget);
                mStep++;
            }
            return;
        case 5:
            if (TurnToWalkTarget(0x280, 0)) {
                SetState(FINISH_LOUNGE_TURN);
            }
            MoveAlongAngle();
            PlaySoundOnce(1, 0, 26);
            return;
        }
        break;
    case FINISH_LOUNGE_TURN:
        if (mEntered) {
            mEntered = FALSE;
        }
        return;
    case TURN_AFTER_LEFT_FLICK:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            mFlickTurnStep = 0x1000;
            mWait = 8;
            gSoundManager.StartSeqArc(1, 35, 1);
        } else {
            Turn(mFlickTurnStep);
            if (mFrame >= mWait) {
                SetState(IDLE);
            }
        }
        return;
    case TURN_AFTER_RIGHT_FLICK:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            mFlickTurnStep = 0xF000;
            mWait = 8;
            gSoundManager.StartSeqArc(1, 35, 0);
        } else {
            Turn(mFlickTurnStep);
            if (mFrame >= mWait) {
                SetState(IDLE);
            }
        }
        return;
    case WALK_TO_ROOM_CENTER:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            return;
        }
        WalkToMiddleIfAway();
        if (mHeldItem == NULL) {
            TakeOfferedItem();
        }
        if (mHeldItem != NULL && !mHeldItem->mMotion.mHeld) {
            SetState(OFFERED_ITEM_FOLLOW_MOVING_ITEM);
        }
        if (WalkToTarget(ScaleBySpeed(122), 34, 4)) {
            SetState(WALK_TO_FACE_CAMERA);
            SetTargetFloorPos(mCameraWalkTarget);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        return;
    case WALK_TO_FACE_CAMERA:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            return;
        }
        if (TurnToWalkTarget(0x280, 0)) {
            SetState(IDLE);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        return;
    }
}

// Whether a character in a mood has a motto for it, and says it by a chance
static inline BOOL HasText(const wchar_t *text) { return wcslen(text) != 0; }

static inline BOOL HasMotto(InteractionCharacter *character, int mood, const wchar_t *motto) {
    return character->mMood == mood && HasText(motto);
}

static inline BOOL WillSayMotto(InteractionCharacter *character, int mood, const wchar_t *motto, int chance) {
    return HasMotto(character, mood, motto) && Random(100) < chance;
}

// 0x1A: stands, looks at the camera, and after 40 frames says its motto of the mood, if it has one and by a chance
// of the mood (the first mood rarely), else something chosen for a touch (ChooseTouchTalk); back to state 0 when
// the speech is over. 0x1B: walks round to face the camera, then 0x1C: faces it and waits for the speech (TellNews
// at frame 30, TellNews), then state 0.
void InteractionCharacter::UpdateTouchDialogueStates() {
    Camera *camera = &gCamera;
    FloorPos pos;
    switch (mState) {
    case 0x1A:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mStep = mFrame = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame >= mWait) {
                mStep++;
            }
            break;
        case 1:
            if (WillSayMotto(this, 0, mMotto, 20)) {
                Speak(0, 0x11E, 8, 0, 0);
            } else if (WillSayMotto(this, 1, mMottos[0], 80)) {
                Speak(0, 0x11E, 9, 0, 0);
            } else if (WillSayMotto(this, 2, mMottos[1], 80)) {
                Speak(0, 0x11E, 10, 0, 0);
            } else if (WillSayMotto(this, 3, mMottos[2], 80)) {
                Speak(0, 0x11E, 11, 0, 0);
            } else if (WillSayMotto(this, 4, mMottos[3], 80)) {
                Speak(0, 0x11E, 12, 0, 0);
            } else {
                u32 message;
                int count;
                int types[2];
                int values[2];
                ChooseTouchTalk(&message, &count, types, values);
                Speak(1, message, count, types, values, 0);
            }
            mStep++;
            break;
        case 2:
            if (mTtsPlayer->IsEngineIdle()) {
                SetState(0);
            }
            break;
        }
        break;
    case 0x1B:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            UpdateSpeedScales();
            pos.x = camera->mEye.x;
            pos.z = camera->mEye.z;
            SetTargetFloorPos(pos);
            return;
        }
        if (TurnToWalkTarget(0x280, 0)) {
            SetState(0x1C);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        break;
    case 0x1C:
        if (mEntered) {
            mEntered = FALSE;
            UpdateCameraAngle();
            if (IsFacingCamera()) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
                UpdateAnimSpeed();
                TurnHeadToCamera();
            } else {
                SetState(0x1B);
            }
        } else if (mFrame == 30) {
            TellNews();
        }
        if (mTtsPlayer->IsEngineIdle() && mFrame >= 30) {
            SetState(0);
        }
        break;
    }
}

FloorPos GetLandingPoint(VecFx32 pos, VecFx32 velocity);
extern "C" void Model_SetAlpha(Model *model, int alpha);

static inline int GetPickupDuration(ModelAnimation *animation) {
    const NNSG3dResAnmCommon *resource = (const NNSG3dResAnmCommon *)animation->mAnmObj->resAnm;
    return (resource->numFrame * FX32_ONE) / (int)animation->mUnknown10 + 1;
}

static inline void AcceptOfferedGoods(InteractionCharacter *character, int state) {
    character->AddUnknown1C4ByTrouble();
    int item = character->mGift.mItem.InventoryItem::mId;
    character->mReceivedGoods.m[item >> 5] |= 1 << (item & 31);
    character->SetState(state);
}

void InteractionCharacter::UpdateOfferedItemStates() {
    const Camera *camera = &gCamera;
    switch (mState) {
    case OFFERED_ITEM_WAIT_FOR_OFFER:
        if (mEntered) {
            mEntered = FALSE;
            if (mHeldItem == NULL) {
                TakeOfferedItem();
            }
            return;
        }
        if (mHeldItem != NULL) {
            if (!mHeldItem->mMotion.mHeld) {
                SetState(OFFERED_ITEM_CHECK_DISTANCE);
            }
        } else {
            TakeOfferedItem();
        }
        break;
    case OFFERED_ITEM_CHECK_DISTANCE: {
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        ShowBalloon(3);
        fx32 z = FX_Mul(FX_SinIdx(mAngle), 0xCCC);
        fx32 x = FX_Mul(FX_CosIdx(mAngle), 0xCCC);
        fx32 dx = mTarget.x - mPos.x - x;
        fx32 dz = mTarget.z - mPos.z - z;
        if (FX_Mul(dx, dx) + FX_Mul(dz, dz) < 0x468D) {
            SetState(OFFERED_ITEM_FOLLOW_MOVING_ITEM);
        } else {
            SetState(OFFERED_ITEM_WAIT_BEFORE_PICKUP);
        }
        break;
    }
    case OFFERED_ITEM_FOLLOW_MOVING_ITEM: {
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            ShowBalloon(3);
            ShowBalloon(3);
            return;
        }
        TurnHeadToHeldItem(0x2000, 0x3F00);
        if (WalkToTarget(ScaleBySpeed(0x23D), 0x22, 4) && mHeldItem->mPosition.y < 3 * FX32_ONE) {
            SetState(OFFERED_ITEM_PICK_UP_MOVING_ITEM);
        }
        MoveAlongAngle();
        FloorPos landing = GetLandingPoint(mHeldItem->mPosition, mHeldItem->mMotion.mVelocity);
        SetTargetFloorPos(landing);
        if (mHeldItem->mMotion.mAtRest) {
            SetState(OFFERED_ITEM_WALK_TO_RESTING_ITEM);
        }
        break;
    }
    case OFFERED_ITEM_WAIT_BEFORE_PICKUP: {
        if (mEntered) {
            mEntered = FALSE;
            SetFace(5);
            BlendToNamedAnimation("idle00");
            SetAnimFlags(TRUE, TRUE);
            return;
        }
        if (mFrame < 100) {
            return;
        }
        u16 facing = mAngle;
        u16 angle = facing - GetAngleTo(&mHeldItem->mPosition);
        if (angle >= 0x4000 && angle <= 0xC000) {
            SetFace(8);
            SetState(OFFERED_ITEM_LOOK_TOWARD_ITEM);
        } else {
            SetFace(8);
            SetState(OFFERED_ITEM_FOLLOW_MOVING_ITEM);
        }
        break;
    }
    case OFFERED_ITEM_LOOK_TOWARD_ITEM:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToHeldItem(0x2000, 0x3F00);
            BlendToNamedAnimation("idle00");
            return;
        }
        if (mFrame >= 180) {
            SetState(OFFERED_ITEM_FOLLOW_MOVING_ITEM);
        }
        break;
    case OFFERED_ITEM_PICK_UP_MOVING_ITEM: {
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_sit00", TRUE);
            UpdateAnimSpeed();
            ResetHeadTurn();
            ShowBalloon(3);
            return;
        }
        int duration = GetPickupDuration(GetAnimation());
        if (mFrame == duration / 2) {
            gSoundManager.StartSeqArc(1, 26, 2);
        }
        PlaceHeldItem();
        if (GetAnimation()->mFinished) {
            SetState(OFFERED_ITEM_REACT_TO_HELD_ITEM);
        }
        break;
    }
    case OFFERED_ITEM_FADE_ITEM_TO_CHARACTER:
        if (mEntered) {
            mEntered = FALSE;
            UpdateAnimSpeed();
            ShowBalloon(3);
            return;
        }
        switch (mStep) {
        case 0:
            Model_SetAlpha(mHeldItem, MATH_CLAMP(31 - mFrame * 4, 0, 31));
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 1: {
            VecFx32 front;
            VecFx32 position = GetJointPosition(JOINT_NECK);
            VEC_Subtract(&camera->mEye, &position, &front);
            VEC_Normalize(&front, &front);
            ScaleVec(0xCCC, &front, &front);
            position.x += front.x;
            position.z += front.z;
            SetVecFields(&mHeldItem->mPosition, position);
            mStep++;
            mFrame = 0;
            ResetHeadTurn();
            break;
        }
        case 2:
            Model_SetAlpha(mHeldItem, MATH_CLAMP(mFrame * 4, 0, 31));
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 3:
            mHeldItem->mPosition.y = mHeldItem->mPosition.y * 98 / 100;
            if (mFrame < 16) {
                return;
            }
            PlayAnimation("i_sit00", TRUE);
            mStep++;
            mFrame = 0;
            break;
        case 4:
            if (mBlendFrames > 0) {
                return;
            }
            gSoundManager.StartSeqArc(1, 26, 2);
            BlendToNamedAnimation("i_wait00");
            ResetHeadTurn();
            mStep++;
            mFrame = 0;
            break;
        case 5:
            PlaceHeldItem();
            if (mBlendFrames <= 0) {
                SetState(OFFERED_ITEM_REACT_TO_HELD_ITEM);
            }
            break;
        }
        break;
    case OFFERED_ITEM_PLACE_ITEM_AT_HAND_HEIGHT:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_sit00", TRUE);
            UpdateAnimSpeed();
            ShowBalloon(3);
            UpdateCameraAngle();
            if (IsFacingCamera()) {
                ResetHeadTurn();
            } else {
                FaceCamera();
                ResetHeadTurn();
                StopHeadTurn();
            }
            mStep = 0;
            mFrame = 0;
            return;
        }
        switch (mStep) {
        case 0: {
            VecFx32 front;
            VecFx32 position = GetJointPosition(JOINT_NECK);
            VEC_Subtract(&camera->mEye, &position, &front);
            VEC_Normalize(&front, &front);
            ScaleVec(0xCCC, &front, &front);
            position.x += front.x;
            position.z += front.z;
            position.y = GetJointPosition(JOINT_L_HAND).y;
            SetVecFields(&mHeldItem->mPosition, position);
            mStep++;
            mFrame = 0;
            break;
        }
        case 1:
            mHeldItem->mPosition.y = GetJointPosition(JOINT_L_HAND).y;
            if (mBlendFrames > 0) {
                return;
            }
            gSoundManager.StartSeqArc(1, 26, 2);
            BlendToNamedAnimation("i_wait00");
            ResetHeadTurn();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            PlaceHeldItem();
            if (mBlendFrames <= 0) {
                SetState(OFFERED_ITEM_REACT_TO_HELD_ITEM);
            }
            break;
        }
        break;
    case OFFERED_ITEM_WALK_TO_RESTING_ITEM:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            mApproachTarget.x = mHeldItem->mPosition.x;
            mApproachTarget.z = mHeldItem->mPosition.z;
            SetTargetFloorPos(mApproachTarget);
            return;
        }
        if (mFrame >= 45) {
            ShowBalloon(3);
        }
        TurnHeadToHeldItem(0xB00, 0x3F00);
        if (WalkToTarget(ScaleBySpeed(0x23D), 0x22, 4)) {
            SetState(OFFERED_ITEM_PICK_UP_RESTING_ITEM);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        break;
    case OFFERED_ITEM_PICK_UP_RESTING_ITEM: {
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_sit00", TRUE);
            ShowBalloon(3);
            UpdateAnimSpeed();
            ResetHeadTurn();
            return;
        }
        int pickupFrame = GetPickupDuration(GetAnimation()) / 2;
        if (mFrame == pickupFrame) {
            gSoundManager.StartSeqArc(1, 26, 2);
        }
        if (mFrame >= pickupFrame) {
            PlaceHeldItem();
        }
        if (GetAnimation()->mFinished) {
            SetState(OFFERED_ITEM_REACT_TO_HELD_ITEM);
        }
        break;
    }
    case OFFERED_ITEM_REACT_TO_HELD_ITEM:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("i_wait00");
            UpdateAnimSpeed();
            UpdateCameraAngle();
            return;
        }
        PlaceHeldItem();
        if (mBlendFrames > 0) {
            return;
        }
        if (mHoldingGift) {
            switch (mGift.mGiftKind) {
            case 0:
                if (IsFacingCamera()) {
                    s64 now = mContext->mClock->mSeconds;
                    if (!CanEat(now, mGift.mItem.InventoryItem::mId)) {
                        SetState(0x44);
                    } else if (mEatLastFood == mGift.mItem.InventoryItem::mId && GetFullness(now) >= 20) {
                        SetState(0x46);
                    } else {
                        SetState(0x29);
                    }
                } else {
                    SetState(0x28);
                }
                break;
            case 1:
                SetState(0x51);
                break;
            case 2:
                SetState(0x57);
                break;
            case 5:
                SetState(0x62);
                break;
            case 6:
                AcceptOfferedGoods(this, 0x67);
                break;
            case 7:
                AcceptOfferedGoods(this, 0x6F);
                break;
            case 8:
                AcceptOfferedGoods(this, 0x72);
                break;
            case 9:
                AcceptOfferedGoods(this, 0x72);
                break;
            case 10:
                AcceptOfferedGoods(this, 0x6D);
                break;
            case 11:
                AcceptOfferedGoods(this, 0x7B);
                break;
            case 12:
                AcceptOfferedGoods(this, 0x83);
                break;
            case 13:
                AcceptOfferedGoods(this, 0x7D);
                break;
            case 14:
                AcceptOfferedGoods(this, 0x7F);
                break;
            case 15:
                AcceptOfferedGoods(this, 0x81);
                break;
            case 16:
                AddUnknown1C4ByTrouble();
                if (IsFacingCamera()) {
                    int item = mGift.mItem.InventoryItem::mId;
                    mReceivedGoods.m[item >> 5] |= 1 << (item & 31);
                    SetState(0x29);
                } else {
                    SetState(0x28);
                }
                break;
            }
        } else {
            SetState(0x48);
        }
        break;
    }
}

// 0x28: walks to the camera holding the food it was given; if it cannot eat (CanEat) 0x44, if it ate the same last
// and is not hungry (fullness 20 or more) 0x46, else 0x29: waits, says 0x100, marks the goods as had, and for food
// (gift kind 0) 0x2A eats ("i_eat00": bites over the animation's length, at most 80 frames), 0x2B finishes ("i_eat01",
// Eat), 0x2C walks back to where it stood (the camera's side) and stands, then 0x2E; other gifts go to 0x4F. 0x2D:
// greets ("greet01", says 0x102), then 0x30 when the speech is over.
void InteractionCharacter::UpdateStates28To2D() {
    Camera *camera = &gCamera;
    FloorPos pos;
    switch (mState) {
    case 0x28:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation("i_walk00");
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            UpdateSpeedScales();
            pos.x = camera->mEye.x;
            pos.z = camera->mEye.z;
            SetTargetFloorPos(pos);
            return;
        }
        PlaceHeldItem();
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        if (!TurnToWalkTarget(0x280, 0)) {
            return;
        }
        if (gGoodsTable[mHeldItem->InventoryItem::mId].mKind == 1) {
            s64 now = mContext->mClock->mSeconds;
            if (!CanEat(now, mGift.mItem.InventoryItem::mId)) {
                SetState(0x44);
            } else if (mEatLastFood == mGift.mItem.InventoryItem::mId && GetFullness(now) >= 20) {
                SetState(0x46);
            } else {
                SetState(0x29);
            }
        } else {
            SetState(0x29);
        }
        break;
    case 0x29:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("i_wait00");
            GetAnimation()->mPlayOnce = FALSE;
            UpdateAnimSpeed();
            Speak(0, 0x100, 0);
            TurnHeadToCamera();
            AddUnknown1C4ByTrouble();
            mReceivedGoods.m[mGift.mItem.InventoryItem::mId >> 5] |= 1 << (mGift.mItem.InventoryItem::mId & 31);
            return;
        }
        PlaceHeldItem();
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        if (mGift.mGiftKind == 0) {
            SetState(0x2A);
        } else {
            SetState(0x4F);
        }
        break;
    case 0x2A:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("i_eat00");
            UpdateAnimSpeed();
            ResetHeadTurn();
            RankLikedItem(mGift.mItem.InventoryItem::mId);
            mEatLastFood = mGift.mItem.InventoryItem::mId;
            mWait = 80;
            mStep = 0;
            const ItemInfo *info = &gGoodsTable[mGift.mItem.InventoryItem::mId];
            if (info->mFlags & 0x10000) {
                if (Random(100) < 50) {
                    mUnknown24E = 0;
                }
            }
            return;
        }
        if (mStep == 0) {
            ModelAnimation *animation = GetAnimation();
            int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
            int wait = frames * 25 / 10;
            if (wait > 80) {
                mWait = wait;
                mUnknown3098 = 0;
                mUnknown309C = 3;
            } else {
                mUnknown3098 = 0;
                int bites = 80 / frames;
                mUnknown309C = bites + 1;
                mWait = bites * frames + frames / 2;
            }
            mStep++;
        }
        PlaceHeldItem();
        ShrinkHeldItemByBite();
        UpdateMouthByAnimation();
        PlayEatSound(mGift.mItem.InventoryItem::mId);
        if (mFrame < mWait) {
            return;
        }
        mHeldItem->Hide();
        mHeldItem = NULL;
        SetState(0x2B);
        break;
    case 0x2B:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(1);
            BlendToNamedAnimation("i_eat01");
            GetAnimation()->mPlayOnce = TRUE;
            return;
        }
        if (!GetAnimation()->mFinished) {
            return;
        }
        Eat(mContext->mClock->mSeconds, mGift.mItem.InventoryItem::mId);
        SetState(0x2C);
        break;
    case 0x2C:
        if (mEntered) {
            mEntered = FALSE;
            pos.x = camera->mEye.x;
            pos.z = camera->mEye.z;
            SetTargetFloorPos(pos);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
                ResetSoundPhase(0);
                mStep = 0;
                return;
            }
            BlendToNamedAnimation("idle00");
            mStep = 2;
            return;
        }
        switch (mStep) {
        case 0:
            MoveAlongAngle();
            PlaySoundOnce(1, 0, 26);
            if (!TurnToWalkTarget(0x280, 0)) {
                return;
            }
            if (mBlendFrames > 0) {
                mStep = 1;
                return;
            }
            BlendToNamedAnimation("idle00");
            mStep = 2;
            return;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("idle00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            mPendingGiftTroubleCheck = TRUE;
            SetState(0x2E);
            break;
        }
        break;
    case 0x2D:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(1);
            BlendToNamedAnimation("greet01");
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = TRUE;
            Speak(0, 0x102, 0);
            return;
        }
        if (GetAnimation()->mFinished) {
            BlendToNamedAnimation("idle00");
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            return;
        }
        if (mTtsPlayer->IsEngineIdle()) {
            SetState(GIFT_WAIT_IN_NEUTRAL_POSE);
        }
        break;
    }
}

enum GiftReactionScriptKind {
    LOOP_WHILE_SPEAKING,
    PLAY_ONCE,
    SPEAK_DURING_ANIMATION,
    SPEAK_BEFORE_ANIMATION,
    SPEAK_AFTER_ANIMATION,
};

struct GiftReactionScript {
    GiftReactionScriptKind kind;
    char firstAnimation[16];
    char secondAnimation[16];
    int firstFace;
    int secondFace;
    int speechFile;
    u32 speechMessage;
    int argumentType;
    int minimumSpeechFrames;
    BOOL hasClosingMessage;
    u32 closingMessage;
};

static const GiftReactionScript sGiftReactionScripts[] = {
    {PLAY_ONCE, "happy00", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 406},
    {PLAY_ONCE, "call00", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 407},
    {PLAY_ONCE, "c_react02", "idle00", 1, 1, 0, 0, 0, 30, TRUE, 408},
    {PLAY_ONCE, "wait02", "idle00", 4, 1, 0, 0, 0, 30, TRUE, 409},
    {PLAY_ONCE, "i_eat02", "idle00", 4, 1, 0, 0, 0, 30, TRUE, 410},
    {PLAY_ONCE, "c_react00", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 413},
    {PLAY_ONCE, "c_react01", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 414},
    {PLAY_ONCE, "c_react02", "idle00", 1, 1, 0, 0, 0, 30, TRUE, 415},
    {PLAY_ONCE, "wait02", "idle00", 4, 1, 0, 0, 0, 30, TRUE, 416},
    {PLAY_ONCE, "c_react03", "idle00", 4, 1, 0, 0, 0, 30, TRUE, 417},
    {PLAY_ONCE, "c_react00", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 421},
    {PLAY_ONCE, "c_react03", "idle00", 4, 1, 0, 0, 0, 30, TRUE, 422},
    {PLAY_ONCE, "call00", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 419},
    {PLAY_ONCE, "wait02", "idle00", 1, 1, 0, 0, 0, 30, TRUE, 420},
    {PLAY_ONCE, "call00", "idle00", 2, 1, 0, 0, 0, 30, TRUE, 419},
    {PLAY_ONCE, "wait02", "idle00", 1, 1, 0, 0, 0, 30, TRUE, 420},
    {SPEAK_BEFORE_ANIMATION, "idle00", "happy00", 2, 2, 2, 107, 1, 30, FALSE, 0},
    {LOOP_WHILE_SPEAKING, "idle00", "idle00", 1, 1, 0, 258, 0, 30, FALSE, 0},
    {LOOP_WHILE_SPEAKING, "idle00", "idle00", 1, 1, 0, 258, 0, 30, FALSE, 0},
    {LOOP_WHILE_SPEAKING, "idle00", "idle00", 1, 1, 0, 258, 0, 30, FALSE, 0},
    {PLAY_ONCE, "greet01", "idle00", 2, 1, 0, 258, 0, 30, FALSE, 0},
    {SPEAK_DURING_ANIMATION, "greet01", "idle00", 2, 1, 0, 258, 0, 30, FALSE, 0},
    {SPEAK_BEFORE_ANIMATION, "idle00", "greet01", 2, 2, 0, 258, 0, 30, FALSE, 0},
    {SPEAK_AFTER_ANIMATION, "greet01", "idle00", 2, 2, 0, 258, 0, 30, FALSE, 0},
};

void InteractionCharacter::UpdateGiftReactionStates() {
    switch (mState) {
    case GIFT_WAIT_BEFORE_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        mWait = 30;
        if (mFrame >= mWait) {
            SetState(GIFT_WAIT_IN_NEUTRAL_POSE);
        }
        return;
    case GIFT_WAIT_WITH_SURPRISED_FACE:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            mFrame = 0;
            mStep = 0;
            return;
        }
        mWait = 20;
        if (mFrame >= mWait) {
            SetState(GIFT_WAIT_IN_NEUTRAL_POSE);
        }
        return;
    case GIFT_WAIT_IN_NEUTRAL_POSE:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(1);
            PlayAnimation("idle00", FALSE);
            SetAnimSpeed(FX32_ONE);
        }
        return;
    case GIFT_PLAY_REACTION_SCRIPT:
        switch (sGiftReactionScripts[mGiftReaction].kind) {
        case LOOP_WHILE_SPEAKING:
            if (mEntered) {
                SetFace(sGiftReactionScripts[mGiftReaction].firstFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].firstAnimation, FALSE);
                SetAnimSpeed(FX32_ONE);
                Speak(sGiftReactionScripts[mGiftReaction].speechFile,
                      sGiftReactionScripts[mGiftReaction].speechMessage, 1,
                      const_cast<int *>(&sGiftReactionScripts[mGiftReaction].argumentType), mGiftSpeechArguments, 0);
                mGiftSpeechFrames = 0;
                mEntered = FALSE;
                return;
            }
            mGiftSpeechFrames++;
            if (mTtsPlayer->IsEngineIdle() && mGiftSpeechFrames >= sGiftReactionScripts[mGiftReaction].minimumSpeechFrames) {
                SetState(GIFT_SHOW_SCRIPT_MESSAGE);
            }
            return;
        case PLAY_ONCE:
            if (mEntered) {
                SetFace(sGiftReactionScripts[mGiftReaction].firstFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].firstAnimation, TRUE);
                SetAnimSpeed(FX32_ONE);
                mEntered = FALSE;
                return;
            }
            if (GetAnimation()->mFinished) {
                SetState(GIFT_SHOW_SCRIPT_MESSAGE);
            }
            return;
        case SPEAK_DURING_ANIMATION:
            if (mEntered) {
                SetFace(sGiftReactionScripts[mGiftReaction].firstFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].firstAnimation, TRUE);
                SetAnimSpeed(FX32_ONE);
                Speak(sGiftReactionScripts[mGiftReaction].speechFile,
                      sGiftReactionScripts[mGiftReaction].speechMessage, 1,
                      const_cast<int *>(&sGiftReactionScripts[mGiftReaction].argumentType), mGiftSpeechArguments, 0);
                mGiftSpeechFrames = 0;
                mGiftFirstAnimationFinished = FALSE;
                mGiftSpeechFinished = FALSE;
                mEntered = FALSE;
                return;
            }
            if (!mGiftFirstAnimationFinished && GetAnimation()->mFinished) {
                SetFace(sGiftReactionScripts[mGiftReaction].secondFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].secondAnimation, FALSE);
                mGiftFirstAnimationFinished = TRUE;
            }
            if (!mGiftSpeechFinished) {
                mGiftSpeechFrames++;
                if (mTtsPlayer->IsEngineIdle() && mGiftSpeechFrames >= sGiftReactionScripts[mGiftReaction].minimumSpeechFrames) {
                    mGiftSpeechFinished = TRUE;
                }
            }
            if (mGiftFirstAnimationFinished && mGiftSpeechFinished) {
                SetState(GIFT_SHOW_SCRIPT_MESSAGE);
            }
            return;
        case SPEAK_BEFORE_ANIMATION:
            if (mEntered) {
                SetFace(sGiftReactionScripts[mGiftReaction].firstFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].firstAnimation, FALSE);
                SetAnimSpeed(FX32_ONE);
                Speak(sGiftReactionScripts[mGiftReaction].speechFile,
                      sGiftReactionScripts[mGiftReaction].speechMessage, 1,
                      const_cast<int *>(&sGiftReactionScripts[mGiftReaction].argumentType), mGiftSpeechArguments, 0);
                mGiftSpeechFrames = 0;
                mGiftFirstAnimationFinished = FALSE;
                mGiftSpeechFinished = FALSE;
                mEntered = FALSE;
                return;
            }
            if (!mGiftSpeechFinished) {
                mGiftSpeechFrames++;
                if (!mTtsPlayer->IsEngineIdle() || mGiftSpeechFrames < sGiftReactionScripts[mGiftReaction].minimumSpeechFrames) {
                    return;
                }
                SetFace(sGiftReactionScripts[mGiftReaction].secondFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].secondAnimation, TRUE);
                mGiftSpeechFinished = TRUE;
                return;
            }
            if (!mGiftFirstAnimationFinished && GetAnimation()->mFinished) {
                SetState(GIFT_SHOW_SCRIPT_MESSAGE);
            }
            return;
        case SPEAK_AFTER_ANIMATION:
            if (mEntered) {
                SetFace(sGiftReactionScripts[mGiftReaction].firstFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].firstAnimation, TRUE);
                SetAnimSpeed(FX32_ONE);
                mGiftSpeechFrames = 0;
                mGiftFirstAnimationFinished = FALSE;
                mGiftSpeechFinished = FALSE;
                mEntered = FALSE;
                return;
            }
            if (!mGiftFirstAnimationFinished) {
                if (!GetAnimation()->mFinished) {
                    return;
                }
                SetFace(sGiftReactionScripts[mGiftReaction].secondFace);
                PlayAnimation(sGiftReactionScripts[mGiftReaction].secondAnimation, FALSE);
                Speak(sGiftReactionScripts[mGiftReaction].speechFile,
                      sGiftReactionScripts[mGiftReaction].speechMessage, 1,
                      const_cast<int *>(&sGiftReactionScripts[mGiftReaction].argumentType), mGiftSpeechArguments, 0);
                mGiftFirstAnimationFinished = TRUE;
                return;
            }
            if (!mGiftSpeechFinished) {
                mGiftSpeechFrames++;
                if (mTtsPlayer->IsEngineIdle() && mGiftSpeechFrames >= sGiftReactionScripts[mGiftReaction].minimumSpeechFrames) {
                    SetState(GIFT_SHOW_SCRIPT_MESSAGE);
                }
            }
            return;
        }
        break;
    case GIFT_SHOW_SCRIPT_MESSAGE:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(1);
            PlayAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
            UpdateAnimSpeed();
            if (sGiftReactionScripts[mGiftReaction].hasClosingMessage) {
                mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
                mContext->mSpeechWindow->mText[0].mHAlign = 1;
                mContext->mSpeechWindow->Show(sGiftReactionScripts[mGiftReaction].closingMessage, SpeechWindow::MODE_FRAMES, 120);
            }
            return;
        }
        if (!mContext->mSpeechWindow->mShown) {
            SetState(INTERACTION_RETURN_TO_WAIT);
        }
        return;
    case INTERACTION_RETURN_TO_WAIT:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            PlayAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
            UpdateAnimSpeed();
        }
        return;
    case GIFT_SATISFIED_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react01", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            ResetHeadTurn();
            StopHeadTurn();
            ShowBalloon(3);
            mStep = 0;
            gSoundManager.StartSeqArc(1, 31, 0);
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(418, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_SATISFIED_WITHOUT_MESSAGE:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react01", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            ResetHeadTurn();
            StopHeadTurn();
            ShowBalloon(3);
            mStep = 0;
            gSoundManager.StartSeqArc(1, 31, 0);
            return;
        }
        if (mStep == 0 && GetAnimation()->mFinished) {
            SetState(0);
        }
        return;
    case GIFT_FAVORITE_FOOD_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            mFavoriteGiftCueIndex = 0;
            mSliding = FALSE;
            mSpinning = FALSE;
            mCameraMoving = FALSE;
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            gSceneManager.SetSoundGroup(0x3C);
            gSoundManager.StartSeq(0, 0x6D);
            gSoundManager.LoadGroup(0x4D);
            mFavoriteGiftStartAngle = mAngle;
            mContext->mCamera->SetState(0);
            SetAngle(0xC000);
            mPos.x = 0;
            mPos.z = 0;
            Character::Update();
            BOOL finished;
            while (AdvanceFavoriteGiftReaction(mFrame, &finished)) {
            }
            return;
        }
        switch (mStep) {
        case 0: {
            BOOL finished;
            while (AdvanceFavoriteGiftReaction(mFrame, &finished)) {
            }
            StopAnimationAtFrame();
            UpdateSpinAndSlide();
            MoveCamera();
            if (gPadInput.mTrigger & PAD_BUTTON_A) {
                finished = TRUE;
                gSoundManager.MoveSeqVolume(0, 0, 30);
                SetFace(2);
                ResetHeadTurn();
                StopHeadTurn();
            }
            if (!finished) {
                return;
            }
            SetAngle(mFavoriteGiftStartAngle);
            mPos.x = 0;
            mPos.z = 0;
            SetNamedAnimation("idle00");
            Character::Update();
            mContext->mCamera->SetState(1);
            mContext->mCamera->ViewFromFront();
            mContext->mLights->Update();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(411, SpeechWindow::MODE_FRAMES, 75);
            mStep++;
            mFrame = 0;
            return;
        }
        case 1:
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            return;
        case 2:
            if (mFrame >= 75) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_LEAST_FAVORITE_FOOD_REACTION: {
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_eat04", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(5);
            mHeadIcons[0].Show();
            mHeadIcons[0].mIconId = 10;
            mHeadIcons[0].Reload();
            mHeadIcons[0].SetMode(3);
            mHeadIconPlaces[0] = ICON_AT_HEAD;
            mHeadIcons[1].Show();
            mHeadIcons[1].mIconId = 11;
            mHeadIcons[1].Reload();
            mHeadIcons[1].SetMode(3);
            mHeadIconPlaces[0] = ICON_AT_HEAD;
            mStep = 0;
            return;
        }
        ModelAnimation *animation = GetAnimation();
        switch (mStep) {
        case 0:
        case 1:
        case 2:
        case 3:
            if (!GetAnimation()->mFinished) {
                return;
            }
            animation->mAnmObj->frame = 100 * FX32_ONE;
            animation->mFinished = FALSE;
            mStep++;
            return;
        case 4:
            if (!GetAnimation()->mFinished) {
                return;
            }
            SetFace(8);
            BlendToNamedAnimation("sit00");
            mStep++;
            return;
        case 5:
            if (mBlendFrames > 0) {
                return;
            }
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(412, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 6:
            if (mFrame < 120) {
                return;
            }
            SetState(INTERACTION_RETURN_TO_WAIT);
            return;
        }
        break;
    }
    case GIFT_LOVE_FOOD_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(406, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_LIKE_FOOD_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("call00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(407, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_NEUTRAL_FOOD_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react02", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(1);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(408, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_DISLIKE_FOOD_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("wait02", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            if (mAnimId != ResourceSet_FindIndexByName((void *)mAnim.mUnknown04, RESOURCE_BCA0,
                                                        sWaitAnimations[gPersonalityKinds[mPersonality]][mMood])) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            } else {
                SetNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            }
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(409, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_HATE_FOOD_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_eat02", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(410, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_LOVE_CLOTHES_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(413, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_LIKE_CLOTHES_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react01", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(414, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_NEUTRAL_CLOTHES_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react02", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(1);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(415, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_DISLIKE_CLOTHES_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("wait02", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            if (mAnimId != ResourceSet_FindIndexByName((void *)mAnim.mUnknown04, RESOURCE_BCA0,
                                                        sWaitAnimations[gPersonalityKinds[mPersonality]][mMood])) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            } else {
                SetNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            }
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(416, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_HATE_CLOTHES_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("c_react03", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(417, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 1:
            if (mFrame >= 120) {
                SetState(INTERACTION_RETURN_TO_WAIT);
            }
            return;
        }
        return;
    case GIFT_SUCCESSFUL_REACTION: {
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            return;
        }
        ModelAnimation *animation = GetAnimation();
        switch (mStep) {
        case 0:
            if (mBlendFrames > 0) {
                return;
            }
            PlayAnimation("c_react00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mHeadIcons[0].Show();
            mHeadIcons[0].mIconId = 9;
            mHeadIcons[0].Reload();
            mHeadIcons[0].SetMode(3);
            mHeadIconPlaces[0] = ICON_AT_BODY;
            mStep++;
            return;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            PlayAnimation("i_eat05", TRUE);
            mStep++;
            return;
        case 2:
            if (!GetAnimation()->mFinished) {
                return;
            }
            animation->mAnmObj->frame = 0;
            animation->mFinished = FALSE;
            mStep++;
            return;
        case 3:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mHeadIcons[0].SetMode(1);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(421, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 4:
            if (mFrame < 120) {
                return;
            }
            SetState(INTERACTION_RETURN_TO_WAIT);
            return;
        }
        break;
    }
    case GIFT_UNSUCCESSFUL_REACTION:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mBlendFrames > 0) {
                return;
            }
            PlayAnimation("sign00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep++;
            return;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(422, SpeechWindow::MODE_FRAMES, 120);
            mStep++;
            mFrame = 0;
            return;
        case 2:
            if (mFrame < 120) {
                return;
            }
            mContext->mSpeechWindow->Hide();
            SetState(INTERACTION_RETURN_TO_WAIT);
            break;
        }
        break;
    }
}

// --- The scene's clock, at 0x30A8C --------------------------------------------------------------------------------







extern "C" {
void ParticleSystem_Draw(ParticleSystem *particles, int unknown); // Draws the particles
void GameData_WriteCharacter(GameData *game, int index, SavedCharacter *character); // Writes a saved character
void DestroyMainFrameHeap(void);
BOOL ArchiveManager_IsIdle(ArchiveLoader *loader);
extern int gGameClock[];
s64 Clock_GetDateTime(int offset, RTCDate *date, RTCTime *time); // The date and time now, and the same in seconds

// Not decompiled yet
extern const u32 sSongGiftMessages[6];        // "You presented enka!" ...: the message of each song genre given (miitouch file)
extern const char *const sWaitAnimations[4][5]; // The standing animations ("wait00".."wait09"), by personality kind and mood
extern const char *const sWalkAnimations[4][5]; // The walking animations ("walk00".."walk10"), by personality kind and mood
extern MATHRandContext16 gRandom;
void MiiData_GetName(CharacterRecord *character, wchar_t *name);
void GameData_ReadCharacter(GameData *game, int index, SavedCharacter *character);
void ScreenControl_SetBlendAlpha(ScreenControl *screens, int a, int b, int c, int d);
void ScreenControl_SetBlendBrightness(ScreenControl *screens, int planes, int level);
}

// --- The scene's character's states 0x44 to 0xB2 (0x02168354 to 0x021722c8) ----------------------------------------

// The character gives back food it will not eat: "I am full" (0x44) or "I ate this a moment ago" (0x46), then
// waits (0x45, 0x47)
void InteractionCharacter::UpdateStates44To47() {
    Camera *camera = &gCamera;
    FloorPos target;

    switch (mState) {
    case 0x44:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_wait00", FALSE);
            UpdateAnimSpeed();
            Speak(0, 0x104, 0);
            TurnHeadToCamera();
            mStep = 0;
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            BlendToNamedAnimation("i_walk00");
            ResetHeadTurn();
            mStep++;
            break;
        case 1:
            MoveAlongAngle();
            if (!TurnToWalkTarget(0x280, 0)) {
                return;
            }
            SetAnimSpeed(0xA66);
            PlayAnimation("i_give00", TRUE);
            TurnHeadToCamera();
            mStep++;
            break;
        case 2:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mFrame = 0;
            mStep++;
            break;
        case 3:
            mWait = 31;
            if (mFrame < mWait) {
                return;
            }
            UpdateAnimSpeed();
            BlendToNamedAnimation("idle00");
            mHeldItem->Hide();
            mHeldItem = NULL;
            mFrame = 0;
            mStep++;
            break;
        case 4:
            mWait = 30;
            if (mFrame < mWait) {
                return;
            }
            SetState(0x45);
            break;
        }
        break;
    case 0x45:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x46:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_wait00", FALSE);
            UpdateAnimSpeed();
            TurnHeadToCamera();
            mStep = 0;
            mFrame = 0;
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            Speak(0, 0x106, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            BlendToNamedAnimation("i_walk00");
            ResetHeadTurn();
            mStep++;
            break;
        case 2:
            MoveAlongAngle();
            if (!TurnToWalkTarget(0x280, 0)) {
                return;
            }
            SetAnimSpeed(0xA66);
            PlayAnimation("i_give00", TRUE);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mFrame = 0;
            mStep++;
            break;
        case 4:
            if (mFrame >= 20) {
                mHeldItem->mVisible = FALSE;
            }
            if (mFrame < 40) {
                return;
            }
            UpdateAnimSpeed();
            BlendToNamedAnimation("idle00");
            mHeldItem->Hide();
            mHeldItem = NULL;
            mFrame = 0;
            mStep++;
            break;
        case 5:
            mWait = 30;
            if (mFrame < mWait) {
                return;
            }
            SetState(0x47);
            break;
        }
        break;
    case 0x47:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    }
}

// The character receives a present from the player: walks to face the camera (0x48), holds it up (0x49) and shows
// what it was in the speech window, takes it (0x4A, then waits in 0x4B), or waits (0x4C); 0x4D holds the last frame
// of holding up and then goes back to state 0; 0x4E speaks a message before taking it
void InteractionCharacter::UpdateStates48To4E() {
    Camera *camera = &gCamera;
    FloorPos target;

    switch (mState) {
    case 0x48:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation("i_walk00");
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            UpdateSpeedScales();
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            return;
        }
        PlaceHeldItem();
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        if (!TurnToWalkTarget(0x280, 0)) {
            return;
        }
        SetState(0x49);
        break;
    case 0x49:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_hoist00", TRUE);
            mHeadIcons[1].Show();
            mHeadIcons[1].mIconId = 4;
            mHeadIcons[1].Reload();
            mHeadIcons[1].SetMode(3);
            mHeadIconPlaces[1] = 3;
            return;
        }
        PlaceHeldItemInHand();
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            u32 message;
            int mode = SpeechWindow::MODE_FRAMES;
            switch (mGift.mGiftKind) {
            case 3:
                message = sSongGiftMessages[mGift.mItem.InventoryItem::mId];
                SetSongSlot(mGift.mItem.InventoryItem::mId, 0xFF);
                mUnknown299 |= 1 << (mGift.mItem.InventoryItem::mId & 0x1F);
                break;
            case 4:
                switch (mGift.mItem.InventoryItem::mId) {
                case 236:
                    message = 0xA5;
                    break;
                case 241:
                    message = 0xA6;
                    break;
                case 243:
                    message = 0xA7;
                    break;
                case 242:
                    message = 0xA8;
                    break;
                case 239:
                    message = 0xA9;
                    break;
                case 240:
                    message = 0xAA;
                    break;
                case 237:
                    message = 0xAB;
                    break;
                case 238:
                    message = 0xAC;
                    break;
                }
                mReceivedGoods.m[mGift.mItem.InventoryItem::mId >> 5] |= 1 << (mGift.mItem.InventoryItem::mId & 0x1F);
                StartLongActWithTool(mGift.mItem.InventoryItem::mId);
                break;
            case 5:
                message = 0xB2;
                mode = SpeechWindow::MODE_MANUAL;
                break;
            case 2:
                message = 0xB0;
                break;
            }
            gSoundManager.StartSeqIfNotPlaying(0, 22);
            mSpeechWindow->mMessageFile = mContext->mMiiTouchMessages;
            mSpeechWindow->mText[0].mHAlign = 1;
            mSpeechWindow->Show(message, mode, 120);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            mWait = 120;
            if (mFrame < mWait) {
                return;
            }
            switch (mGift.mGiftKind) {
            case 3:
            case 4:
                SetState(0x4A);
                break;
            case 5:
                SetState(0x4E);
                break;
            case 2:
                SetState(0x4C);
                break;
            }
            break;
        }
        break;
    case 0x4A:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_get01", TRUE);
            UpdateAnimSpeed();
            ResetHeadTurn();
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0: {
            ModelAnimation *animation = GetAnimation();
            int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
            int half = frames / 2;
            int threeQuarters = frames * 3 / 4;
            if (mFrame < half) {
                PlaceHeldItem();
                mHeldItem->SetScale(((half - mFrame) << FX32_SHIFT) / half);
            } else if (mFrame == half) {
                mHeldItem->Hide();
                mHeldItem = NULL;
            } else if (mFrame == threeQuarters) {
                gSoundManager.StartSeqArc(1, 26, 8);
            } else if (GetAnimation()->mFinished && mFrame > threeQuarters) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
                mStep++;
            }
            break;
        }
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            SetState(0x4B);
            break;
        }
        break;
    case 0x4B:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x4C:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x4D:
        if (mEntered) {
            mEntered = FALSE;
            SetNamedAnimation("i_hoist00");
            ModelAnimation *animation = GetAnimation();
            SetAnimFlagsAndFrame(TRUE, (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) - 1, TRUE);
            return;
        }
        if (mFrame < 30) {
            return;
        }
        SetState(0);
        break;
    case 0x4E:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            Speak(0, 0x11E, 8, 0, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x4A);
        break;
    }
}

// The character receives clothes, an interior or goods it was given, or gives them back:
// 0x4F takes what it holds (as 0x4A) and waits in 0x50;
// 0x51 to 0x54 clothes: it faces the camera, and changes into them behind the curtain (0x52, then state 0x2E) or
// says "I already have these clothes" and gives them back (0x53, then waits in 0x54);
// 0x55, 0x56: it walks to the middle of the room and changes behind the curtain into what it wears;
// 0x57 to 0x61 an interior: it faces the camera and holds it up (0x58, then waits in 0x59), or says "I already have
// this interior" and gives it back (0x5A, 0x5B); 0x5C to 0x61 say what it thinks of its new room, from "I like it
// very much" to "personally it is a bit...", then state 0x33;
// 0x62 to 0x66 another present: it faces the camera, holds it up, speaks of it for 120 frames and takes it.
void InteractionCharacter::UpdateStates4FTo66() {
    Camera *camera = &gCamera;
    FloorPos target;

    switch (mState) {
    case 0x4F:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_get01", TRUE);
            UpdateAnimSpeed();
            ResetHeadTurn();
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0: {
            ModelAnimation *animation = GetAnimation();
            int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
            int half = frames / 2;
            int threeQuarters = frames * 3 / 4;
            if (mFrame < half) {
                PlaceHeldItem();
                mHeldItem->SetScale(((half - mFrame) << FX32_SHIFT) / half);
            } else if (mFrame == half) {
                mHeldItem->Hide();
                mHeldItem = NULL;
            } else if (mFrame == threeQuarters) {
                gSoundManager.StartSeqArc(1, 26, 8);
            } else if (GetAnimation()->mFinished && mFrame > threeQuarters) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
                mStep++;
            }
            break;
        }
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            SetState(0x50);
            break;
        }
        break;
    case 0x50:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x51:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            if ((mOwnedClothes.m[mGift.mItem.InventoryItem::mId >> 5] >> (mGift.mItem.InventoryItem::mId & 0x1F)) & 1) {
                SetState(0x53);
            } else {
                SetState(0x52);
            }
            break;
        }
        break;
    case 0x52:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation("i_wait00");
            UpdateAnimSpeed();
            mCover.SetKind(InteractionCover::KIND_CURTAIN);
            mCover.SetPosition(mPos, mAnim.mRotY);
            mCover.Appear();
            gSoundManager.StartSeqArc(1, 10, 1);
            if (Random(100) < 50) {
                mUnknown24E = 1;
            }
            return;
        }
        switch (mStep) {
        case 0:
            PlaceHeldItem();
            if (!mCover.HasAppeared()) {
                return;
            }
            mHeldItem->Hide();
            mHeldItem = NULL;
            mCover.PlayWait();
            mFrame = 0;
            mStep++;
            break;
        case 1:
            mWait = 52;
            if (mFrame == 10 || mFrame == 36) {
                gSoundManager.StartSeqArc(1, 10, 2);
            }
            if (mFrame < mWait) {
                return;
            }
            mClothesId = mGift.mItem.InventoryItem::mId;
            OwnClothes(mGift.mItem.InventoryItem::mId);
            AddUnknown1C4ByTrouble();
            ModelResources_ReleaseModel(gModelResources, 0);
            ArchiveManager_Unmount(&gArchiveManager, mArchiveName);
            SetArchive(mArchiveName);
            ArchiveManager_MountCompressed(&gArchiveManager, mArchiveName, mArchivePath, 1);
            ModelResources_SetModel(gModelResources, 0, mModelPath);
            MakeModel(0, 0);
            UpdateBodyColors();
            BlendToNamedAnimation("idle00");
            UpdateAnimSpeed();
            mFrame = 0;
            mStep++;
            break;
        case 2:
            mWait = 52;
            if (mFrame == 10 || mFrame == 36) {
                gSoundManager.StartSeqArc(1, 10, 2);
            }
            if (mFrame < mWait) {
                return;
            }
            mCover.Disappear();
            gSoundManager.StartSeqArc(1, 10, 0);
            mFrame = 0;
            mStep++;
            break;
        case 3:
            if (!mCover.HasDisappeared()) {
                return;
            }
            mCover.mModel.mVisible = FALSE;
            mPendingGiftTroubleCheck = TRUE;
            SetState(0x2E);
            break;
        }
        break;
    case 0x53:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x10A, 0);
            TurnHeadToCamera();
            BlendToNamedAnimation("i_wait00");
            mStep = 0;
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetAnimSpeed(0xA66);
            PlayAnimation("i_give00", TRUE);
            mStep++;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mFrame = 0;
            mStep++;
            break;
        case 2:
            if (mFrame >= 20) {
                mHeldItem->mVisible = FALSE;
            }
            if (mFrame < 40) {
                return;
            }
            mFrame = 0;
            mStep++;
            UpdateAnimSpeed();
            BlendToNamedAnimation("idle00");
            mHeldItem->Hide();
            mHeldItem = NULL;
            break;
        case 3:
            mWait = 30;
            if (mFrame < mWait) {
                return;
            }
            SetState(0x54);
            break;
        }
        break;
    case 0x54:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x55:
        if (mEntered) {
            mEntered = FALSE;
            ShowBalloon(3);
            ResetHeadTurn();
            mApproachTarget.x = 0;
            mApproachTarget.z = 0;
            SetTargetFloorPos(mApproachTarget);
            if (!WalkToTarget(ScaleBySpeed(0x7A), 0x22, 4)) {
                ResetSoundPhase(0);
                BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
                mStep = 0;
                MoveAlongAngle();
            } else {
                target.x = camera->mEye.x;
                target.z = camera->mEye.z;
                SetTargetFloorPos(target);
                MoveAlongAngle();
                if (!TurnToWalkTarget(0x280, 0)) {
                    ResetSoundPhase(0);
                    BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
                    mStep = 1;
                } else {
                    BlendToNamedAnimation("idle00");
                    mStep = 3;
                }
                MoveAlongAngle();
            }
            return;
        }
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (WalkToTarget(ScaleBySpeed(0x7A), 0x22, 4)) {
                target.x = camera->mEye.x;
                target.z = camera->mEye.z;
                SetTargetFloorPos(target);
                mStep++;
            }
            MoveAlongAngle();
            break;
        case 1:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                mStep++;
            }
            MoveAlongAngle();
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("idle00");
            mStep++;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            SetState(0x56);
            break;
        }
        break;
    case 0x56:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 20;
            if (mFrame < mWait) {
                return;
            }
            mCover.SetKind(InteractionCover::KIND_CURTAIN);
            mCover.SetPosition(mPos, mAnim.mRotY);
            mCover.Appear();
            gSoundManager.StartSeqArc(1, 10, 1);
            mStep++;
            break;
        case 1:
            if (!mCover.HasAppeared()) {
                return;
            }
            mCover.PlayWait();
            mFrame = 0;
            mStep++;
            break;
        case 2:
            mWait = 52;
            if (mFrame == 10 || mFrame == 36) {
                gSoundManager.StartSeqArc(1, 10, 2);
            }
            if (mFrame < mWait) {
                return;
            }
            ModelResources_ReleaseModel(gModelResources, 0);
            ArchiveManager_Unmount(&gArchiveManager, mArchiveName);
            SetArchive(mArchiveName);
            ArchiveManager_MountCompressed(&gArchiveManager, mArchiveName, mArchivePath, 1);
            ModelResources_SetModel(gModelResources, 0, mModelPath);
            MakeModel(0, 0);
            UpdateBodyColors();
            mFrame = 0;
            mStep++;
            break;
        case 3:
            mWait = 52;
            if (mFrame == 10 || mFrame == 36) {
                gSoundManager.StartSeqArc(1, 10, 2);
            }
            if (mFrame < mWait) {
                return;
            }
            mCover.Disappear();
            gSoundManager.StartSeqArc(1, 10, 0);
            mFrame = 0;
            mStep++;
            break;
        case 4:
            if (!mCover.HasDisappeared()) {
                return;
            }
            mCover.mModel.mVisible = FALSE;
            SetState(0);
            break;
        }
        break;
    case 0x57:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation("i_walk00");
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            UpdateSpeedScales();
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            return;
        }
        PlaceHeldItem();
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        if (!TurnToWalkTarget(0x280, 0)) {
            return;
        }
        if (mOwnedInteriors[mGift.mItem.InventoryItem::mId >> 5] & (1 << (mGift.mItem.InventoryItem::mId & 0x1F))) {
            SetState(0x5A);
        } else {
            SetState(0x58);
        }
        break;
    case 0x58:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_hoist00", TRUE);
            AddUnknown1C4ByTrouble();
            return;
        }
        PlaceHeldItemInHand();
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            gSoundManager.StartSeqArc(1, 10, 20);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            mWait = 60;
            if (mFrame < mWait) {
                return;
            }
            SetState(0x59);
            break;
        }
        break;
    case 0x59:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x5A:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x116, 0);
            TurnHeadToCamera();
            BlendToNamedAnimation("i_wait00");
            mStep = 0;
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetAnimSpeed(0xA66);
            PlayAnimation("i_give00", TRUE);
            mStep++;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mFrame = 0;
            mStep++;
            break;
        case 2:
            if (mFrame >= 20) {
                mHeldItem->mVisible = FALSE;
            }
            if (mFrame < 40) {
                return;
            }
            mFrame = 0;
            mStep++;
            UpdateAnimSpeed();
            BlendToNamedAnimation("idle00");
            mHeldItem->Hide();
            mHeldItem = NULL;
            break;
        case 3:
            mWait = 30;
            if (mFrame < mWait) {
                return;
            }
            SetState(0x5B);
            break;
        }
        break;
    case 0x5B:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x5C:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x10C, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x5D:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x10C, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x5E:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x10E, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x5F:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x110, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x60:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x112, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x61:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x114, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x62:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation("i_walk00");
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            UpdateSpeedScales();
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            return;
        }
        PlaceHeldItem();
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        if (!TurnToWalkTarget(0x280, 0)) {
            return;
        }
        SetState(0x63);
        break;
    case 0x63:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_hoist00", TRUE);
            return;
        }
        PlaceHeldItemInHand();
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 1:
            mWait = 30;
            if (mFrame < mWait) {
                return;
            }
            SetState(0x64);
            break;
        }
        break;
    case 0x64:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x11E, 8, 0, 0);
            mFrame = 0;
            return;
        }
        if (mFrame < 120) {
            return;
        }
        SetState(0x65);
        break;
    case 0x65:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("i_get01", TRUE);
            UpdateAnimSpeed();
            ResetHeadTurn();
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0: {
            ModelAnimation *animation = GetAnimation();
            int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
            int half = frames / 2;
            int threeQuarters = frames * 3 / 4;
            if (mFrame < half) {
                PlaceHeldItem();
                mHeldItem->SetScale(((half - mFrame) << FX32_SHIFT) / half);
            } else if (mFrame == half) {
                mHeldItem->Hide();
                mHeldItem = NULL;
            } else if (mFrame == threeQuarters) {
                gSoundManager.StartSeqArc(1, 26, 8);
            } else if (GetAnimation()->mFinished && mFrame > threeQuarters) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
                mStep++;
            }
            break;
        }
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            SetState(0x66);
            break;
        }
        break;
    case 0x66:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    }
}

// What the character does with a present it has been given, by the present (the trouble messages it speaks):
// 0x67 the camera ("I'll go and take a picture": the screen fades out, it comes back holding the photo, scene
// 0xBF shows it); 0x68 "The title is ..."; 0x69 to 0x6C what it says to the player's opinion of the photo;
// 0x6D a present to try out ("Please try it", scene 0x55); 0x6E it wakes with a start ("What was I doing just now?");
// 0x6F the bath ("I'll go and take a bath", scene 0xB0) and 0x70, 0x71 "That was refreshing";
// 0x72 food: it eats, in bites, then 0x73 or 0x77 by what the food was; 0x74 to 0x7A medicine for a cold (the
// sound group changes and a message shows what it did, then "I feel the fever has gone down", "Quite bitter", "I
// feel much better", "A strange taste"); 0x7B, 0x7C the fan ("I'll cool off", scene 0x54, "Nicely cooled");
// 0x7D, 0x7E the music box (scene 0xA3); 0x7F, 0x80 cooking (scene 0xAA); 0x81, 0x82 an experience (scene 0x22);
// 0x83 to 0x85 an outing it is sent on, alone (scene 0x78) or with a partner (scene 0x79), "Here is a souvenir".
void InteractionCharacter::UpdateStates67To85() {
    Camera *camera = &gCamera;
    FloorPos target;
    int brightness;

    switch (mState) {
    case 0x67:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x12E, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSoundManager.MoveSeqVolume(0, 0, 30);
            mStep++;
            mFrame = 0;
            break;
        case 4:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, brightness);
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            mHeldItem->Hide();
            mHeldItem = NULL;
            SetNamedAnimation("idle00");
            break;
        case 5:
            if (mFrame == 32) {
                gSoundManager.StartSeqArc(1, 10, 18);
            }
            if (mFrame == 170) {
                gSoundManager.MoveSeqVolume(0, 127, 30);
            }
            if (mFrame < 192) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 6:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, 16 - brightness);
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            ScreenControl_SetBlendAlpha(&gScreenControl, 4, 17, 8, 8);
            break;
        case 7:
            if (mFrame < 40) {
                return;
            }
            Speak(0, 0x130, 0);
            TurnHeadToCamera();
            mStep++;
            mFrame = 0;
            break;
        case 8:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            UpdateAnimSpeed();
            PlayAnimation("i_give01", TRUE);
            mContext->mPhysics->TakeFreeItem(&mHeldItem);
            mHeldItem->ChangeItem(250);
            mHeldItem->mVisible = FALSE;
            mStep++;
            mFrame = 0;
            break;
        case 9:
            if (!GetAnimation()->mFinished) {
                ModelAnimation *animation = GetAnimation();
                int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
                int quarter = frames / 4;
                int half = frames / 2;
                if (mFrame == quarter) {
                    gSoundManager.StartSeqArc(1, 26, 8);
                } else if (mFrame == half) {
                    fx32 scale = ((mFrame - half + 1) << FX32_SHIFT) / (frames - half);
                    mHeldItem->SetScale(scale);
                    mHeldItem->mVisible = TRUE;
                    PlaceHeldItem(scale);
                } else if (mFrame > half) {
                    fx32 scale = ((mFrame - half + 1) << FX32_SHIFT) / (frames - half);
                    mHeldItem->SetScale(scale);
                    PlaceHeldItem(scale);
                }
            } else {
                PlayAnimation("i_give00", TRUE);
                SetAnimSpeed(0xA66);
                mHeldItem->SetScale(FX32_ONE);
                PlaceHeldItem();
                mFrame = 0;
                mStep++;
            }
            break;
        case 10:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mFrame = 0;
            mStep++;
            gSoundManager.StartSeqArc(1, 10, 19);
            break;
        case 11:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, brightness);
            if (mFrame < 8) {
                return;
            }
            mFrame = 0;
            mStep++;
            break;
        case 12:
            if (mFrame < 32) {
                return;
            }
            gSceneManager.RequestScene(0xBF);
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x68:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x132, 7, 0, 2);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x69:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            mFrame = 0;
            TurnHeadToCamera();
            SetFace(2);
            mContext->mTtsPlayer->StopEngine();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 45) {
                return;
            }
            Speak(0, 0x134, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x6A:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            mFrame = 0;
            TurnHeadToCamera();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x136, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x6B:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            mFrame = 0;
            TurnHeadToCamera();
            SetFace(6);
            mContext->mTtsPlayer->StopEngine();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 60) {
                return;
            }
            Speak(0, 0x138, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x6C:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            mFrame = 0;
            TurnHeadToCamera();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x13A, 2, mIndex, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x6D:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            mFrame = 0;
            mStep++;
            break;
        case 3:
            if (mFrame < 30) {
                return;
            }
            mFrame = 0;
            mStep++;
            mHeadTurn = 1;
            mHeadRoll = 0xF500;
            break;
        case 4:
            if (mFrame < 70) {
                return;
            }
            TurnHeadToCamera();
            mFrame = 0;
            mStep++;
            break;
        case 5:
            if (mFrame < 50) {
                return;
            }
            Speak(0, 0x124, 0);
            mStep++;
            break;
        case 6:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSceneManager.RequestScene(0x55);
            for (u8 i = 0; i < 12; i++) {
                gSceneMemory.mCharacters[i] = 0xFF;
            }
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x6E:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(6);
            BlendToNamedAnimation("idle00");
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            ResetHeadTurn();
            StopHeadTurn();
            mTouchNewsKind = 0;
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 120;
            if (mFrame < mWait) {
                return;
            }
            SetFace(5);
            SetFace(5);
            SetAnimFlags(TRUE, TRUE);
            mStep += 2;
            mLipSync = FALSE;
            Speak(0, 0x126, 0);
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 80) {
                return;
            }
            mLipSync = TRUE;
            SetFace(8);
            SetAnimFlags(FALSE, FALSE);
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (mFrame < 15) {
                return;
            }
            TurnHeadToCamera();
            mStep++;
            mFrame = 0;
            break;
        case 4:
            mWait = 60;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x128, 0);
            mStep++;
            break;
        case 5:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0);
            break;
        }
        break;
    case 0x6F:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x12A, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            ClearMoodIfTroubleOfKind8();
            gSceneManager.RequestScene(0xB0);
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x70:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x12C, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0);
            break;
        }
        break;
    case 0x71:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x12C, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x72:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            ShowBalloon(3);
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x100, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3: {
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            BlendToNamedAnimation("i_eat00");
            UpdateAnimSpeed();
            ResetHeadTurn();
            ModelAnimation *animation = GetAnimation();
            int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
            int length = frames * 25 / 10;
            if (length > 80) {
                mWait = length;
                mUnknown3098 = 0;
                mUnknown309C = 3;
            } else {
                mWait = 80;
                mUnknown3098 = 0;
                mUnknown309C = 80 / frames + 1;
                mWait = 80 / frames * frames + frames / 2;
            }
            mFrame = 0;
            mStep++;
            break;
        }
        case 4:
            PlaceHeldItem();
            ShrinkHeldItemByBite();
            UpdateMouthByAnimation();
            PlayBiteSound();
            if (mFrame < mWait) {
                return;
            }
            mHeldItem->Hide();
            mHeldItem = NULL;
            BlendToNamedAnimation(sWaitAnimations[ToPersonalityKind(mPersonality)][0]);
            mStep++;
            break;
        case 5:
            if (mBlendFrames > 0) {
                return;
            }
            switch (mGift.mGiftKind) {
            case 8:
                SetState(0x73);
                break;
            case 9:
                SetState(0x77);
                break;
            }
            break;
        }
        break;
    case 0x73:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x74:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            gSoundManager.StopSeq(0, 1);
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 90) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x75);
            gSoundManager.StartSeq(0, 0x85);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1B0, SpeechWindow::MODE_MANUAL, 120);
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 150) {
                return;
            }
            Speak(0, 0x14C, 0);
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x75:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            gSoundManager.StopSeq(0, 1);
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 0) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x75);
            gSoundManager.StartSeq(0, 0x85);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1B1, SpeechWindow::MODE_MANUAL, 120);
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 150) {
                return;
            }
            Speak(0, 0x14C, 0);
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x76:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 90) {
                return;
            }
            Speak(0, 0x14E, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x77:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x78:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            gSoundManager.StopSeq(0, 1);
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 90) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x76);
            gSoundManager.StartSeq(0, 0x86);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1B2, SpeechWindow::MODE_MANUAL, 120);
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 180) {
                return;
            }
            Speak(0, 0x150, 0);
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x79:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            gSoundManager.StopSeq(0, 1);
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 0) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x76);
            gSoundManager.StartSeq(0, 0x86);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1B3, SpeechWindow::MODE_MANUAL, 120);
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 180) {
                return;
            }
            Speak(0, 0x150, 0);
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x7A:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 90) {
                return;
            }
            Speak(0, 0x152, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x7B:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x13C, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSceneManager.RequestScene(0x54);
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x7C:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x13E, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x7D:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x144, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            ClearMoodIfTroubleOfKind8();
            gSceneManager.RequestScene(0xA3);
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x7E:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x146, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x7F:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x148, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSceneManager.RequestScene(0xAA);
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x80:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x14A, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x81:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x140, 0);
            TurnHeadToCamera();
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            mStep++;
            mFrame = 0;
            gSoundManager.MoveSeqVolume(0, 0, 40);
            break;
        case 4:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, brightness);
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 5:
            if (mFrame < 32) {
                return;
            }
            for (u8 i = 0; i < 12; i++) {
                gSceneMemory.mCharacters[i] = 0xFF;
            }
            gSceneManager.RequestScene(0x22);
            gSceneMemory.mCharacters[0] = mIndex;
            break;
        }
        break;
    case 0x82:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x142, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x83:
        if (mEntered) {
            mEntered = FALSE;
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            if (!TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation("i_walk00");
                ResetSoundPhase(0);
                mStep = 0;
            } else {
                BlendToNamedAnimation("i_wait00");
                mStep = 2;
            }
            UpdateAnimSpeed();
            return;
        }
        PlaceHeldItem();
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                if (mBlendFrames <= 0) {
                    BlendToNamedAnimation("i_wait00");
                    mStep = 2;
                } else {
                    mStep++;
                }
            }
            MoveAlongAngle();
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("i_wait00");
            mStep++;
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            Speak(0, 0x154, 0);
            TurnHeadToCamera();
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            Speak(0, 0x156, 0);
            mStep++;
            break;
        case 4: {
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            ClearMoodIfTroubleOfCategory4OrKind8();
            int partner = ChooseOutingPartner();
            if (partner != -1) {
                gSceneManager.RequestScene(0x79);
                gSceneMemory.mCharacters[0] = mIndex;
                gSceneMemory.mCharacters[1] = partner;
            } else {
                gSceneManager.RequestScene(0x78);
                gSceneMemory.mCharacters[0] = mIndex;
            }
            break;
        }
        }
        break;
    case 0x84:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            Speak(0, 0x158, 0);
            mStep++;
            break;
        case 1:
            if (mTtsPlayer->IsEngineIdle()) {
                Speak(0, 0x15A, 0);
                mStep++;
            }
            // fallthrough
        case 2:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x8B);
            break;
        }
        break;
    case 0x85:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            if (gSceneManager.mPreviousSceneId != 0x77) {
                Speak(0, 0x15C, 0);
            } else {
                Speak(0, 0x15E, 0);
            }
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    }
}

static inline void BeginPresentDialogue(InteractionCharacter *character) {
    character->mEntered = FALSE;
    character->mMotion.mHeld = FALSE;
    character->SetFace(8);
    void *resources = (void *)character->mAnim.mUnknown04;
    int kind = gPersonalityKinds[character->mPersonality];
    const char *animation = sWaitAnimations[kind][character->mMood];
    int index = ResourceSet_FindIndexByName(resources, RESOURCE_BCA0, animation);
    character->Character::BlendToAnimation(RESOURCE_BCA0, index);
    AnimModel_FindAnimation(&character->mAnim, RESOURCE_BCA0, character->mAnimId)->mPlayOnce = FALSE;
    character->UpdateAnimSpeed();
    character->mShadowVisible = TRUE;
    character->TurnHeadToCamera();
}

static inline void UpdatePresentGesture(InteractionCharacter *character, int nextState) {
    if (character->mEntered) {
        character->mEntered = FALSE;
        character->PlayAnimation("i_give01", TRUE);
        character->mFrame = 0;
        character->mStep = 0;
        return;
    }
    switch (character->mStep) {
    case 0: {
        ModelAnimation *anim = character->GetAnimation();
        NNSG3dResAnmCommon *resource = (NNSG3dResAnmCommon *)anim->mAnmObj->resAnm;
        int frames = (resource->numFrame * FX32_ONE) / (int)anim->mUnknown10;
        if (character->mFrame == (frames + 1) / 4) {
            gSoundManager.StartSeqArc(1, 26, 8);
            return;
        }
        if (!character->GetAnimation()->mFinished) {
            return;
        }
        character->PlayAnimation("i_give00", TRUE);
        character->TurnHeadToCamera();
        character->mStep++;
        break;
    }
    case 1:
        if (!character->GetAnimation()->mFinished) {
            return;
        }
        character->SetState(nextState);
        break;
    }
}

#pragma push
#pragma opt_propagation off
void InteractionCharacter::UpdateGameAndPresentStates() {
    switch (mState) {
    case 0xB3:
        if (!mEntered) {
            return;
        }
        BeginPresentDialogue(this);
        Speak(0, 0x1C2, 2);
        break;
    case 0xB4:
        if (mEntered) {
            BeginPresentDialogue(this);
            Speak(0, 0x1C4, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0xB5);
        break;
    case 0xB5:
        UpdatePresentGesture(this, 0xB6);
        break;
    case 0xB6:
        if (!mEntered) {
            return;
        }
        mEntered = FALSE;
        PlayAnimation("idle00", FALSE);
        Speak(0, 0x1B6, 2);
        break;
    case 0xB7:
        if (mEntered) {
            mEntered = FALSE;
            mTtsPlayer->StopEngine();
            return;
        }
        if (mFrame == 45) {
            SetFace(8);
        }
        break;
    case 0xB8:
        if (mEntered) {
            BeginPresentDialogue(this);
            Speak(0, 0x1C6, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x8B);
        break;
    case 0xB9:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            void *resources = (void *)mAnim.mUnknown04;
            int kind = gPersonalityKinds[mPersonality];
            const char *animation = sWalkAnimations[kind][1];
            int index = ResourceSet_FindIndexByName(resources, RESOURCE_BCA0, animation);
            Character::BlendToAnimation(RESOURCE_BCA0, index);
            const Camera *camera = &gCamera;
            mApproachTarget.x = camera->mTarget.x;
            mApproachTarget.z = camera->mTarget.z;
            mCameraWalkTarget.x = camera->mEye.x;
            mCameraWalkTarget.z = camera->mEye.z;
            SetTargetFloorPos(mApproachTarget);
            return;
        }
        if (WalkToTarget(ScaleBySpeed(0x7A), 0x22, 4)) {
            SetState(0xBA);
            SetTargetFloorPos(mCameraWalkTarget);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        break;
    case 0xBA:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (TurnToWalkTarget(0x280, 0)) {
            SetState(0xBB);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        break;
    case 0xBB:
        UpdatePresentGesture(this, 0xBC);
        break;
    case 0xBC:
        if (!mEntered) {
            return;
        }
        mEntered = FALSE;
        PlayAnimation("idle00", FALSE);
        Speak(0, 0x1B6, 2);
        break;
    }
}
#pragma pop

static inline void BeginGiftFollowUp(InteractionCharacter *character) {
    character->mEntered = FALSE;
    character->SetFace(8);
    character->BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[character->mPersonality]][character->mMood]);
    character->UpdateAnimSpeed();
    character->GetAnimation()->mPlayOnce = FALSE;
    character->TurnHeadToCamera();
    character->mFrame = 0;
    character->mStep = 0;
}

static inline void UpdateGiftFollowUpSpeech(InteractionCharacter *character, int message) {
    switch (character->mStep) {
    case 0:
        character->mWait = 40;
        if (character->mFrame < character->mWait) {
            return;
        }
        character->mStep++;
        character->Speak(0, message, 0);
        break;
    case 1:
        if (!character->mTtsPlayer->IsEngineIdle()) {
            return;
        }
        character->SetState(0x33);
        break;
    }
}

void InteractionCharacter::UpdateGiftFollowUpStates() {
    switch (mState) {
    case 0xBD:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        UpdateGiftFollowUpSpeech(this, 0x1D0);
        break;
    case 0xBE:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        UpdateGiftFollowUpSpeech(this, 0x1D2);
        break;
    case 0xBF:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        UpdateGiftFollowUpSpeech(this, 0x1D4);
        break;
    case 0xC0:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        SetState(0x33);
        break;
    case 0xC1:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        UpdateGiftFollowUpSpeech(this, 0x1D8);
        break;
    case 0xC2:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        UpdateGiftFollowUpSpeech(this, 0x1DA);
        break;
    case 0xC3:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        if (mFrame < 60) {
            return;
        }
        SetState(0x33);
        break;
    case 0xC4:
        if (mEntered) {
            BeginGiftFollowUp(this);
            return;
        }
        if (mFrame < 60) {
            return;
        }
        SetState(0x33);
        break;
    case 0xC5:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    }
}

// The character's state when the player has touched it, and its talk about its troubles (the trouble messages
// it speaks): 0x86 it stands facing the camera (or walks to face it, 0x88) and, after a while, goes on with what
// it has to say; 0x89..0x8C it hands the player a present; 0x8D, 0x8E it levels up; 0x8F it walks back into place;
// 0x90..0x92 asking how to talk to someone it wants as a friend ("How should I talk?", scene 0xAF), 0x93, 0x94
// whether it became friends; 0x95..0x9C a confession ("How should I confess?", "Should I change first?" with the
// curtain, scene 0x5A), 0x9C "Why do you object?" and its answers 0x9D..0xA0; 0xA1..0xA4 a fight ("Can I have a
// moment?", scene 0xAB, "Then calm this anger", scene 0xB2), 0xA5..0xAB making up, separations and their outcomes
// with a sound and a line in the speech window; 0xAD..0xB0 the word the player teaches it (0xAF repeats it, 0xB0
// stores it as its motto); 0xB1 recovered from heartbreak.
void InteractionCharacter::UpdateStates86ToB2() {
    Camera *camera = &gCamera;
    FloorPos target;
    int brightness;

    switch (mState) {
    case 0x86:
        if (mEntered) {
            mEntered = FALSE;
            UpdateCameraAngle();
            if (IsFacingCamera()) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
                UpdateAnimSpeed();
                TurnHeadToCamera();
            } else {
                SetState(0x88);
            }
            if (mStartBeachChase) {
                gSceneManager.SetSoundGroup(0x37);
                gSoundManager.StartSeqIfNotPlaying(0, 0x62);
            }
        } else if (mFrame == 30) {
            SpeakAboutTrouble();
            StartTroubleProgress();
            if (mStartBeachChase) {
                SetState(0x87);
            }
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        if (mFrame < 60) {
            return;
        }
        if (mSkipTroubleChoices) {
            mSkipTroubleChoices = FALSE;
            SetState(0);
        } else if (IsInTrouble() && gTroubleInfoTables[mTroubleCategory][mTroubleId].kind == 18) {
            SetState(0xAC);
        }
        if (mStartTroubleOuting) {
            GoToTogetherScene();
            return;
        }
        if (mStartInsultExchange) {
            GoToInsultExchange();
            return;
        }
        if (!IsInTrouble()) {
            return;
        }
        if (gTroubleInfoTables[mTroubleCategory][mTroubleId].kind != 6) {
            return;
        }
        GoToWedding();
        break;
    case 0x87:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        if (mStep != 0) {
            return;
        }
        if (gSoundManager.GetSeqTick(0) < 548) {
            return;
        }
        GoToBeachChase();
        break;
    case 0x88:
        if (mEntered) {
            mEntered = FALSE;
            ResetHeadTurn();
            BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            ResetSoundPhase(0);
            UpdateSpeedScales();
            target.x = camera->mEye.x;
            target.z = camera->mEye.z;
            SetTargetFloorPos(target);
            return;
        }
        if (TurnToWalkTarget(0x280, 0)) {
            SetState(0x86);
        }
        MoveAlongAngle();
        PlaySoundOnce(1, 0, 26);
        break;
    case 0x89:
        if (mEntered) {
            mEntered = FALSE;
            mMotion.mHeld = 0;
            SetFace(8);
            PlayAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
            UpdateAnimSpeed();
            mShadowVisible = TRUE;
            TurnHeadToCamera();
            Speak(0, 0x1C9, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x8B);
        break;
    case 0x8A:
        if (mEntered) {
            mEntered = FALSE;
            mMotion.mHeld = 0;
            SetFace(8);
            PlayAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
            UpdateAnimSpeed();
            mShadowVisible = TRUE;
            TurnHeadToCamera();
            Speak(0, 0x1CB, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x8B);
        break;
    case 0x8B:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            UpdateAnimSpeed();
            PlayAnimation("i_give01", TRUE);
            mContext->mPhysics->TakeFreeItem(&mHeldItem);
            mHeldItem->ChangeItem(mGift.mMessage);
            mHeldItem->mVisible = FALSE;
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!GetAnimation()->mFinished) {
                ModelAnimation *animation = GetAnimation();
                int frames = (((NNSG3dResJntAnm *)animation->mAnmObj->resAnm)->numFrame << FX32_SHIFT) / (fx32)animation->mUnknown10 + 1;
                int quarter = frames / 4;
                int half = frames / 2;
                if (mFrame == quarter) {
                    gSoundManager.StartSeqArc(1, 26, 8);
                } else if (mFrame == half) {
                    fx32 scale = ((mFrame - half + 1) << FX32_SHIFT) / (frames - half);
                    mHeldItem->SetScale(scale);
                    mHeldItem->mVisible = TRUE;
                    PlaceHeldItem(scale);
                } else if (mFrame > half) {
                    fx32 scale = ((mFrame - half + 1) << FX32_SHIFT) / (frames - half);
                    mHeldItem->SetScale(scale);
                    PlaceHeldItem(scale);
                }
            } else {
                PlayAnimation("i_give00", TRUE);
                SetAnimSpeed(0xA66);
                mHeldItem->SetScale(FX32_ONE);
                PlaceHeldItem();
                mFrame = 0;
                mStep++;
            }
            break;
        case 1:
            PlaceHeldItem();
            if (!GetAnimation()->mFinished) {
                return;
            }
            SetState(0x8C);
            break;
        }
        break;
    case 0x8C:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x8D:
        if (mEntered) {
            mEntered = FALSE;
            PlayAnimation("levelup00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            ResetHeadTurn();
            mHeadIcons[0].Show();
            mHeadIcons[0].mIconId = 6;
            mHeadIcons[0].Reload();
            mHeadIcons[0].SetMode(3);
            mHeadIconPlaces[0] = ICON_AT_HEAD;
            mHeadIcons[1].Show();
            mHeadIcons[1].mIconId = 7;
            mHeadIcons[1].Reload();
            mHeadIcons[1].SetMode(3);
            mHeadIconPlaces[1] = ICON_AT_BODY;
            return;
        }
        if (mFrame == 1) {
            gSoundManager.StartSeqArc(1, 27, 9);
            gSoundManager.StopSeq(0, 1);
        } else if (GetAnimation()->mFinished) {
            SetFace(9);
            SetState(0x8E);
        }
        break;
    case 0x8E:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0x8F:
        if (mEntered) {
            mEntered = FALSE;
            mMotion.mHeld = 0;
            SetFace(8);
            mShadowVisible = TRUE;
            UpdateCameraAngle();
            if (IsFacingCameraClosely()) {
                PlayAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
                UpdateAnimSpeed();
                mStep = 1;
                return;
            } else {
                PlayAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
                UpdateAnimSpeed();
                ResetSoundPhase(0);
                mCameraWalkTarget = mContext->mCamera->GetEyeFloorPos();
                SetTargetFloorPos(mCameraWalkTarget);
                mStep = 0;
            }
            return;
        }
        switch (mStep) {
        case 0:
            if (TurnToWalkTarget(0x280, 0)) {
                BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
                mStep++;
            }
            MoveAlongAngle();
            PlaySoundOnce(1, 0, 26);
            break;
        case 1:
            if (mBlendFrames > 0) {
                return;
            }
            TurnHeadToCamera();
            mFrame = 0;
            mStep++;
            break;
        case 2:
            if (mFrame >= 35) {
                mStep++;
            }
            break;
        case 3:
            Speak(0, 0x1CD, 0);
            mStep++;
            break;
        case 4:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x8B);
            break;
        }
        break;
    case 0x90:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x160, 2);
        }
        break;
    case 0x91:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x162, 2);
        }
        break;
    case 0x92:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x164, 2);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        gSceneManager.RequestScene(0xAF);
        gSceneMemory.mCharacters[0] = mTroubleTarget;
        gSceneMemory.mCharacters[1] = mIndex;
        break;
    case 0x93:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            gSoundManager.MoveSeqVolume(0, 0, 10);
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x6C);
            gSoundManager.StartSeq(0, 0x7C);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(2);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1A7, SpeechWindow::MODE_FRAMES, 120);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 120) {
                return;
            }
            Speak(0, 0x168, 0);
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x94:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 40) {
                return;
            }
            Speak(0, 0x16A, 0);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0x95:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x16C, 2);
        }
        break;
    case 0x96:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x16E, 2);
        }
        break;
    case 0x97:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x170, 2);
        }
        break;
    case 0x98:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x172, 0);
            mStep = 0;
            mFrame = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            mStep++;
            mFrame = 0;
            gSoundManager.MoveSeqVolume(0, 0, 60);
            break;
        case 1:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, brightness);
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 52) {
                return;
            }
            gSceneManager.RequestScene(0x5A);
            gSceneMemory.mCharacters[0] = mIndex;
            gSceneMemory.mCharacters[1] = mTroubleTarget;
            break;
        }
        break;
    case 0x99:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            mFrame = 0;
            TurnHeadToCamera();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 45) {
                return;
            }
            Speak(0, 0x174, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            mStep++;
            mFrame = 0;
            gSoundManager.MoveSeqVolume(0, 0, 60);
            break;
        case 2:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, brightness);
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (mFrame < 52) {
                return;
            }
            gSceneManager.RequestScene(0x5A);
            gSceneMemory.mCharacters[0] = mIndex;
            gSceneMemory.mCharacters[1] = mTroubleTarget;
            break;
        }
        break;
    case 0x9A:
        if (mEntered) {
            mEntered = FALSE;
            ShowBalloon(3);
            ResetHeadTurn();
            mApproachTarget.x = 0;
            mApproachTarget.z = 0;
            SetTargetFloorPos(mApproachTarget);
            if (!WalkToTarget(ScaleBySpeed(0x7A), 0x22, 4)) {
                ResetSoundPhase(0);
                BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
                mStep = 0;
                MoveAlongAngle();
            } else {
                target.x = camera->mEye.x;
                target.z = camera->mEye.z;
                SetTargetFloorPos(target);
                MoveAlongAngle();
                if (!TurnToWalkTarget(0x280, 0)) {
                    ResetSoundPhase(0);
                    BlendToNamedAnimation(sWalkAnimations[gPersonalityKinds[mPersonality]][mMood]);
                    mStep = 1;
                } else {
                    BlendToNamedAnimation("idle00");
                    mStep = 3;
                }
                MoveAlongAngle();
            }
            return;
        }
        switch (mStep) {
        case 0:
            PlaySoundOnce(1, 0, 26);
            if (WalkToTarget(ScaleBySpeed(0x7A), 0x22, 4)) {
                target.x = camera->mEye.x;
                target.z = camera->mEye.z;
                SetTargetFloorPos(target);
                mStep++;
            }
            MoveAlongAngle();
            break;
        case 1:
            PlaySoundOnce(1, 0, 26);
            if (TurnToWalkTarget(0x280, 0)) {
                mStep++;
            }
            MoveAlongAngle();
            break;
        case 2:
            if (mBlendFrames > 0) {
                return;
            }
            BlendToNamedAnimation("idle00");
            mStep++;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            SetState(0x9B);
            break;
        }
        break;
    case 0x9B:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 20;
            if (mFrame < mWait) {
                return;
            }
            mCover.SetKind(InteractionCover::KIND_CURTAIN);
            mCover.SetPosition(mPos, mAnim.mRotY);
            mCover.Appear();
            gSoundManager.StartSeqArc(1, 10, 1);
            mStep++;
            break;
        case 1:
            if (!mCover.HasAppeared()) {
                return;
            }
            mCover.PlayWait();
            mFrame = 0;
            mStep++;
            break;
        case 2:
            mWait = 52;
            if (mFrame == 10 || mFrame == 36) {
                gSoundManager.StartSeqArc(1, 10, 2);
            }
            if (mFrame < mWait) {
                return;
            }
            ModelResources_ReleaseModel(gModelResources, 0);
            ArchiveManager_Unmount(&gArchiveManager, mArchiveName);
            SetArchive(mArchiveName);
            ArchiveManager_MountCompressed(&gArchiveManager, mArchiveName, mArchivePath, 1);
            ModelResources_SetModel(gModelResources, 0, mModelPath);
            MakeModel(0, 0);
            UpdateBodyColors();
            mFrame = 0;
            mStep++;
            break;
        case 3:
            mWait = 52;
            if (mFrame == 10 || mFrame == 36) {
                gSoundManager.StartSeqArc(1, 10, 2);
            }
            if (mFrame < mWait) {
                return;
            }
            mCover.Disappear();
            gSoundManager.StartSeqArc(1, 10, 0);
            mFrame = 0;
            mStep++;
            break;
        case 4:
            if (!mCover.HasDisappeared()) {
                return;
            }
            mCover.mModel.mVisible = FALSE;
            SetState(0x99);
            break;
        }
        break;
    case 0x9C:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(13);
            BlendToNamedAnimation("idle00");
            mTtsPlayer->StopEngine();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 45) {
                return;
            }
            SetFace(8);
            Speak(0, 0x176, 2);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            mStep++;
            break;
        case 1:
            break;
        }
        break;
    case 0x9D:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x178, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x33);
        break;
    case 0x9E:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x17A, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x33);
        break;
    case 0x9F:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x17C, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x33);
        break;
    case 0xA0:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x17E, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(0x33);
        break;
    case 0xA1:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(10);
            BlendToNamedAnimation(sWaitAnimations[ToPersonalityKind(mPersonality)][1]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            mStep++;
            Speak(0, 0x182, 0);
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSceneManager.RequestScene(0xAB);
            gSceneMemory.mCharacters[0] = mIndex;
            gSceneMemory.mCharacters[1] = mTroubleTarget;
            break;
        }
        break;
    case 0xA2:
        if (mEntered) {
            mEntered = FALSE;
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 10;
            if (mFrame < mWait) {
                return;
            }
            mStep++;
            Speak(0, 0x184, 0);
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0);
            break;
        }
        break;
    case 0xA3:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation(sWaitAnimations[ToPersonalityKind(mPersonality)][0]);
            TurnHeadToCamera();
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            mFrame = 0;
            mStep = 0;
            return;
        }
        if (mFrame < 72) {
            return;
        }
        SetState(0xA4);
        break;
    case 0xA4:
        if (mEntered) {
            mEntered = FALSE;
            BlendToNamedAnimation(sWaitAnimations[ToPersonalityKind(mPersonality)][0]);
            TurnHeadToCamera();
            mHeadIcons[0].SetMode(1);
            mHeadIcons[1].SetMode(1);
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 40;
            if (mFrame < mWait) {
                return;
            }
            mStep++;
            Speak(0, 0x186, 0);
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSceneManager.RequestScene(0xB2);
            gSceneMemory.mCharacters[0] = mTroubleTarget;
            gSceneMemory.mCharacters[1] = mIndex;
            break;
        }
        break;
    case 0xA5:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x6F);
            gSoundManager.StartSeq(0, 0x7F);
            gSoundManager.LoadGroup(0x4D);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1A9, SpeechWindow::MODE_MANUAL, 120);
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (gSoundManager.CountPlayingSeq(0x7F) != 0) {
                return;
            }
            mContext->mSpeechWindow->Hide();
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 4:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x188, 0);
            mStep++;
            break;
        case 5:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xA6:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x70);
            gSoundManager.StartSeq(0, 0x80);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("sign00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep++;
            mFrame = 0;
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1AA, SpeechWindow::MODE_MANUAL, 120);
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (gSoundManager.CountPlayingSeq(0x80) != 0) {
                return;
            }
            mContext->mSpeechWindow->Hide();
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 4:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x18A, 0);
            mStep++;
            break;
        case 5:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xA7:
        if (mEntered) {
            mEntered = FALSE;
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 10;
            if (mFrame < mWait) {
                return;
            }
            mStep++;
            Speak(0, 0x18C, 1, mTroubleTarget, 0);
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            mStep++;
            mFrame = 0;
            gSoundManager.MoveSeqVolume(0, 0, 120);
            break;
        case 2:
            brightness = mFrame * 2;
            if (brightness > 16) {
                brightness = 16;
            } else if (brightness < 0) {
                brightness = 0;
            }
            ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F3F, brightness);
            if (mFrame < 8) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (mFrame < 112) {
                return;
            }
            gSceneManager.RequestScene(0xB3);
            gSceneMemory.mCharacters[0] = mIndex;
            gSceneMemory.mCharacters[1] = mTroubleTarget;
            break;
        }
        break;
    case 0xA8:
        if (mEntered) {
            mEntered = FALSE;
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 45;
            if (mFrame < mWait) {
                return;
            }
            mStep++;
            Speak(0, 0x18E, 0);
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSceneManager.RequestScene(0xB5);
            gSceneMemory.mCharacters[0] = mIndex;
            gSceneMemory.mCharacters[1] = mTroubleTarget;
            break;
        }
        break;
    case 0xA9:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0: {
            if (mFrame < 30) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x71);
            gSoundManager.StartSeq(0, 0x81);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("sign00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep++;
            mFrame = 0;
            SavedCharacter other;
            wchar_t otherName[11];
            wchar_t name[11];
            GameData_ReadCharacter(&gGameData, mTroubleTarget, &other);
            MiiData_GetName(this, name);
            MiiData_GetName(&other, otherName);
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->SetStringArg(name, 0);
            mContext->mSpeechWindow->SetStringArg(otherName, 1);
            mContext->mSpeechWindow->Show(0x1AD, SpeechWindow::MODE_MANUAL, 120);
            break;
        }
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (gSoundManager.CountPlayingSeq(0x81) != 0) {
                return;
            }
            mContext->mSpeechWindow->Hide();
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 4:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x190, 0);
            mStep++;
            break;
        case 5:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xAA:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x72);
            gSoundManager.StartSeq(0, 0x82);
            gSoundManager.LoadGroup(0x4D);
            SetFace(8);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1AB, SpeechWindow::MODE_MANUAL, 120);
            SetFace(8);
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (gSoundManager.CountPlayingSeq(0x82) != 0) {
                return;
            }
            mContext->mSpeechWindow->Hide();
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 4:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x192, 0);
            mStep++;
            break;
        case 5:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xAB:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x73);
            gSoundManager.StartSeq(0, 0x83);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("sign00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(4);
            mStep++;
            mFrame = 0;
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1AA, SpeechWindow::MODE_MANUAL, 120);
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (gSoundManager.CountPlayingSeq(0x83) != 0) {
                return;
            }
            mContext->mSpeechWindow->Hide();
            mStep++;
            mFrame = 0;
            break;
        case 3:
            if (mBlendFrames > 0) {
                return;
            }
            mStep++;
            mFrame = 0;
            break;
        case 4:
            if (mFrame < 20) {
                return;
            }
            Speak(0, 0x194, 0);
            mStep++;
            break;
        case 5:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xAC:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case 0xAD:
        if (mEntered) {
            mEntered = FALSE;
            AskAboutTroubleTarget();
        }
        break;
    case 0xAE:
        if (mEntered) {
            mEntered = FALSE;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            ReplyAboutTroubleTarget();
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xAF:
        if (mEntered) {
            mEntered = FALSE;
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            mWait = 23;
            if (mFrame < mWait) {
                return;
            }
            if (wcslen(mTaughtWord) <= 13) {
                Speak(0, 0x118, 6, 0, 2);
            } else {
                Speak(0, 0x11A, 6, 0, 2);
            }
            mStep++;
            break;
        case 1:
            break;
        }
        break;
    case 0xB0:
        if (mEntered) {
            mEntered = FALSE;
            Speak(0, 0x11C, 0);
            switch (mTroubleId) {
            case 0:
                wcscpy(mMotto, mTaughtWord);
                break;
            case 1:
                wcscpy(mMottos[0], mTaughtWord);
                break;
            case 2:
                wcscpy(mMottos[1], mTaughtWord);
                break;
            case 3:
                wcscpy(mMottos[2], mTaughtWord);
                break;
            case 4:
                wcscpy(mMottos[3], mTaughtWord);
                break;
            }
        } else if (mTtsPlayer->IsEngineIdle()) {
            SetState(0x33);
        }
        break;
    case 0xB1:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            mFrame = 0;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 40) {
                return;
            }
            gSoundManager.SetSeqTrackMuteOnly(0, 0xFFFF, FALSE);
            gSceneManager.SetSoundGroup(0x74);
            gSoundManager.StartSeq(0, 0x84);
            gSoundManager.LoadGroup(0x4D);
            PlayAnimation("levelup00", TRUE);
            SetAnimSpeed(FX32_ONE);
            SetFace(1);
            mStep++;
            mFrame = 0;
            break;
        case 1:
            if (!GetAnimation()->mFinished) {
                return;
            }
            mContext->mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
            mContext->mSpeechWindow->mText[0].mHAlign = 1;
            mContext->mSpeechWindow->Show(0x1B4, SpeechWindow::MODE_FRAMES, 120);
            SetFace(8);
            UpdateAnimSpeed();
            mStep++;
            mFrame = 0;
            break;
        case 2:
            if (mFrame < 120) {
                return;
            }
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            Speak(0, 0x180, 0);
            mStep++;
            break;
        case 3:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case 0xB2:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    }
}

void InteractionBalloon::Draw() {
    mModel.Draw();
}

void InteractionCover::Draw() {
    mModel.Draw();
}

extern "C" {
void ParticleSystem_Draw(ParticleSystem *particles, int unknown); // Draws the particles
void GameData_WriteCharacter(GameData *game, int index, SavedCharacter *character); // Writes a saved character
void DestroyMainFrameHeap(void);
BOOL ArchiveManager_IsIdle(ArchiveLoader *loader);
extern int gGameClock[];
s64 Clock_GetDateTime(int offset, RTCDate *date, RTCTime *time); // The date and time now, and the same in seconds

// Not decompiled yet
}

// --- ov075-e: the character's helpers, its balloon and cover, the scene's clock, input, camera, lights, effects ---

extern "C" {
// The id of an animation of a resource set by its name
int ResourceSet_FindIndexByName(void *resourceSet, u32 resType, const char *name);
void AnimModel_SetSpeed(AnimModel *model, fx32 speed);
void func_0202a5a4(AnimModel *model, fx32 frame);
BOOL LineMeetsSphere(const VecFx32 *origin, const VecFx32 *dir, fx32 radius);
extern VecFx32 gTouchLineDirection; // The direction of the line through the touched point
void GameData_ReadCharacter(GameData *game, int index, SavedCharacter *character);
void Camera_Reset(Camera *camera);
void Camera_UpdateEye(Camera *camera);
void Light_Reset(Light *light);
void Light_SetDirection(Light *light, int unk, u16 angle, int unk2, VecFx32 direction);
void ScaleVec(fx32 scale, const VecFx32 *in, VecFx32 *out);
void Model_SetAlpha(Model *model, int alpha);
}

#define RESOURCE_BTA0 0x30415442 // Texture SRT animation

static inline void BeginTutorialDialogue(InteractionCharacter *character, int turnState) {
    character->mEntered = FALSE;
    character->UpdateCameraAngle();
    if (character->IsFacingCamera()) {
        character->BlendToNamedAnimation(sWaitAnimations[ToPersonalityKind(character->mPersonality)][character->mMood]);
        character->UpdateAnimSpeed();
        character->TurnHeadToCamera();
    } else {
        character->SetState(turnState);
    }
}

static inline void BeginTutorialTurn(InteractionCharacter *character, const Camera *camera, FloorPos &target) {
    character->mEntered = FALSE;
    character->ResetHeadTurn();
    character->BlendToNamedAnimation(sWalkAnimations[ToPersonalityKind(character->mPersonality)][character->mMood]);
    character->UpdateAnimSpeed();
    character->ResetSoundPhase(0);
    character->UpdateSpeedScales();
    target.x = camera->mEye.x;
    target.z = camera->mEye.z;
    character->SetTargetFloorPos(target);
}

static inline void TurnForTutorialDialogue(InteractionCharacter *character, int dialogueState) {
    if (character->TurnToWalkTarget(0x280, 0)) {
        character->SetState(dialogueState);
    }
    character->MoveAlongAngle();
    character->PlaySoundOnce(1, 0, 26);
}

void InteractionCharacter::UpdateOpeningTutorialStates() {
    FloorPos cameraTarget;
    const Camera *camera = &gCamera;
    switch (mState) {
    case STATE_TUTORIAL_INTRODUCTION:
        if (mEntered) {
            mEntered = FALSE;
            SetFace(8);
            BlendToNamedAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood]);
            UpdateAnimSpeed();
            GetAnimation()->mPlayOnce = FALSE;
            TurnHeadToCamera();
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            PlayAnimation("greet01", TRUE);
            Speak(2, 101, 1, 0, 0);
            mStep++;
            break;
        case 1:
            if (GetAnimation()->mFinished) {
                PlayAnimation("idle00", FALSE);
                TurnHeadToCamera();
            }
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0);
            break;
        }
        break;
    case STATE_TUTORIAL_LONELY:
        if (mEntered) {
            BeginTutorialDialogue(this, STATE_TUTORIAL_TURN_FOR_LONELY);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame != 30) {
                return;
            }
            Speak(2, 104, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(STATE_TUTORIAL_LONELY_DONE);
            break;
        }
        break;
    case STATE_TUTORIAL_TURN_FOR_LONELY:
        if (mEntered) {
            BeginTutorialTurn(this, camera, cameraTarget);
            return;
        }
        TurnForTutorialDialogue(this, STATE_TUTORIAL_LONELY);
        break;
    case STATE_TUTORIAL_LONELY_DONE:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case STATE_TUTORIAL_NEW_NEIGHBOR:
        if (mEntered) {
            mEntered = FALSE;
            mStep = 0;
            return;
        }
        switch (mStep) {
        case 0:
            if (mBlendFrames > 0) {
                return;
            }
            SetFace(2);
            PlayAnimation(sWaitAnimations[gPersonalityKinds[mPersonality]][mMood], FALSE);
            UpdateAnimSpeed();
            TurnHeadToCamera();
            mFrame = 0;
            mStep++;
            break;
        case 1:
            if (mFrame < 30) {
                return;
            }
            Speak(2, 107, 1, 1, 0);
            mStep++;
            break;
        case 2:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            gSoundManager.StartSeqArc(1, 31, 0);
            SetFace(2);
            PlayAnimation("happy00", TRUE);
            SetAnimSpeed(FX32_ONE);
            mStep++;
            break;
        case 3:
            if (!GetAnimation()->mFinished) {
                return;
            }
            SetState(0x33);
            break;
        }
        break;
    case STATE_TUTORIAL_FIRST_HUNGER:
        if (mEntered) {
            BeginTutorialDialogue(this, STATE_TUTORIAL_TURN_FOR_FIRST_HUNGER);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame < 30) {
                return;
            }
            Speak(0, 56, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(STATE_TUTORIAL_FIRST_HUNGER_DONE);
            break;
        }
        break;
    case STATE_TUTORIAL_TURN_FOR_FIRST_HUNGER:
        if (mEntered) {
            BeginTutorialTurn(this, camera, cameraTarget);
            return;
        }
        TurnForTutorialDialogue(this, STATE_TUTORIAL_FIRST_HUNGER);
        break;
    case STATE_TUTORIAL_FIRST_HUNGER_DONE:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    case STATE_TUTORIAL_HUNGER_REMINDER:
        if (mEntered) {
            BeginTutorialDialogue(this, STATE_TUTORIAL_TURN_FOR_HUNGER_REMINDER);
            return;
        }
        switch (mStep) {
        case 0:
            if (mFrame != 30) {
                return;
            }
            Speak(2, 122, 0);
            mStep++;
            break;
        case 1:
            if (!mTtsPlayer->IsEngineIdle()) {
                return;
            }
            SetState(0);
            break;
        }
        break;
    case STATE_TUTORIAL_TURN_FOR_HUNGER_REMINDER:
        if (mEntered) {
            BeginTutorialTurn(this, camera, cameraTarget);
            return;
        }
        TurnForTutorialDialogue(this, STATE_TUTORIAL_HUNGER_REMINDER);
        break;
    case STATE_TUTORIAL_VISIT_NEIGHBOR:
        if (mEntered) {
            mEntered = FALSE;
            TurnHeadToCamera();
            Speak(2, 109, 0);
            return;
        }
        if (!mTtsPlayer->IsEngineIdle()) {
            return;
        }
        SetState(STATE_TUTORIAL_VISIT_NEIGHBOR_DONE);
        break;
    case STATE_TUTORIAL_VISIT_NEIGHBOR_DONE:
        if (mEntered) {
            mEntered = FALSE;
        }
        break;
    }
}

// The character's state machine: a new state takes effect at the next update, which sees mEntered set
void InteractionCharacter::SetState(int state) {
    mPrevState = mState;
    mNextState = state;
    mStep = 0;
    mEntered = TRUE;
    mFrame = 0;
}

void InteractionCharacter::ForceState(int state) {
    mNextState = state;
    mState = state;
    mStep = 0;
    mEntered = TRUE;
    mFrame = 0;
}

void InteractionCharacter::ShowBalloon(int state) {
    mBalloon.ChooseContent();
    mBalloon.SetState(state);
}

BOOL InteractionCharacter::IsBalloonTouched() {
    return mBalloon.IsTouched();
}

void InteractionCharacter::UpdateCameraAngle() {
    u16 angle = mAngle;
    mCameraAngle = angle - GetAngleTo(&gCamera.mEye);
}

BOOL InteractionCharacter::IsFacingCameraLoosely() {
    BOOL facing = TRUE;
    if (mCameraAngle >= 0x4000 && mCameraAngle <= 0xC000) {
        facing = FALSE;
    }
    return facing;
}

BOOL InteractionCharacter::IsFacingCamera() {
    BOOL facing = TRUE;
    if (mCameraAngle >= 0x2800 && mCameraAngle <= 0xD800) {
        facing = FALSE;
    }
    return facing;
}

BOOL InteractionCharacter::IsFacingCameraClosely() {
    BOOL facing = TRUE;
    if (mCameraAngle >= 0x1000 && mCameraAngle <= 0xF000) {
        facing = FALSE;
    }
    return facing;
}

// Where a thing thrown from pos with a velocity lands on the floor
FloorPos GetLandingPoint(VecFx32 pos, VecFx32 velocity) {
    int frames = InteractionPhysics::GetFallFrames(pos.y, velocity.y);
    FloorPos landing;
    landing.x = pos.x + velocity.x * frames;
    landing.z = pos.z + velocity.z * frames;
    return landing;
}

void InteractionCharacter::SetGift(InteractionGift *gift) {
    mGift.Set(gift->mKind, gift->mItem.InventoryItem::mId);
}

// What the record's liking of an item (SavedCharacter::GetLiking and the like, 0 to 17) gives: a reaction, 0 (the
// least) to 4, and how much the gift satisfies, by the main program's tables. 18 and 19 are the goods it likes
// most (mFavoriteItem) and least (mDislikedItem).
static const int sGoodsReactions[18] = {19, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 0, 0, 0, 18};

static const int sClothesReactions[16] = {9, 9, 9, 8, 8, 8, 7, 7, 7, 7, 6, 6, 6, 5, 5, 5};

static const int sInteriorReactions[16] = {4, 4, 4, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 0, 0, 0};

extern "C" {
extern const s8 gGoodsSatisfactions[];    // By liking (0x020F8E78)
extern const s8 gClothesSatisfactions[];  // By liking (0x020F8E58)
extern const s8 gInteriorSatisfactions[]; // By liking (0x020F8E68)
}

// How much a gift of goods satisfies: the main program's value by liking, by the size of the food (half, 80% or
// all of it), and a hundredth of the price for goods it likes; at least 40 for its favourite, at most 70
int InteractionCharacter::GetGoodsSatisfaction(int item) {
    int liking = GetLiking(item);
    const ItemInfo *info = &gGoodsTable[(u16)item];
    int percent;
    int value = gGoodsSatisfactions[liking];
    switch (info->mFoodSize) {
    case 0:
        percent = 50;
        break;
    case 1:
        percent = 80;
        break;
    case 2:
        percent = 100;
        break;
    }
    int bonus = (int)info->mPrice / 100;
    if (liking >= 17) {
        value = bonus + value * percent / 100;
        if (value < 40) {
            value = 40;
        }
    } else if (liking > 6) {
        value = bonus + value * percent / 100;
    } else if (liking > 0) {
        value = value * percent / 100;
    }
    if (value > 70) {
        value = 70;
    } else if (value < -100) {
        value = -100;
    }
    return value;
}

int InteractionCharacter::GetGoodsReaction(int item) {
    return sGoodsReactions[GetLiking(item)];
}

int InteractionCharacter::GetClothesSatisfaction(int clothes) {
    return gClothesSatisfactions[GetClothesLiking(clothes)];
}

int InteractionCharacter::GetClothesReaction(int clothes) {
    return sClothesReactions[GetClothesLiking(clothes)];
}

int InteractionCharacter::GetInteriorReaction(int interior) {
    return sInteriorReactions[GetInteriorLiking(interior)];
}

int InteractionCharacter::GetInteriorSatisfaction(int interior) {
    return gInteriorSatisfactions[GetInteriorLiking(interior)];
}

// The record keeps the three goods it liked best of those given (mUnknown292, 0xFF for none), best first. An item
// it likes at least 11 (and that is not its favourite) takes its place among them; TRUE if it did.
BOOL InteractionCharacter::RankLikedItem(int item) {
    int liking = GetLiking(item);
    if (item == mFavoriteItem) {
        liking = 0;
    }
    BOOL ranked = FALSE;
    int slot = 0;
    if (liking >= 11) {
        for (int i = 0; i < 3; i++) {
            if (item == GetUnknown292(i)) {
                ranked = FALSE;
                break;
            }
            if (GetUnknown292(i) == 0xFF) {
                slot = i;
                ranked = TRUE;
                break;
            }
            if (GetLiking(GetUnknown292(i)) < liking) {
                slot = i;
                ranked = TRUE;
                break;
            }
        }
    }
    if (ranked) {
        for (int i = 2; i > slot; i--) {
            SetUnknown292(i, GetUnknown292(i - 1));
        }
        SetUnknown292(slot, item);
    }
    return ranked;
}

// The main program's table of troubles (by category, then id), as far as this file reads it


// 0xC

extern "C" {

}

// In a trouble of kind 1 while still full, mUnknown23C is put back by an hour for every tenth of fullness, and one
void InteractionCharacter::SetUnknown23CFromFullness(s64 now) {
    if (!IsInTrouble()) {
        return;
    }
    if (gTroubleInfoTables[mTroubleCategory][mTroubleId].kind != 1) {
        return;
    }
    if (GetFullness(now) <= 0) {
        return;
    }
    mUnknown23C = now - (mEatFullness / 10 + 1) * 3600;
}

// Three things of the visit add to the record's mUnknown1C4 only once each
void InteractionCharacter::AddUnknown1C4Once0() {
    if (mUnknown1C4Added[0]) {
        return;
    }
    AddUnknown1C4(2);
    mUnknown1C4Added[0] = TRUE;
}

void InteractionCharacter::AddUnknown1C4Once1() {
    if (mUnknown1C4Added[1]) {
        return;
    }
    AddUnknown1C4(5);
    mUnknown1C4Added[1] = TRUE;
}

void InteractionCharacter::AddUnknown1C4Once2() {
    if (mUnknown1C4Added[2]) {
        return;
    }
    AddUnknown1C4(2);
    mUnknown1C4Added[2] = TRUE;
}

void InteractionCharacter::AddUnknown1C4ByTrouble() {
    if (IsInTrouble()) {
        AddUnknown1C4(1);
    } else {
        AddUnknown1C4(2);
    }
}

void InteractionCharacter::ClearMoodIfTroubleOfCategory4OrKind8() {
    if (mMood == 0) {
        return;
    }
    if ((IsInTrouble() && mTroubleCategory == 4) ||
        (IsInTrouble() && gTroubleInfoTables[mTroubleCategory][mTroubleId].kind == 8)) {
        mMood = 0;
    }
}

void InteractionCharacter::ClearMoodIfTroubleOfKind8() {
    if (mMood == 0) {
        return;
    }
    if (!IsInTrouble()) {
        return;
    }
    if (gTroubleInfoTables[mTroubleCategory][mTroubleId].kind == 8) {
        mMood = 0;
    }
}

static inline int TroubleIdOf(SavedCharacter *character) {
    return character->mTroubleId;
}

// The scene's music by the character: 1 asleep, 10 sad (4 in a trouble of kind 6), 11 for mood 2, 5 to 9 and 12
// by the trouble for mood 3, 13 for mood 4; otherwise 3 in a trouble of kind 1, 2 in a trouble with no mood, 0
int InteractionCharacter::ChooseMusic() {
    if (mLongActState == 18 || mLongActState == 15) {
        return 1;
    }
    int mood = mMood;
    if (mood == 1) {
        if (IsInTrouble() && GetTrouble(this)->kind == 6) {
            return 4;
        }
        return 10;
    }
    if (mood == 2) {
        return 11;
    }
    if (mood == 3) {
        if (mTroubleCategory == 1 && (TroubleIdOf(this) == 2 || TroubleIdOf(this) == 3)) {
            return 5;
        }
        if (mTroubleCategory == 4 && mTroubleId == 0) {
            return 6;
        }
        if (mTroubleCategory == 4 && mTroubleId == 3) {
            return 7;
        }
        if (mTroubleCategory == 4 && (TroubleIdOf(this) == 1 || TroubleIdOf(this) == 5 || TroubleIdOf(this) == 6)) {
            return 8;
        }
        if (mTroubleCategory == 4 && mTroubleId == 2) {
            return 9;
        }
        return 12;
    }
    if (mood == 4) {
        return 13;
    }
    if (IsInTrouble() && GetTrouble(this)->kind == 1) {
        return 3;
    }
    if (IsInTroubleWithoutMood()) {
        return 2;
    }
    return 0;
}

// Plays the scene's music of that kind: the room's sequence with some of its tracks muted, or another sequence
void PlayMusic(int music) {
    switch (music) {
    case 0:
        gSceneManager.SetSoundGroup(9);
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x1C0, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 0);
        break;
    case 1:
        gSceneManager.SetSoundGroup(9);
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x1C7, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 0);
        break;
    case 2:
        gSceneManager.SetSoundGroup(9);
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x1BC, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 0);
        break;
    case 3:
        gSceneManager.SetSoundGroup(9);
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x187, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 0);
        break;
    case 4:
        gSceneManager.SetSoundGroup(15);
        gSoundManager.StartSeq(0, 24);
        gSoundManager.StartSeq(1, 25);
        gSoundManager.MoveSeqVolume(1, 0, 0);
        break;
    case 5:
        gSceneManager.SetSoundGroup(9);
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x1C0, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 127);
        break;
    case 6:
        gSceneManager.SetSoundGroup(0x39);
        gSoundManager.StartSeqIfNotPlaying(0, 0x66);
        break;
    case 7:
        gSceneManager.SetSoundGroup(0x39);
        gSoundManager.StartSeqIfNotPlaying(0, 0x66);
        break;
    case 8:
        gSceneManager.SetSoundGroup(0x39);
        gSoundManager.StartSeqIfNotPlaying(0, 0x63);
        break;
    case 9:
        gSceneManager.SetSoundGroup(0x38);
        gSoundManager.StartSeqIfNotPlaying(0, 0x65);
        break;
    case 10:
        gSceneManager.SetSoundGroup(9);
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x43, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 0);
        break;
    case 11:
        gSceneManager.SetSoundGroup(11);
        gSoundManager.StartSeqIfNotPlaying(0, 18);
        break;
    case 12:
        gSceneManager.SetSoundGroup(10);
        gSoundManager.StartSeqIfNotPlaying(0, 17);
        break;
    case 13:
        gSceneManager.SetSoundGroup(12);
        gSoundManager.StartSeqIfNotPlaying(0, 19);
        break;
    }
}

// --- The character's trouble ---------------------------------------------------------------------------------

// The trouble talks' messages: by trouble id (for the progressing trouble), by relation and meter, ...
static const int sTroubleProgressMessages[7] = {242, 244, 246, 248, 250, 252, 254};

// The message about the trouble: by category, from the category's first message, two for each trouble
int InteractionCharacter::GetTroubleMessage() {
    int id = mTroubleId;
    switch (mTroubleCategory) {
    case 0:
        return id * 2;
    case 1:
        return id * 2 + 0xD0;
    case 2:
        return id * 2 + 0x78;
    case 3:
        return id * 2 + 0xB8;
    case 4:
        return id * 2 + 0xE0;
    case 5:
        return id * 2 + 0xC6;
    case 6:
        return id * 2 + 0xD8;
    case 8:
        return id * 2 + 0xB6;
    case 9:
        return id * 2 + 0xEE;
    }
}

void InteractionCharacter::SpeakTroubleProgress() {
    Speak(0, sTroubleProgressMessages[mTroubleId], 0);
}

static const int sTroubleTargetIntroductionMessages[5][5] = {
    {615, 617, 619, 621, 623}, {660, 662, 664, 666, 668}, {705, 707, 709, 711, 713},
    {750, 752, 754, 756, 758}, {795, 795, 795, 795, 795},
};
static const int sTroubleTargetQuestionMessages[5] = {625, 670, 715, 760, 797};

// Its relation to the trouble's target (spouse 0, lover 1, best friend 2, friend 3, none 4, else -1) and how much
// it likes the target (0 the most to 4); with no such character or relation, the trouble talk has nothing to say
void InteractionCharacter::FindTargetRelation() {
    u16 target = mTroubleTarget;
    if (!GameData_CharacterExists(&gGameData, target)) {
        mTroubleTargetRelationType = -1;
    } else {
        switch (mRelationRank[target]) {
        case RELATION_SPOUSES:
            mTroubleTargetRelationType = 0;
            break;
        case RELATION_LOVERS:
            mTroubleTargetRelationType = 1;
            break;
        case RELATION_BEST_FRIENDS:
            mTroubleTargetRelationType = 2;
            break;
        case RELATION_FRIENDS:
            mTroubleTargetRelationType = 3;
            break;
        case RELATION_NONE:
            mTroubleTargetRelationType = 4;
            break;
        default:
            mTroubleTargetRelationType = -1;
            break;
        }
        mTroubleTargetMeterBand = (199 - mRelationMeter[target]) / 40;
        mTroubleTargetMeterBand = MATH_CLAMP(mTroubleTargetMeterBand, 0, 4);
    }
    if (mTroubleTargetRelationType == -1) {
        mSkipTroubleChoices = TRUE;
    } else {
        mSkipTroubleChoices = FALSE;
    }
}

void InteractionCharacter::SpeakAboutTarget() {
    Speak(0, sTroubleTargetIntroductionMessages[mTroubleTargetRelationType][mTroubleTargetMeterBand], 1, mTroubleTarget, 2);
}

void InteractionCharacter::AskAboutTroubleTarget() {
    Speak(0, sTroubleTargetQuestionMessages[mTroubleTargetRelationType], 1, mTroubleTarget, 2);
}

static const int sTroubleTargetReplyMessages[5][5][3] = {
    {{630, 640, 650}, {632, 642, 652}, {634, 644, 654}, {636, 646, 656}, {638, 648, 658}},
    {{675, 685, 695}, {677, 687, 697}, {679, 689, 699}, {681, 691, 701}, {683, 693, 703}},
    {{720, 730, 740}, {722, 732, 742}, {724, 734, 744}, {726, 736, 746}, {728, 738, 748}},
    {{765, 775, 785}, {767, 777, 787}, {769, 779, 789}, {771, 781, 791}, {773, 783, 793}},
    {{802, 804, 806}, {802, 804, 806}, {802, 804, 806}, {802, 804, 806}, {802, 804, 806}},
};

void InteractionCharacter::ReplyAboutTroubleTarget() {
    Speak(0, sTroubleTargetReplyMessages[mTroubleTargetRelationType][mTroubleTargetMeterBand][mTroubleTargetAnswer], 1, mTroubleTarget, 0);
}

void InteractionCharacter::ChooseAfterTouch() {
    if (IsProgressingTroubleInState2()) {
        switch (mTroubleId) {
        case 1:
            if (Random(100) < 100) {
                mStartTroubleOuting = TRUE;
                mSkipTroubleChoices = FALSE;
            }
            return;
        case 4:
            if (Random(100) < 100) {
                mStartInsultExchange = TRUE;
                mSkipTroubleChoices = FALSE;
            }
            return;
        default:
            mSkipTroubleChoices = sChoiceSets[sTroubleChoiceSets[GetTrouble(this)->kind]].mCount == 0;
            return;
        }
    }
    if (IsProgressingTrouble() && mTroubleId == 1) {
        mStartBeachChase = TRUE;
        mSkipTroubleChoices = FALSE;
        return;
    }
    if (IsInTrouble() && GetTrouble(this)->kind == 18) {
        FindTargetRelation();
        return;
    }
    if (IsInTrouble() && GetTrouble(this)->kind == 6) {
        mSkipTroubleChoices = FALSE;
        return;
    }
    mSkipTroubleChoices = sChoiceSets[sTroubleChoiceSets[GetTrouble(this)->kind]].mCount == 0;
}

// Speaks about its trouble: how it is going, about the target of a trouble of kind 18, or the trouble's message
// with the target as its argument
#pragma push
#pragma opt_propagation off
void InteractionCharacter::SpeakAboutTrouble() {
    if (!IsInTrouble()) {
        return;
    }
    int mode;
    if (mSkipTroubleChoices) {
        mode = 0;
    } else {
        mode = 2;
    }
    if (IsProgressingTroubleInState2()) {
        SpeakTroubleProgress();
        return;
    }
    if (IsInTrouble() && GetTrouble(this)->kind == 18) {
        if (mTroubleTargetRelationType != -1) {
            SpeakAboutTarget();
            return;
        }
        Speak(0, 0x328, 0);
        ClearTrouble();
        return;
    }
    u8 id = mTroubleId;
    u8 category = mTroubleCategory;
    const TroubleInfo *trouble = &gTroubleInfoTables[category][id];
    if (trouble->hasTarget == 1) {
        switch (trouble->kind) {
        case 1:
        case 2:
            Speak(0, GetTroubleMessage(), 4, mTroubleTarget, mode);
            break;
        case 3:
            Speak(0, GetTroubleMessage(), 5, mTroubleTarget, mode);
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
            Speak(0, GetTroubleMessage(), 1, mTroubleTarget, mode);
            break;
        case 11:
            Speak(0, GetTroubleMessage(), mode);
            break;
        }
    } else {
        Speak(0, GetTroubleMessage(), mode);
    }
}
#pragma pop

// --- The character's talk ---------------------------------------------------------------------------------------

extern "C" {
// The personalities' kinds (0 to 3), by personality
}

// The tools an entry can require to have been had (InteractionTalkEntry::mItem: goods rows, by the record's bits at
// 0x1C8)
static const int sTalkItems[9] = {0, 236, 241, 243, 242, 239, 240, 237, 238};

static const int sPersonalityBits[16] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768};

static const int sMonthBits[13] = {156, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048};

static const int sHourBits[24] = {8, 8, 8, 8, 8, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4};

static const int sWeekdayBits[7] = {1, 2, 4, 8, 16, 32, 64};

// The days since the last meeting at which each step of InteractionTalkConditions::mElapsed begins
static const u16 sElapsedDays[9] = {0, 0, 7, 14, 21, 28, 51, 81, 111};

// Whether an entry's conditions all hold
BOOL InteractionCharacter::MatchesTalk(const InteractionTalkEntry *entry, RTCDate *date, InteractionTalkConditions *conditions) {
    BOOL matches = TRUE;
    if (!(entry->mSexes & conditions->mSex)) {
        matches = FALSE;
    }
    if (!(entry->mPersonalities & conditions->mPersonality)) {
        matches = FALSE;
    }
    if (!(entry->mMoods & conditions->mMood)) {
        matches = FALSE;
    }
    if (!(entry->mMonths & conditions->mMonth)) {
        matches = FALSE;
    }
    if (!(entry->mHours & conditions->mHour)) {
        matches = FALSE;
    }
    if (!(entry->mWeekdays & conditions->mWeekday)) {
        matches = FALSE;
    }
    if (entry->mDay != 0 && entry->mDay != date->day) {
        matches = FALSE;
    }
    if (entry->mNeedsCharacters == 1 && conditions->mHasCharacters == FALSE) {
        matches = FALSE;
    }
    if (entry->mNeedsFriends == 1 && conditions->mHasFriends == FALSE) {
        matches = FALSE;
    }
    if (entry->mNeedsLover == 1 && conditions->mHasLover == FALSE) {
        matches = FALSE;
    }
    if (entry->mNeedsSpouse == 1 && conditions->mHasSpouse == FALSE) {
        matches = FALSE;
    }
    if (entry->mItem != 0) {
        int item = sTalkItems[entry->mItem];
        if (!((mReceivedGoods.m[item >> 5] >> (item & 31)) & 1)) {
            matches = FALSE;
        }
    }
    if (entry->mElapsed != 0 && entry->mElapsed != conditions->mElapsed) {
        matches = FALSE;
    }
    return matches;
}

static inline RTCTime Midnight() {
    RTCTime time = {0, 0, 0};
    return time;
}

// What the entries are tested against: the character's sex, mood and personality, the month, hour and day of the
// week, how long since the last meeting, and its relations
void InteractionCharacter::GetTalkConditions(RTCDate *date, RTCTime *time, InteractionTalkConditions *conditions) {
    mPersonality = GetPersonality();
    if (MiiData_GetSex(this) == 0) {
        conditions->mSex = 1;
    }
    if (MiiData_GetSex(this) == 1) {
        conditions->mSex = 2;
    }
    conditions->mPersonality = sPersonalityBits[mPersonality];
    switch (mMood) {
    case 0:
        conditions->mMood = 1;
        break;
    case 1:
        conditions->mMood = 2;
        break;
    case 2:
        conditions->mMood = 4;
        break;
    case 3:
        conditions->mMood = 8;
        break;
    case 4:
        conditions->mMood = 16;
        break;
    }
    conditions->mMonth = sMonthBits[date->month];
    conditions->mHour = sHourBits[time->hour];
    conditions->mWeekday = sWeekdayBits[date->week];
    RTCDate meet;
    RTCTime midnight = Midnight();
    GetMeetDate(&meet);
    s64 met = RTC_ConvertDateTimeToSecond(&meet, &midnight);
    int days = (RTC_ConvertDateTimeToSecond(date, time) - met) / 86400;
    if (days < 0) {
        days = 0;
    }
    for (int i = 8; i >= 0; i--) {
        if (sElapsedDays[i] <= days) {
            conditions->mElapsed = i;
            break;
        }
    }
    conditions->mHasCharacters = mCharacterCount >= 3;
    conditions->mHasFriends = mFriendCount >= 2;
    conditions->mHasLover = mLover != -1;
    conditions->mHasSpouse = mSpouse != -1;
}

extern "C" {
// INTERIM: the talk tables by personality kind, with their entry counts (the file's data, laid out at the end)
extern const InteractionTalkEntry *const sFirstTalks[4];   // The first time the player touches the character
extern const int sFirstTalkCounts[4];
extern const InteractionTalkEntry *const sTouchTalks[4];   // Being touched
extern const int sTouchTalkCounts[4];
extern const InteractionTalkEntry *const sRecentTalks[4];  // One time in ten, when they met within the week
extern const int sRecentTalkCounts[4];
extern const InteractionTalkEntry *const sNewsTalks1[4];   // Something to tell (record byte 0x24A) of kind 1
extern const int sNewsTalk1Counts[4];
extern const InteractionTalkEntry *const sNewsTalks2[4];   // of kind 2
extern const int sNewsTalk2Counts[4];
extern const InteractionTalkEntry *const sNewsTalksFE[4];  // of kind 0xFE (and 2 when its birthday is set)
extern const int sNewsTalkFECounts[4];
}

// A random number below max, compared as an int
static inline int Rand(int max) {
    return MATH_Rand16(&gRandom, max);
}

// The two arguments of a message: up to two, while the entry has a type for them. Two friends are picked at
// random for types 16 and 17.
void InteractionCharacter::GetTalkArguments(const InteractionTalkEntry *entry, int *count, int *types, int *values) {
    int friends[2] = {0, 0};
    u16 foods[256];
    int n;
    int wanted = 2;
    for (int i = 0; i < mFriendCount; i++) {
        if (Rand(mFriendCount - i) < wanted) {
            friends[2 - wanted] = mFriends[i];
            wanted--;
        }
    }
    if (Rand(100) < 50) {
        int other = friends[0];
        friends[0] = friends[1];
        friends[1] = other;
    }
    for (*count = 0; (*count == 0 ? entry->mArgType0 : entry->mArgType1) != 0 && *count < 2; (*count)++) {
        types[*count] = *count == 0 ? entry->mArgType0 : entry->mArgType1;
        switch (types[*count]) {
        case 1:
        case 4:
        case 7:
        case 10:
        case 15:
            values[*count] = mIndex;
            break;
        case 14:
            values[*count] = 0;
            break;
        case 13:
            n = 0;
            for (int item = 0; item < 255; item++) {
                int kind = gGoodsTable[(u16)item].mKind;
                if (kind == 1 || kind == 4) {
                    foods[n] = item;
                    n++;
                }
            }
            values[*count] = foods[Rand(n)];
            break;
        case 2:
        case 3:
        case 5:
        case 6:
        case 8:
        case 9:
        case 11:
        case 12:
            values[*count] = 0;
            break;
        case 16:
            values[*count] = friends[0];
            break;
        case 17:
            values[*count] = friends[1];
            break;
        case 18:
            values[*count] = mLover;
            break;
        case 19:
            values[*count] = mSpouse;
            break;
        default:
            values[*count] = 0;
            break;
        }
    }
}

// What the character says when touched: the first time, its first-meeting talk (and the record's bit 0x54.20 is
// set); one time in ten, when they met within the week, a talk of those; otherwise a touch talk. An entry whose
// conditions hold is chosen at random, or the first first-meeting talk if none does.
void InteractionCharacter::ChooseTouchTalk(u32 *message, int *count, int *types, int *values) {
    RTCDate date;
    RTCTime time;
    InteractionTalkConditions conditions;
    const InteractionTalkEntry *entry;
    InteractionClock *clock = mContext->mClock;
    date.year = clock->mDate.year;
    date.month = clock->mDate.month;
    date.day = clock->mDate.day;
    date.week = clock->mDate.week;
    clock = mContext->mClock;
    time.hour = clock->mTime.hour;
    time.minute = clock->mTime.minute;
    time.second = clock->mTime.second;
    GetTalkConditions(&date, &time, &conditions);
    if (!mUnknown054Bit20) {
        int found[33];
        int n = 0;
        int total = sFirstTalkCounts[gPersonalityKinds[mPersonality]];
        int i = 0;
        for (; i < total; i++) {
            if (MatchesTalk(&sFirstTalks[gPersonalityKinds[mPersonality]][i], &date, &conditions)) {
                found[n] = i;
                n++;
            }
        }
        if (n > 0) {
            entry = &sFirstTalks[gPersonalityKinds[mPersonality]][found[MATH_Rand16(&gRandom, n)]];
        } else {
            entry = sFirstTalks[gPersonalityKinds[mPersonality]];
        }
        mUnknown054Bit20 = (u8)(mUnknown054Bit20 + 1);
    } else if (MATH_Rand16(&gRandom, 10) != 0 || conditions.mElapsed != 1) {
        int found[65];
        int n = 0;
        int total = sTouchTalkCounts[gPersonalityKinds[mPersonality]];
        int i = 0;
        for (; i < total; i++) {
            if (MatchesTalk(&sTouchTalks[gPersonalityKinds[mPersonality]][i], &date, &conditions)) {
                found[n] = i;
                n++;
            }
        }
        if (n > 0) {
            entry = &sTouchTalks[gPersonalityKinds[mPersonality]][found[MATH_Rand16(&gRandom, n)]];
        } else {
            entry = sFirstTalks[gPersonalityKinds[mPersonality]];
        }
    } else {
        int found[48];
        int n = 0;
        int total = sRecentTalkCounts[gPersonalityKinds[mPersonality]];
        int i = 0;
        for (; i < total; i++) {
            if (MatchesTalk(&sRecentTalks[gPersonalityKinds[mPersonality]][i], &date, &conditions)) {
                found[n] = i;
                n++;
            }
        }
        if (n > 0) {
            entry = &sRecentTalks[gPersonalityKinds[mPersonality]][found[MATH_Rand16(&gRandom, n)]];
        } else {
            entry = sFirstTalks[gPersonalityKinds[mPersonality]];
        }
    }
    *message = entry->mMessage;
    GetTalkArguments(entry, count, types, values);
}

// Something to tell, of a kind (the record's byte 0x24A): kind 2 becomes 0xFE when the Mii has a birthday set
void InteractionCharacter::ChooseNewsTalk(int kind, u32 *message, int *count, int *types, int *values) {
    RTCDate date;
    RTCTime time;
    InteractionTalkConditions conditions;
    const InteractionTalkEntry *entry;
    int found[393];
    InteractionClock *clock = mContext->mClock;
    date.year = clock->mDate.year;
    date.month = clock->mDate.month;
    date.day = clock->mDate.day;
    date.week = clock->mDate.week;
    clock = mContext->mClock;
    time.hour = clock->mTime.hour;
    time.minute = clock->mTime.minute;
    time.second = clock->mTime.second;
    GetTalkConditions(&date, &time, &conditions);
    int n = 0;
    int total;
    if (kind == 2) {
        int month = GetParameter(PARAM_BIRTH_MONTH);
        int day = GetParameter(PARAM_BIRTH_DAY);
        if (month != 0 && day != 0) {
            kind = 0xFE;
        }
    }
    switch (kind) {
    case 1: {
        total = sNewsTalk1Counts[gPersonalityKinds[mPersonality]];
        for (int i = 0; i < total; i++) {
            if (MatchesTalk(&sNewsTalks1[gPersonalityKinds[mPersonality]][i], &date, &conditions)) {
                found[n] = i;
                n++;
            }
        }
        if (n > 0) {
            entry = &sNewsTalks1[gPersonalityKinds[mPersonality]][found[Rand(n)]];
        } else {
            entry = sFirstTalks[gPersonalityKinds[mPersonality]];
        }
        break;
    }
    case 2: {
        total = sNewsTalk2Counts[gPersonalityKinds[mPersonality]];
        for (int i = 0; i < total; i++) {
            if (MatchesTalk(&sNewsTalks2[gPersonalityKinds[mPersonality]][i], &date, &conditions)) {
                found[n] = i;
                n++;
            }
        }
        if (n > 0) {
            entry = &sNewsTalks2[gPersonalityKinds[mPersonality]][found[Rand(n)]];
        } else {
            entry = sFirstTalks[gPersonalityKinds[mPersonality]];
        }
        break;
    }
    case 0xFE: {
        total = sNewsTalkFECounts[gPersonalityKinds[mPersonality]];
        for (int i = 0; i < total; i++) {
            if (MatchesTalk(&sNewsTalksFE[gPersonalityKinds[mPersonality]][i], &date, &conditions)) {
                found[n] = i;
                n++;
            }
        }
        if (n > 0) {
            entry = &sNewsTalksFE[gPersonalityKinds[mPersonality]][found[Rand(n)]];
        } else {
            entry = sFirstTalks[gPersonalityKinds[mPersonality]];
        }
        break;
    }
    }
    *message = entry->mMessage;
    GetTalkArguments(entry, count, types, values);
}

// Given one of the tools (goods 236 to 243) in a good mood, the character starts the long act of that tool for
// its duration from now; with a partner, the partner starts its own part of it (or stops, for tool 243)
void InteractionCharacter::StartLongActWithTool(int item) {
    if (!Is0Or1(mMood)) {
        return;
    }
    int act = 0;
    int partnerAct = 0;
    BOOL paired = IsLongActPaired();
    mUnknown3094 = FALSE;
    switch (item) {
    case 236:
        if (paired) {
            act = 0x2A;
            partnerAct = 0x29;
        } else {
            act = 5;
        }
        break;
    case 241:
        if (paired) {
            act = 0x1E;
            partnerAct = 0x1D;
        } else {
            act = 10;
        }
        break;
    case 243:
        act = 4;
        break;
    case 242:
        if (paired) {
            act = 0x20;
            partnerAct = 0x1F;
        } else {
            act = 9;
        }
        break;
    case 239:
        if (paired) {
            act = 0x24;
            partnerAct = 0x23;
        } else {
            act = 12;
        }
        break;
    case 240:
        if (paired) {
            act = 0x22;
            partnerAct = 0x21;
        } else {
            act = 1;
        }
        break;
    case 237:
        if (paired) {
            act = 0x28;
            partnerAct = 0x27;
        } else {
            act = 16;
        }
        break;
    case 238:
        if (paired) {
            act = 0x26;
            partnerAct = 0x25;
        } else {
            act = 8;
        }
        break;
    }
    s64 now = mContext->mClock->mSeconds;
    s64 end = now + GetLongActDuration(act, 3);
    mLongActState = act;
    mLongActEnd = end;
    if (!paired) {
        return;
    }
    SavedCharacter partner;
    u8 index = mLongActPartner;
    GameData_ReadCharacter(&gGameData, index, &partner);
    partner.mIndex = index;
    if (item == 243) {
        partner.ClearLongAct();
    } else {
        partner.mLongActState = partnerAct;
        partner.mLongActEnd = end;
    }
    GameData_WriteCharacter(&gGameData, index, &partner);
}

// A progressing trouble whose progress is full is over (state 4): it ends after its cooldown, the mood clears, and
// a long act with a partner ends
void InteractionCharacter::FinishTroubleIfFull(s64 now) {
    BOOL full = FALSE;
    if (IsProgressingTrouble()) {
        if (mTroubleState == 2) {
            if (IsTroubleProgressFull(now)) {
                full = TRUE;
            }
        } else if (mTroubleState == 1) {
            if (IsTroubleProgressFullAt(now, now, mTroubleProgress)) {
                full = TRUE;
            }
        }
    }
    if (!full) {
        return;
    }
    mTroubleState = 4;
    mTroubleEnd = now + GetTrouble(this)->cooldownMinutes * 60;
    mMood = 0;
    ClearLongActOfPair();
}

extern "C" int GameData_GetCharacterSex(GameData *game, int index);

// Who goes out with the character (scene 0x79; none: scene 0x78 alone): not in a trouble of category 4; its
// spouse, lover or best friend; else one of the friends of its own sex it likes most (meter above 119), at random
int InteractionCharacter::ChooseOutingPartner() {
    int partner = -1;
    if (IsInTrouble() && mTroubleCategory == 4) {
    } else if (mSpouse != -1) {
        partner = mSpouse;
    } else if (mLover != -1) {
        partner = mLover;
    } else if (mBestFriend != -1) {
        partner = mBestFriend;
    } else {
        int best = -1;
        u32 bestMeter = 119;
        for (int i = 0; i < 100; i++) {
            if (GameData_CharacterExists(&gGameData, i)) {
                int sex = MiiData_GetSex(this);
                int other = GameData_GetCharacterSex(&gGameData, i);
                if (other == sex && i != mIndex && mRelationRank[i] == RELATION_FRIENDS &&
                    mRelationMeter[i] > bestMeter) {
                    best = i;
                    bestMeter = mRelationMeter[i];
                }
            }
        }
        if (best != -1) {
            u16 candidates[100];
            int count = 0;
            for (int i = 0; i < 100; i++) {
                if (GameData_CharacterExists(&gGameData, i)) {
                    int sex = MiiData_GetSex(this);
                    int other = GameData_GetCharacterSex(&gGameData, i);
                    if (other == sex && i != mIndex && mRelationRank[i] == RELATION_FRIENDS &&
                        mRelationMeter[i] == mRelationMeter[best]) {
                        candidates[count] = i;
                        count++;
                    }
                }
            }
            partner = candidates[Random(count)];
        }
    }
    return partner;
}

// A long act with a partner ends for both: the partner's record is read, cleared and written back
void InteractionCharacter::ClearLongActOfPair() {
    if (IsLongActPaired()) {
        SavedCharacter partner;
        u8 index = mLongActPartner;
        GameData_ReadCharacter(&gGameData, index, &partner);
        partner.mIndex = index;
        partner.ClearLongAct();
        GameData_WriteCharacter(&gGameData, index, &partner);
    }
    ClearLongAct();
}

void InteractionCharacter::ClearLongActOfPairFrom(s64 now) {
    if (IsLongActPaired()) {
        SavedCharacter partner;
        u8 index = mLongActPartner;
        GameData_ReadCharacter(&gGameData, index, &partner);
        partner.mIndex = index;
        partner.ClearLongActFrom(now);
        GameData_WriteCharacter(&gGameData, index, &partner);
    }
    ClearLongActFrom(now);
}

// The saved characters, and the character's friends it likes (rank 1, meter above 100), best friend, lover and
// spouse (meter above 50), for the talk's conditions and arguments
void InteractionCharacter::FindRelations() {
    mCharacterCount = 0;
    mFriendCount = 0;
    mBestFriend = -1;
    mLover = -1;
    mSpouse = -1;
    for (int i = 0; i < 100; i++) {
        mFriends[i] = -1;
    }
    for (int i = 0; i < 100; i++) {
        if (!GameData_CharacterExists(&gGameData, i)) {
            continue;
        }
        mCharacterCount++;
        if (i == mIndex) {
            continue;
        }
        int rank = mRelationRank[i];
        if (rank == RELATION_FRIENDS && mRelationMeter[i] > 100) {
            mFriends[mFriendCount] = i;
            mFriendCount++;
        } else if (rank == RELATION_BEST_FRIENDS && mRelationMeter[i] > 50) {
            mBestFriend = i;
        } else if (rank == RELATION_LOVERS && mRelationMeter[i] > 50) {
            mLover = i;
        } else if (rank == RELATION_SPOUSES && mRelationMeter[i] > 50) {
            mSpouse = i;
        }
    }
}

BOOL InteractionCharacter::HasSomethingToTell() {
    BOOL has = FALSE;
    if (mTouchNewsKind != 0 && mTouchNewsKind != 0xFF) {
        has = TRUE;
    }
    return has;
}

// The record's byte 0x246, which the main program sets by chance as the character falls asleep (long acts 0x12
// and 0xF, SavedCharacter::SetUnknown246ByChance): the balloon then shows a dream
BOOL InteractionCharacter::IsDreaming() {
    return mUnknown246 != 0;
}

void InteractionCharacter::TellNews() {
    if (!HasSomethingToTell()) {
        return;
    }
    u32 message;
    int count;
    int types[2];
    int values[2];
    ChooseNewsTalk(mTouchNewsKind, &message, &count, types, values);
    Speak(1, message, count, types, values, 0);
    switch (mTouchNewsKind) {
    case 1:
        mBirthdayNewsYear = mContext->mClock->mDate.year;
        break;
    case 2:
    case 0xFE:
        break;
    }
    mTouchNewsKind = 0xFF;
}

// The date it was last patted ("PatYear", "PatMonth", "PatDay") becomes today: TRUE if it was another day
BOOL InteractionCharacter::UpdatePatDate() {
    RTCDate *today = &mContext->mClock->mDate;
    BOOL changed = FALSE;
    u32 year = today->year;
    u32 month = today->month;
    u32 day = today->day;
    if (year != mPatYear || month != mPatMonth || day != mPatDay) {
        mPatYear = year;
        mPatMonth = month;
        mPatDay = day;
        changed = TRUE;
    }
    return changed;
}

// A trouble in state 1 starts to progress (state 2) from now
void InteractionCharacter::StartTroubleProgress() {
    if (mTroubleState != 1) {
        return;
    }
    mTroubleState = 2;
    mTroubleStart = mContext->mClock->mSeconds;
}

// One of the activities that are enabled and that there are enough characters for, at random
int InteractionCharacter::ChooseActivity() {
    int candidates[20];
    int count = 0;
    int i;
    for (i = 0; i < 20; i++) {
        if (sActivities[i].mEnabled == 1 && sActivities[i].mMinCharacters <= mCharacterCount) {
            candidates[count] = i;
            count++;
        }
    }
    return candidates[MATH_Rand16(&gRandom, count)];
}

#define gSceneMemoryEx (*(InteractionSceneMemory *)&gSceneMemory)

// The two characters of the next scene, a cleared scratch buffer and the scene's mode
static inline void PrepareTogetherScene(int first, int second, int mode) {
    gSceneMemoryEx.mCharacters[0] = first;
    gSceneMemoryEx.mCharacters[1] = second;
    MI_CpuFill8(&gSceneScratch, 0, 100);
    gSceneMemoryEx.mNextMode = mode;
}

// To scene 0x51 with the character and its trouble's target, mode 3
void InteractionCharacter::GoToBeachChase() {
    PrepareTogetherScene(mIndex, mTroubleTarget, 3);
    gSceneManager.RequestScene(0x51);
}

// To one of three scenes of the character with its trouble's target (mode 4): 0x31 one time in three
// when there are at least four characters, 0x51 one time in three, else 0x34
void InteractionCharacter::GoToTogetherScene() {
    PrepareTogetherScene(mIndex, mTroubleTarget, 4);
    gSceneManager.SetSoundGroup(0x37);
    gSoundManager.StartSeqIfNotPlaying(0, 100);
    int choice = Rand(300);
    if (choice < 100 && mCharacterCount >= 4) {
        gSceneManager.RequestScene(0x31);
    } else if (choice < 200) {
        gSceneManager.RequestScene(0x51);
    } else {
        gSceneManager.RequestScene(0x34);
    }
}

void InteractionCharacter::GoToInsultExchange() {
    gSceneMemory.mCharacters[0] = mIndex;
    gSceneMemory.mCharacters[1] = mTroubleTarget;
    gSceneManager.RequestScene(0x3C);
}

// To the wedding (scene 0xAB, overlay 96) of the character and its trouble's target
void InteractionCharacter::GoToWedding() {
    gSceneMemory.mCharacters[0] = mIndex;
    gSceneMemory.mCharacters[1] = mTroubleTarget;
    gSceneManager.RequestScene(0xAB);
}

// One of the seven games of the talk page that there are enough characters for, at random by their weights
int InteractionCharacter::ChooseGame() {
    int total = 0;
    for (int i = 0; i < 7; i++) {
        if (gStr_S_ov075[i].mUnknown4[0] <= mCharacterCount) {
            total += gStr_S_ov075[i].mUnknown4[1];
        }
    }
    int choice = Rand(total);
    int i = 0;
    int sum = 0;
    for (;;) {
        if (gStr_S_ov075[i].mUnknown4[0] <= mCharacterCount) {
            sum += gStr_S_ov075[i].mUnknown4[1];
        }
        if (choice < sum) {
            break;
        }
        i++;
    }
    return i;
}

// The game keeps a bit for each activity that was proposed (gGameData+0x110)
void MarkActivityProposed(int activity) {
    gGameData.mActivitiesProposed |= 1 << activity;
}

// --- The character's head ---------------------------------------------------------------------------------------

u16 InteractionCharacter::GetHeadYawTo(VecFx32 *target) {
    return mAngle - FX_Atan2Idx(target->z - mPos.z, target->x - mPos.x);
}

u16 InteractionCharacter::GetAngleTo(VecFx32 *target) {
    return FX_Atan2Idx(target->z - mPos.z, target->x - mPos.x);
}

// --- The balloon ------------------------------------------------------------------------------------------------

void InteractionBalloon::Init(int resourceId, int unk, CharacterBase *face, InteractionCharacter *character) {
    mModel.Load(resourceId, unk);
    PlayAnimation(RESOURCE_BCA0, "appear");
    PlayAnimation(RESOURCE_BTP0, "appear");
    mState = STATE_HIDDEN;
    mContent = CONTENT_NONE;
    mUnknown08 = FALSE;
    mCloseQueued = FALSE;
    mCharacter = character;
    mFace = face;
    SetState(STATE_HIDDEN);
}

void InteractionBalloon::Update() {
    switch (mState) {
    case STATE_HIDDEN:
        break;
    case STATE_SHOWN:
        if (mCloseQueued) {
            SetState(STATE_DISAPPEAR);
        }
        break;
    case STATE_APPEAR:
        if (FindAnimation(RESOURCE_BTP0, "appear")->mFinished) {
            SetState(STATE_SHOWN);
        }
        break;
    case STATE_DISAPPEAR:
        mCloseQueued = FALSE;
        if (FindAnimation(RESOURCE_BTP0, "disappear")->mFinished) {
            SetState(STATE_HIDDEN);
        }
        break;
    }
    UpdatePosition();
}

// The length of (x, z), by the hardware square root
static inline fx32 SqrtXZ(fx32 x, fx32 z) {
    fx64 t = (fx64)x * x + (fx64)z * z;
    CP_SetSqrt64((u64)(t << 2));
    return ((s32)CP_GetSqrtResult32() + 1) >> 1;
}

static const VecFx32 sBalloonUp = {0, FX32_ONE, 0};

static inline VecFx32 GetPos(Character *character) {
    return character->mPos;
}

// Over the character's head, beside it as seen from the camera (on the other side when it dreams, lying down),
// turned to the camera; the face in it looks at the camera
void InteractionBalloon::UpdatePosition() {
    if (mState == STATE_HIDDEN) {
        return;
    }
    VecFx32 offset;
    VecFx32 side;
    VecFx32 up = sBalloonUp;
    VecFx32 toCamera;
    VecFx32 head;
    Camera *camera = &gCamera;
    if (mContent == CONTENT_DREAM) {
        head = mCharacter->GetJointPosition(CharacterModel::JOINT_NECK);
        VEC_Subtract(&head, &camera->mEye, &toCamera);
        VEC_CrossProduct(&up, &toCamera, &side);
        VEC_Normalize(&side, &offset);
        ScaleVec(-0xCCC, &offset, &offset);
        offset.y += 0x1666;
        VEC_Add(&offset, &head, &mModel.mPosition);
        mModel.mRotY = FX_Atan2Idx(-toCamera.z, toCamera.x) + 0x4000;
    } else {
        head = GetPos(mCharacter);
        head.y = mCharacter->GetJointPosition(CharacterModel::JOINT_NECK).y;
        VEC_Subtract(&head, &camera->mEye, &toCamera);
        VEC_CrossProduct(&up, &toCamera, &side);
        VEC_Normalize(&side, &offset);
        ScaleVec(0x1666, &offset, &offset);
        offset.y += 0x14CC;
        VEC_Add(&offset, &head, &mModel.mPosition);
        mModel.mRotY = FX_Atan2Idx(-toCamera.z, toCamera.x) - 0x4000;
    }
    VecFx32 eye = camera->mEye;
    fx32 y = mModel.mPosition.y;
    u16 pitch = FX_Atan2Idx(eye.y - y, SqrtXZ(eye.x - mFace->mFaceOffset.x, eye.z - mFace->mFaceOffset.z));
    u16 eyeYaw = FX_Atan2Idx(eye.z - mFace->mFaceOffset.z, eye.x - mFace->mFaceOffset.x);
    const u16 yaw = -eyeYaw;
    mFace->mHeadPitchNow = -pitch;
    mFace->mHeadYawNow = yaw + 0x4000;
    MtxFx43 *matrix = &mFace->mHeadMatrix;
    matrix->_30 = mModel.mPosition.x;
    matrix->_31 = mModel.mPosition.y - 0x666;
    matrix->_32 = mModel.mPosition.z;
}

void InteractionBalloon::SetState(int state) {
    switch (state) {
    case STATE_HIDDEN:
        mState = STATE_HIDDEN;
        mModel.mVisible = FALSE;
        break;
    case STATE_SHOWN:
        mState = STATE_SHOWN;
        mModel.mVisible = TRUE;
        switch (mContent) {
        case CONTENT_NONE:
            break;
        case CONTENT_TROUBLE:
            PlayAnimation(RESOURCE_BCA0, "wait_etc");
            PlayAnimation(RESOURCE_BTP0, "wait_etc");
            FindAnimation(RESOURCE_BTP0, "wait_etc")->mPlayOnce = FALSE;
            break;
        case CONTENT_FACE:
            PlayAnimation(RESOURCE_BCA0, "wait_plain");
            PlayAnimation(RESOURCE_BTP0, "wait_plain");
            FindAnimation(RESOURCE_BTP0, "wait_plain")->mPlayOnce = FALSE;
            mFace->mFaceVisible = TRUE;
            break;
        case CONTENT_DOTS:
            PlayAnimation(RESOURCE_BCA0, "wait_dot");
            PlayAnimation(RESOURCE_BTP0, "wait_dot");
            FindAnimation(RESOURCE_BTP0, "wait_dot")->mPlayOnce = FALSE;
            break;
        case CONTENT_DREAM:
            PlayAnimation(RESOURCE_BCA0, "wait_dream");
            PlayAnimation(RESOURCE_BTP0, "wait_dream");
            FindAnimation(RESOURCE_BTP0, "wait_dream")->mPlayOnce = FALSE;
            break;
        }
        break;
    case STATE_APPEAR:
        if (mContent == CONTENT_NONE) {
            return;
        }
        if (mUnknown08) {
            return;
        }
        mState = STATE_APPEAR;
        mModel.mVisible = TRUE;
        PlayAnimation(RESOURCE_BCA0, "appear");
        PlayAnimation(RESOURCE_BTP0, "appear");
        FindAnimation(RESOURCE_BTP0, "appear")->mPlayOnce = TRUE;
        mModel.mScale.x = FX32_ONE;
        mModel.mScale.y = FX32_ONE;
        mModel.mScale.z = FX32_ONE;
        break;
    case STATE_DISAPPEAR:
        if (mState == STATE_SHOWN) {
            mState = STATE_DISAPPEAR;
            mModel.mVisible = TRUE;
            PlayAnimation(RESOURCE_BCA0, "disappear");
            PlayAnimation(RESOURCE_BTP0, "disappear");
            FindAnimation(RESOURCE_BTP0, "disappear")->mPlayOnce = TRUE;
            mFace->mFaceVisible = FALSE;
            mCloseQueued = FALSE;
        } else if (mState != STATE_HIDDEN) {
            mCloseQueued = TRUE;
        }
        break;
    }
}

// What the balloon shows, by what the character is doing and its trouble
void InteractionBalloon::ChooseContent() {
    BOOL asleep = mCharacter->mLongActState == 18;
    BOOL act15 = mCharacter->mLongActState == 15;
    BOOL inTrouble = mCharacter->IsInTrouble();
    BOOL hasNews = mCharacter->HasSomethingToTell();
    BOOL dreaming = mCharacter->IsDreaming();
    BOOL thinksOfSomeone = FALSE;
    if (inTrouble && mCharacter->mTroubleCategory == 4) {
        thinksOfSomeone = TRUE;
    }
    mContent = CONTENT_NONE;
    if (asleep || act15) {
        if (dreaming) {
            mContent = CONTENT_DREAM;
        }
        return;
    }
    if (thinksOfSomeone) {
        mContent = CONTENT_FACE;
        u16 target = mCharacter->mTroubleTarget;
        GameData_ReadCharacter(&gGameData, target, mFace);
        mFace->mIndex = target;
        mFace->MakeFace();
        return;
    }
    if (inTrouble) {
        mContent = CONTENT_TROUBLE;
        return;
    }
    if (hasNews) {
        mContent = CONTENT_DOTS;
    }
}

// Whether the line through the touched point passes within 0.5 of the balloon, while it is out
BOOL InteractionBalloon::IsTouched() {
    VecFx32 offset;
    VecFx32 pos = mModel.mPosition;
    VecFx32 dir = gTouchLineDirection;
    VEC_Subtract(&gCamera.mEye, &pos, &offset);
    return LineMeetsSphere(&offset, &dir, FX32_HALF) && mState != STATE_HIDDEN;
}

// --- The cover --------------------------------------------------------------------------------------------------

void InteractionCover::Init(int kind) {
    mKind = kind;
    switch (kind) {
    case KIND_BED:
        mModel.Load(4, 0);
        mModel.mVisible = FALSE;
        break;
    case KIND_CURTAIN:
        mModel.Load(4, 0);
        PlayAnimation(RESOURCE_BCA0, "appear00");
        PlayAnimation(RESOURCE_BTA0, "appear00");
        mModel.mVisible = FALSE;
        mDisappearing = FALSE;
        break;
    }
}

// Swaps the model: the bed or the curtain, with their archives. The curtain's path has no directory here, unlike
// the one StartLoading mounts ("Mdl/Misc/Tch/mii_tch_curtain_3D_LZ.bin"): so the ROM has it.
void InteractionCover::SetKind(int kind) {
    if (mKind == kind) {
        return;
    }
    mKind = kind;
    switch (kind) {
    case KIND_BED:
        ModelResources_ReleaseModel(gModelResources, 4);
        ArchiveManager_Unmount(&gArchiveManager, "3HT");
        ArchiveManager_MountCompressed(&gArchiveManager, "3HT", "Mdl/Goods/gd10_3D_LZ.bin", 1);
        ModelResources_SetModel(gModelResources, 4, "3HT:/goods.imd");
        mModel.Load(4, 0);
        mModel.mVisible = FALSE;
        break;
    case KIND_CURTAIN:
        ModelResources_ReleaseModel(gModelResources, 4);
        ArchiveManager_Unmount(&gArchiveManager, "3HT");
        ArchiveManager_MountCompressed(&gArchiveManager, "3HT", "mii_tch_curtain_3D_LZ.bin", 1);
        ModelResources_SetModel(gModelResources, 4, "3HT:/curtain.imd");
        ModelResources_SetModel(gModelResources, 4, "3HT:/appear00.ica");
        ModelResources_SetModel(gModelResources, 4, "3HT:/appear00.ita");
        mModel.Load(4, 0);
        PlayAnimation(RESOURCE_BCA0, "appear00");
        PlayAnimation(RESOURCE_BTA0, "appear00");
        mModel.mVisible = FALSE;
        mDisappearing = FALSE;
        break;
    }
}

void InteractionCover::SetPosition(VecFx32 pos, u16 angle) {
    switch (mKind) {
    case KIND_BED:
        mModel.SetPosition(pos);
        mModel.mRotY = angle;
        break;
    case KIND_CURTAIN:
        mModel.SetPosition(pos);
        mModel.mRotY = angle;
        break;
    }
}

void InteractionCover::SetDiffuse(GXRgb color) {
    NNS_G3dMdlSetMdlDiff(mModel.mResMdl, 0, color);
}

// The curtain comes down around the character
void InteractionCover::Appear() {
    if (mKind != KIND_CURTAIN) {
        return;
    }
    PlayAnimation(RESOURCE_BCA0, "appear00");
    PlayAnimation(RESOURCE_BTA0, "appear00");
    AnimModel_SetSpeed(&mModel, FX32_ONE);
    FindAnimation(RESOURCE_BCA0, "appear00")->mPlayOnce = TRUE;
    FindAnimation(RESOURCE_BTA0, "appear00")->mPlayOnce = TRUE;
    mModel.RestartAnims();
    mModel.mVisible = TRUE;
    mDisappearing = FALSE;
}

void InteractionCover::PlayWait() {
    if (mKind != KIND_CURTAIN) {
        return;
    }
    PlayAnimation(RESOURCE_BCA0, "wait00");
    AnimModel_SetSpeed(&mModel, FX32_ONE);
    FindAnimation(RESOURCE_BCA0, "wait00")->mPlayOnce = FALSE;
}

// The curtain goes: "appear00" from its end, backwards
void InteractionCover::Disappear() {
    if (mKind != KIND_CURTAIN) {
        return;
    }
    PlayAnimation(RESOURCE_BCA0, "appear00");
    PlayAnimation(RESOURCE_BTA0, "appear00");
    func_0202a5a4(&mModel, ((NNSG3dResAnmCommon *)FindAnimation(RESOURCE_BTA0, "appear00")->mAnmObj->resAnm)->numFrame * FX32_ONE);
    AnimModel_SetSpeed(&mModel, -FX32_ONE);
    FindAnimation(RESOURCE_BCA0, "appear00")->mPlayOnce = TRUE;
    FindAnimation(RESOURCE_BTA0, "appear00")->mPlayOnce = TRUE;
    mModel.RestartAnims();
    mModel.mVisible = TRUE;
    mDisappearing = TRUE;
}

BOOL InteractionCover::HasAppeared() {
    if (mKind != KIND_CURTAIN) {
        return FALSE;
    }
    BOOL done = FALSE;
    if (FindAnimation(RESOURCE_BTA0, "appear00")->mFinished && !mDisappearing) {
        done = TRUE;
    }
    return done;
}

BOOL InteractionCover::HasDisappeared() {
    if (mKind != KIND_CURTAIN) {
        return FALSE;
    }
    BOOL done = FALSE;
    if (FindAnimation(RESOURCE_BTA0, "appear00")->mFinished && mDisappearing) {
        done = TRUE;
    }
    return done;
}

// --- The stylus -------------------------------------------------------------------------------------------------

static inline ScreenPoint ZeroPoint() {
    ScreenPoint point = {0, 0};
    return point;
}

void InteractionTouch::Init() {
    mPressed = FALSE;
    mHeld = FALSE;
    mReleased = FALSE;
    mSmooth = FALSE;
    Reset();
    mUnknownB4 = 0;
    mTaps = 0;
    mTapFrames = 0;
}

// Where the stylus is, or was last while mUnknown4C is set
static inline const ScreenPoint &GetTouchPoint() {
    return gTouchInput.mReleased ? gTouchInput.mLastPoint : gTouchInput.mPoint;
}

static inline ScreenPoint SubtractPoints(ScreenPoint a, ScreenPoint b) {
    ScreenPoint difference;
    difference.x = a.x - b.x;
    difference.y = a.y - b.y;
    return difference;
}

static inline int Abs(int value) {
    return value < 0 ? -value : value;
}

// Every frame. When the stylus goes down: a new press, where, and the tap count. While it is down: which way the
// point moved (the point then follows the stylus by that one pixel), how far it moved this frame (added to the
// distance when more than a pixel, and kept among the last five moves), and, while mSmooth is set, the point as
// the mean of the last eight. When it goes up: where, and the mean of the last moves as its velocity.
//
// NOT MATCHING (the code is the original's but for two stack slots): the original has GetVelocity's result at sp+56
// and the zero point the sum starts from at sp+48; here they are the other way round. Tried: an inline returning
// the zero point (the temporary goes below every other one), a named zero local in the block (above the sum).
void InteractionTouch::Update() {
    mPressed = FALSE;
    mHeld = FALSE;
    mReleased = FALSE;
    mTapFrames++;
    if (mTapFrames > 30) {
        mTaps = 0;
    }
    if (gTouchInput.mTouched) {
        Reset();
        mPressed = TRUE;
        const ScreenPoint &point = GetTouchPoint();
        mPressPoint.x = point.x;
        mPressPoint.y = point.y;
        CountTap();
        return;
    }
    if (gTouchInput.mTp.touch) {
        mHeld = TRUE;
        ScreenPoint point;
        const ScreenPoint &touch = GetTouchPoint();
        point.x = touch.x;
        point.y = touch.y;
        if (point.x < mPoint.x) {
            mDirection.x = 1;
        } else if (point.x == mPoint.x) {
            mDirection.x = 0;
        } else if (point.x > mPoint.x) {
            mDirection.x = -1;
        }
        if (point.y < mPoint.y) {
            mDirection.y = 1;
        } else if (point.y == mPoint.y) {
            mDirection.y = 0;
        } else if (point.y > mPoint.y) {
            mDirection.y = -1;
        }
        mPoint = AddPoints(point, mDirection);
        ScreenPoint move = SubtractPoints(gTouchInput.mPoint, gTouchInput.mLastPoint);
        if (Abs(move.x) > 1) {
            mDistance += Abs(move.x);
        }
        if (Abs(move.y) > 1) {
            mDistance += Abs(move.y);
        }
        mHeldFrames++;
        mMoves[mMoveIndex++] = move;
        if (mMoveIndex % 5 == 0) {
            mMoveIndex = 0;
        }
        if (!mSmooth) {
            return;
        }
        mPoints[mPointIndex].x = mPoint.x << FX32_SHIFT;
        mPoints[mPointIndex].y = mPoint.y << FX32_SHIFT;
        mPointIndex++;
        if (mPointIndex >= 8) {
            mPointIndex = 0;
        }
        mPointCount++;
        if (mPointCount > 8) {
            mPointCount = 8;
        }
        ScreenPoint sum = ScreenPoint();
        for (int i = 0; i < mPointCount; i++) {
            sum.x += mPoints[i].x;
            sum.y += mPoints[i].y;
        }
        if (mPointCount == 8) {
            mPoint.x = sum.x >> (FX32_SHIFT + 3);
            mPoint.y = sum.y >> (FX32_SHIFT + 3);
            return;
        }
        mPoint.x = (sum.x / mPointCount) >> FX32_SHIFT;
        mPoint.y = (sum.y / mPointCount) >> FX32_SHIFT;
        return;
    }
    if (!gTouchInput.mReleased && gPadInput.mActive) {
        return;
    }
    mReleased = TRUE;
    const ScreenPoint &point = GetTouchPoint();
    mReleasePoint.x = point.x;
    mReleasePoint.y = point.y;
    mVelocity = GetVelocity();
}

static inline void ClearScreenPoint(ScreenPoint &point) {
    ScreenPoint zero = {0, 0};
    point = zero;
}

void InteractionTouch::Reset() {
    ClearScreenPoint(mPressPoint);
    ClearScreenPoint(mPoint);
    ClearScreenPoint(mReleasePoint);
    ClearScreenPoint(mDirection);
    mDistance = 0;
    mHeldFrames = 0;
    ClearScreenPoint(mVelocity);
    mMoveIndex = 0;
    for (int i = 0; i < 5; i++) {
        ClearScreenPoint(mMoves[i]);
    }
    if (!mSmooth) {
        return;
    }
    mPointCount = 0;
    mPointIndex = 0;
    for (int i = 0; i < 8; i++) {
        mPoints[i].x = 0;
        mPoints[i].y = 0;
    }
}

// The mean of the last five moves
ScreenPoint InteractionTouch::GetVelocity() {
    ScreenPoint sum = ZeroPoint();
    for (int i = 0; i < 5; i++) {
        sum.x += mMoves[i].x;
        sum.y += mMoves[i].y;
    }
    sum.x /= 5;
    sum.y /= 5;
    return sum;
}

// A tap counts when it comes 3 to 30 frames after the one before
void InteractionTouch::CountTap() {
    if (mTaps == 0) {
        mTaps++;
        mTapFrames = 0;
        return;
    }
    if (mTapFrames >= 3 && mTapFrames <= 30) {
        mTaps++;
    }
}

// --- The camera -------------------------------------------------------------------------------------------------

static const VecFx32 sCameraStartPosition = {0, 0x41D0, 0xC000};

static const VecFx32 sCameraStartTarget = {0, 0x1999, 0};

static const VecFx32 sCameraTarget = {0, 0x1999, 0};

static inline void CopyVec(VecFx32 *dst, const VecFx32 *src) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static inline void SetVec(VecFx32 *dst, VecFx32 src) {
    dst->x = src.x;
    dst->y = src.y;
    dst->z = src.z;
}

static inline void SetCameraPosition(Camera *camera, VecFx32 position) {
    camera->mPosition.x = position.x;
    camera->mPosition.y = position.y;
    camera->mPosition.z = position.z;
}

static inline void SetCameraTarget(Camera *camera, VecFx32 target) {
    camera->mTarget.x = target.x;
    camera->mTarget.y = target.y;
    camera->mTarget.z = target.z;
}

// The shift is unsigned, as overlay 96's
static inline VecFx32 ShiftVec(const VecFx32 &v, u32 shift) {
    VecFx32 result;
    result.x = v.x >> shift;
    result.y = v.y >> shift;
    result.z = v.z >> shift;
    return result;
}

// (x, z) made one long, as VEC_Normalize does it (overlay 96's NormalizeXZ)
static inline FloorPos NormalizeXZ(fx32 x, fx32 z) {
    FloorPos result;
    fx64 t = (fx64)x * x + (fx64)z * z;
    CP_SetSqrt64((u64)(t << 2));
    CP_SetDiv64_64(1LL << (FX32_SHIFT + FX32_SHIFT + FX64C_SHIFT), (u64)t);
    s32 sqrt = (s32)CP_GetSqrtResult32();
    t = CP_GetDivResult64();
    t = t * sqrt;
    result.x = (fx32)((t * x + (1LL << (32 + FX32_SHIFT))) >> (32 + FX32_SHIFT + 1));
    result.z = (fx32)((t * z + (1LL << (32 + FX32_SHIFT))) >> (32 + FX32_SHIFT + 1));
    return result;
}

static inline fx32 ClampFx(fx32 value, fx32 min, fx32 max) {
    if (value > max) {
        value = max;
    } else if (value < min) {
        value = min;
    }
    return value;
}

void InteractionCamera::Init(InteractionCharacter *character) {
    mCamera = &gCamera;
    Camera_Reset(mCamera);
    SetCameraPosition(mCamera, sCameraStartPosition);
    SetCameraTarget(mCamera, sCameraStartTarget);
    mCamera->mAngleX = 0;
    mCamera->mAngleY = 0;
    mCamera->mAngleZ = 0;
    Camera_UpdateEye(mCamera);
    mCharacter = character;
    CopyVec(&mPosition, &mCamera->mPosition);
    CopyVec(&mTarget, &mCamera->mTarget);
    mState = 1;
}

// Coming back from another scene: the camera as that scene left it, put 14 in front of the target
void InteractionCamera::Reset(BOOL restore) {
    if (!restore) {
        return;
    }
    SetVec(&mPosition, gSceneMemory.mCameraPosition);
    SetVec(&mTarget, gSceneMemory.mCameraTarget);
    VEC_Subtract(&mPosition, &mTarget, &mPosition);
    VecFx32 target = sCameraTarget;
    mTarget.x = target.x;
    mTarget.y = target.y;
    mTarget.z = target.z;
    PlaceAround(&mPosition, &mTarget, &mPosition);
    CopyVec(&mCamera->mPosition, &mPosition);
    CopyVec(&mCamera->mTarget, &mTarget);
    Camera_UpdateEye(mCamera);
}

// Follows the character within the room, keeping the distance and the height
void InteractionCamera::Update() {
    switch (mState) {
    case 0:
        return;
    case 1:
        break;
    default:
        return;
    }
    VecFx32 middle;
    VecFx32 position;
    VecFx32 pos = mCharacter->mPos;
    middle = pos;
    middle.x = ClampFx(middle.x, -0x3000, 0x3000);
    middle.z = ClampFx(middle.z, -0x3000, 0x3000);
    middle.y = mTarget.y;
    mTarget = Approach(&middle, &mTarget, 5);
    PlaceAround(&mPosition, &middle, &position);
    mPosition = Approach(&position, &mPosition, 5);
    CopyVec(&mCamera->mTarget, &mTarget);
    CopyVec(&mCamera->mPosition, &mPosition);
}

void InteractionCamera::SetState(int state) {
    mState = state;
}

// result: 14 from the target, in the direction of position from it, at the height 0x41D0
void InteractionCamera::PlaceAround(VecFx32 *position, VecFx32 *target, VecFx32 *result) {
    FloorPos direction = NormalizeXZ(position->x - target->x, position->z - target->z);
    result->x = target->x + direction.x * 14;
    result->z = target->z + direction.z * 14;
    result->y = 0x41D0;
}

// The camera in front of the character, looking at it
void InteractionCamera::ViewFromFront() {
    VecFx32 pos = mCharacter->mPos;
    mTarget.x = pos.x;
    mTarget.y = pos.y;
    mTarget.z = pos.z;
    mTarget.x = ClampFx(mTarget.x, -0x3000, 0x3000);
    mTarget.z = ClampFx(mTarget.z, -0x3000, 0x3000);
    mTarget.y = 0x1999;
    u16 angle = mCharacter->mAngle;
    mPosition.x = FX_Mul(FX_CosIdx(angle), FX32_CONST(200));
    mPosition.z = FX_Mul(FX_SinIdx(angle), FX32_CONST(200));
    PlaceAround(&mPosition, &mTarget, &mPosition);
    CopyVec(&mCamera->mTarget, &mTarget);
    CopyVec(&mCamera->mPosition, &mPosition);
    Camera_UpdateEye(mCamera);
}

void InteractionCamera::SetPosition(VecFx32 position) {
    mPosition.x = position.x;
    mPosition.y = position.y;
    mPosition.z = position.z;
    CopyVec(&mCamera->mPosition, &mPosition);
}

void InteractionCamera::SetTarget(VecFx32 target) {
    mTarget.x = target.x;
    mTarget.y = target.y;
    mTarget.z = target.z;
    CopyVec(&mCamera->mTarget, &mTarget);
}

// A step from current towards goal: 1 / 2^shift of the way
VecFx32 InteractionCamera::Approach(VecFx32 *goal, VecFx32 *current, int shift) {
    VecFx32 offset;
    VEC_Subtract(goal, current, &offset);
    offset = ShiftVec(offset, shift);
    VEC_Add(&offset, current, &offset);
    return offset;
}

static inline FloorPos ToFloorPos(VecFx32 v) {
    FloorPos pos;
    pos.x = v.x;
    pos.z = v.z;
    return pos;
}

// By value: each use makes the original's copy of the eye
static inline VecFx32 GetEye(Camera *camera) {
    return camera->mEye;
}

// Where the camera's eye is, on the floor
FloorPos InteractionCamera::GetEyeFloorPos() {
    FloorPos pos;
    pos.x = GetEye(mCamera).x;
    pos.z = GetEye(mCamera).z;
    return pos;
}

// --- The lights -------------------------------------------------------------------------------------------------

static const VecFx32 sLightDirections[2] = {{0x640, -0x258, -0xFA0}, {0, -0xFA0, 0x5DC}};

void InteractionLights::Init(Camera *camera, Room *room) {
    VecFx32 view;
    mState = 0;
    mCamera = camera;
    mRoom = room;
    VEC_Subtract(&mCamera->mPosition, &mCamera->mTarget, &view);
    u16 angle = FX_Atan2Idx(view.x, view.z);
    for (int i = 0; i < 2; i++) {
        mLights[i] = &gLights[i];
        Light_Reset(&gLights[i]);
        mLights[i]->mColor = gInteriorTable[mRoom->mId].mLightColor;
        Light_SetDirection(mLights[i], 6000, angle, 0, sLightDirections[i]);
    }
}

void InteractionLights::Update() {
    VecFx32 view;
    switch (mState) {
    case 0: {
        VEC_Subtract(&mCamera->mEye, &mCamera->mTarget, &view);
        u16 angle = FX_Atan2Idx(view.x, view.z);
        for (int i = 0; i < 2; i++) {
            Light_SetDirection(mLights[i], 6000, angle, 0, sLightDirections[i]);
        }
        break;
    }
    case 1:
        SetColor(mRoom->GetLightColor());
        mState = 0;
        break;
    }
}

void InteractionLights::SetState(int state) {
    mState = state;
}

void InteractionLights::SetColor(u16 color) {
    for (int i = 0; i < 2; i++) {
        mLights[i]->mColor = color;
    }
}

// --- Falling and bouncing ---------------------------------------------------------------------------------------

void InteractionPhysics::Init() {
    mCharacter = NULL;
    for (int i = 0; i < 10; i++) {
        mItems[i] = NULL;
    }
    mItemCount = 0;
}

void InteractionPhysics::AddItem(InteractionItemModel *item) {
    mItems[mItemCount++] = item;
}

void InteractionPhysics::Update() {
    UpdateCharacter();
    UpdateItems();
}

void InteractionMotion::Reset() {
    VecFx32 zero = {0, 0, 0};
    mVelocity = zero;
    mAtRest = FALSE;
    mHeld = FALSE;
    mOffered = FALSE;
}

// At rest: on the floor and not moving
void InteractionMotion::UpdateAtRest(VecFx32 *pos, VecFx32 *velocity) {
    BOOL atRest = TRUE;
    if (pos->y != 0 || velocity->x != 0 || velocity->y != 0 || velocity->z != 0) {
        atRest = FALSE;
    }
    mAtRest = atRest;
}

// The character's fall: nothing while it is held or at rest. It comes to rest when it reaches the floor going down;
// off the room's walls (14 units from the middle, in x and in z) it bounces back with a quarter of its speed, and
// it gains 100 downwards a frame.
void InteractionPhysics::UpdateCharacter() {
    if (mCharacter->mMotion.mHeld) {
        return;
    }
    VecFx32 pos = mCharacter->mPos;
    VecFx32 velocity = mCharacter->mMotion.mVelocity;
    mCharacter->mMotion.UpdateAtRest(&pos, &velocity);
    if (mCharacter->mMotion.mAtRest) {
        return;
    }
    VEC_Add(&pos, &velocity, &pos);
    if (pos.y <= 0 && velocity.y <= 0) {
        mCharacter->mMotion.mAtRest = TRUE;
        VecFx32 zero = {0, 0, 0};
        velocity = zero;
        pos.y = 0;
    } else {
        if (pos.x >= 0x3800 && velocity.x > 0) {
            ScaleVec(0x400, &velocity, &velocity);
            velocity.x = -velocity.x;
            pos.x = 0x3800;
        }
        if (pos.x <= -0x3800 && velocity.x < 0) {
            ScaleVec(0x400, &velocity, &velocity);
            velocity.x = -velocity.x;
            pos.x = -0x3800;
        }
        if (pos.z >= 0x3800 && velocity.z > 0) {
            ScaleVec(0x400, &velocity, &velocity);
            velocity.z = -velocity.z;
            pos.z = 0x3800;
        }
        if (pos.z <= -0x3800 && velocity.z < 0) {
            ScaleVec(0x400, &velocity, &velocity);
            velocity.z = -velocity.z;
            pos.z = -0x3800;
        }
        velocity.y -= 100;
    }
    mCharacter->SetPos(pos);
    mCharacter->mMotion.SetVelocity(velocity);
}

static inline fx32 LengthSq(const VecFx32 *v) {
    return FX_Mul(v->x, v->x) + FX_Mul(v->y, v->y) + FX_Mul(v->z, v->z);
}

// NOT MATCHING (the code is the original's but for three stack slots): the original has the push at sp+48, the
// zero vector it is copied from at sp+24 and the one the velocity is cleared with at sp+36; here they are at
// 36, 48 and 24. Tried: the push initialised directly (no copy), declared before its zero, an inline returning the
// zero vector (one temporary more), the push and a VEC_Set vector at the loop's scope.
// The item models' fall, as the character's, for each that is shown and not held. The walls are 16 units from the
// middle; an item beyond them is pushed back by the square of how far it is out. On the floor it bounces (with a
// quarter of its speed inside the walls, 0.4 outside) and makes a sound, and rests once it is slow.
void InteractionPhysics::UpdateItems() {
    for (int i = 0; i < mItemCount; i++) {
        if (!mItems[i]->mVisible) {
            continue;
        }
        if (mItems[i]->mMotion.mHeld) {
            continue;
        }
        VecFx32 pos = mItems[i]->mPosition;
        VecFx32 velocity = mItems[i]->mMotion.mVelocity;
        mItems[i]->mMotion.UpdateAtRest(&pos, &velocity);
        if (mItems[i]->mMotion.mAtRest) {
            continue;
        }
        VEC_Add(&pos, &velocity, &pos);
        if (pos.x < -0x4000 || pos.x > 0x4000 || pos.z < -0x4000 || pos.z > 0x4000) {
            VecFx32 zero = {0, 0, 0};
            VecFx32 push = zero;
            if (pos.x < -0x4000) {
                push.x = -(pos.x + 0x4000);
            } else if (pos.x > 0x4000) {
                push.x = -(pos.x - 0x4000);
            }
            if (pos.z < -0x4000) {
                push.z = -(pos.z + 0x4000);
            } else if (pos.z > 0x4000) {
                push.z = -(pos.z - 0x4000);
            }
            push.x >>= 9;
            push.z >>= 9;
            push.x = (push.x < 0 ? -1 : 1) * (push.x * push.x);
            push.z = (push.z < 0 ? -1 : 1) * (push.z * push.z);
            VEC_Add(&pos, &push, &pos);
        }
        if (pos.y <= 0 && velocity.y <= 0) {
            if (pos.x < -0x4000 || pos.x > 0x4000 || pos.z < -0x4000 || pos.z > 0x4000) {
                ScaleVec(0x666, &velocity, &velocity);
            } else {
                ScaleVec(0x400, &velocity, &velocity);
            }
            velocity.y = -velocity.y;
            if (LengthSq(&velocity) < 24) {
                VecFx32 zero = {0, 0, 0};
                velocity = zero;
                mItems[i]->mMotion.mAtRest = TRUE;
            }
            pos.y = 0;
            gSoundManager.StartSeqArc(1, 10, 5);
        } else {
            if (pos.x >= 0x4000 && velocity.x > 0) {
                ScaleVec(0x400, &velocity, &velocity);
                pos.x = 0x4000;
                velocity.x = -velocity.x;
            }
            if (pos.x <= -0x4000 && velocity.x < 0) {
                ScaleVec(0x400, &velocity, &velocity);
                pos.x = -0x4000;
                velocity.x = -velocity.x;
            }
            if (pos.z >= 0x4000 && velocity.z > 0) {
                ScaleVec(0x400, &velocity, &velocity);
                pos.z = 0x4000;
                velocity.z = -velocity.z;
            }
            if (pos.z <= -0x4000 && velocity.z < 0) {
                ScaleVec(0x400, &velocity, &velocity);
                pos.z = -0x4000;
                velocity.z = -velocity.z;
            }
            velocity.y -= 100;
        }
        mItems[i]->SetPosition(pos);
        mItems[i]->mMotion.SetVelocity(velocity);
    }
}

// The item models that are (or are not) visible
int InteractionPhysics::GetItems(InteractionItemModel **items, int *count, BOOL visible) {
    *count = 0;
    for (int i = 0; i < mItemCount; i++) {
        if (visible == mItems[i]->mVisible) {
            items[(*count)++] = mItems[i];
        }
    }
    return *count;
}

// One item model no one uses yet, marked used: 1 if there was one
int InteractionPhysics::TakeFreeItem(InteractionItemModel **item) {
    int taken = 0;
    for (int i = 0; i < mItemCount; i++) {
        if (!mItems[i]->mInUse) {
            mItems[i]->mInUse = TRUE;
            taken++;
            *item = mItems[i];
            break;
        }
    }
    return taken;
}

// Frames until a thing at a height with an upward velocity reaches the floor, falling by 100 a frame
int InteractionPhysics::GetFallFrames(fx32 height, fx32 velocity) {
    return FX_Div(-velocity - FX_Sqrt(FX_Mul(velocity, velocity) - FX_Mul(height * 2, -100)), -100) >> FX32_SHIFT;
}

// --- The item models --------------------------------------------------------------------------------------------

void InteractionItemModel::Load(int resourceId) {
    LoadModel(resourceId);
    mMotion.Reset();
    mInUse = 0;
}

// Out of sight: transparent, at its normal size, and far away
void InteractionItemModel::Hide() {
    mVisible = FALSE;
    mMotion.mHeld = FALSE;
    mMotion.mOffered = 0;
    mInUse = 0;
    Model_SetAlpha(this, 31);
    mPosition.x = 0x7FFFFFFF;
    mPosition.y = 0x7FFFFFFF;
    mPosition.z = 0x7FFFFFFF;
    mScale.x = FX32_ONE;
    mScale.y = FX32_ONE;
    mScale.z = FX32_ONE;
}

// Shows another item: lets go of the old one's files, and loads the new one's (as overlay 96's WeddingGiftModel)
void InteractionItemModel::ChangeItem(int item) {
    ModelResources_ReleaseModel(gModelResources, mResourceId);
    ArchiveManager_Unmount(&gArchiveManager, mArchiveName);
    SetItem(mArchiveName, item);
    ArchiveManager_MountCompressed(&gArchiveManager, mArchiveName, mArchivePath, 1);
    ModelResources_SetModel(gModelResources, mResourceId, mModelPath);
    LoadAnimation(mResourceId);
    ResetScale();
}

// Where a character looks at it: half a unit above it
VecFx32 InteractionItemModel::GetLookPoint() {
    VecFx32 point = mPosition;
    point.y += FX32_HALF;
    return point;
}

// --- The character: the item in its hands -----------------------------------------------------------------------

// Puts the held item in the right hand: the hand, or a little way from the elbow towards the hand if the hand is
// nearer than that (PlaceHeldItem with the left hand left out)
void InteractionCharacter::PlaceHeldItemInHand() {
    VecFx32 middle;
    VecFx32 rightHand;
    VecFx32 rightArm;
    VecFx32 rightOffset;
    VecFx32 rightReach;
    VecFx32 rightPoint;

    if (mHeldItem == NULL) {
        return;
    }
    mTrackLimbs = TRUE;
    rightHand = GetJointPosition(JOINT_R_HAND);
    rightArm = GetJointPosition(JOINT_R_ELBOW);

    VEC_Subtract(&rightHand, &rightArm, &rightOffset);
    VEC_Normalize(&rightOffset, &rightReach);
    ScaleVec(0x999, &rightReach, &rightReach);
    if (LengthSq(&rightReach) > LengthSq(&rightOffset)) {
        VEC_Add(&rightArm, &rightReach, &rightPoint);
        rightPoint.y = rightHand.y;
    } else {
        rightPoint = rightHand;
    }
    middle = rightPoint;
    mHeldItem->SetPosition(middle);
    mHeldItem->mMotion.mHeld = TRUE;
}

void InteractionCharacter::PlaceHeldItem() {
    PlaceHeldItem(FX32_ONE);
}

// Puts the held item between the hands, each hand's point found as above. Goods 247 hang lower, by 0xD99 scaled.
void InteractionCharacter::PlaceHeldItem(fx32 scale) {
    VecFx32 middle;
    VecFx32 rightHand;
    VecFx32 leftHand;
    VecFx32 rightArm;
    VecFx32 leftArm;
    VecFx32 rightOffset;
    VecFx32 leftOffset;
    VecFx32 rightReach;
    VecFx32 leftReach;
    VecFx32 rightPoint;
    VecFx32 leftPoint;

    if (mHeldItem == NULL) {
        return;
    }
    mTrackLimbs = TRUE;
    rightHand = GetJointPosition(JOINT_R_HAND);
    rightArm = GetJointPosition(JOINT_R_ELBOW);
    leftHand = GetJointPosition(JOINT_L_HAND);
    leftArm = GetJointPosition(JOINT_L_ELBOW);

    VEC_Subtract(&rightHand, &rightArm, &rightOffset);
    VEC_Normalize(&rightOffset, &rightReach);
    ScaleVec(0x999, &rightReach, &rightReach);
    if (LengthSq(&rightReach) > LengthSq(&rightOffset)) {
        VEC_Add(&rightArm, &rightReach, &rightPoint);
        rightPoint.y = rightHand.y;
    } else {
        rightPoint = rightHand;
    }

    VEC_Subtract(&leftHand, &leftArm, &leftOffset);
    VEC_Normalize(&leftOffset, &leftReach);
    ScaleVec(0x999, &leftReach, &leftReach);
    if (LengthSq(&leftReach) > LengthSq(&leftOffset)) {
        VEC_Add(&leftArm, &leftReach, &leftPoint);
        leftPoint.y = leftHand.y;
    } else {
        leftPoint = leftHand;
    }

    VEC_Add(&rightPoint, &leftPoint, &middle);
    middle.x /= 2;
    middle.y /= 2;
    middle.z /= 2;
    if (mHeldItem->mId == 247) {
        if (scale == FX32_ONE) {
            middle.y += -0xD99;
        } else {
            middle.y -= FX_Mul(scale, 0xD99);
        }
        middle.y = middle.y < 0 ? 0 : middle.y;
    }
    mHeldItem->SetPosition(middle);
    mHeldItem->mMotion.mHeld = TRUE;
}

// The cover between the hands, on the floor, turned as the body
void InteractionCharacter::PlaceCoverAtHands() {
    MtxFx43 matrix;
    MtxFx33 rotation;
    GetJointMatrices(JOINT_R_HAND, &matrix, &rotation);
    fx32 rightX = matrix._30;
    fx32 rightZ = matrix._32;
    GetJointMatrices(JOINT_L_HAND, &matrix, &rotation);
    VecFx32 pos;
    pos.x = (rightX + matrix._30) / 2;
    pos.y = 0;
    pos.z = (rightZ + matrix._32) / 2;
    mCover.SetPosition(pos, mAnim.mRotY);
}

// The mouth open (face 7) from an eighth to half of the body's animation, closed (face 1) otherwise
void InteractionCharacter::UpdateMouthByAnimation() {
    ModelAnimation *anim = AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId);
    fx32 frames = ((NNSG3dResAnmCommon *)anim->mAnmObj->resAnm)->numFrame * FX32_ONE;
    fx32 frame = anim->mAnmObj->frame;
    if (frame >= frames >> 3 && frame <= frames >> 1) {
        SetFace(7);
    } else {
        SetFace(1);
    }
}

// While it eats (mUnknown309C bites, one every length of the body's animation), the held item shrinks at each
// bite's middle frame by a growing share
void InteractionCharacter::ShrinkHeldItemByBite() {
    ModelAnimation *anim = AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId);
    int length = (((NNSG3dResAnmCommon *)anim->mAnmObj->resAnm)->numFrame * FX32_ONE) / (int)anim->mUnknown10 + 1;
    int frame = mFrame;
    if (frame % length != length / 2) {
        return;
    }
    int bites = mUnknown309C;
    fx32 scale = FX_Div(mHeldItem->mScale.x, mHeldItem->mBaseScale);
    scale -= ((frame / length + 1) * FX32_ONE) / ((bites + 1) * bites / 2);
    mHeldItem->SetScale(scale);
}

// At each bite's middle frame, the sound of eating the goods: by the goods' flags (0x2000000 and 0x10)
void InteractionCharacter::PlayEatSound(int item) {
    ModelAnimation *anim = AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId);
    int length = (((NNSG3dResAnmCommon *)anim->mAnmObj->resAnm)->numFrame * FX32_ONE) / (int)anim->mUnknown10 + 1;
    if (mFrame % length != length / 2) {
        return;
    }
    const ItemInfo *info = &gGoodsTable[(u16)item];
    u32 flags = info->mFlags;
    if (flags & 0x2000000) {
        gSoundManager.StartSeqArc(1, 0x21, 1);
    } else if (flags & 0x10) {
        gSoundManager.StartSeqArc(1, 0x21, 2);
    } else {
        gSoundManager.StartSeqArc(1, 0x21, 0);
    }
}

// At each bite's middle frame, the bite's sound (the last bite's another)
void InteractionCharacter::PlayBiteSound() {
    ModelAnimation *anim = AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId);
    int length = (((NNSG3dResAnmCommon *)anim->mAnmObj->resAnm)->numFrame * FX32_ONE) / (int)anim->mUnknown10 + 1;
    int frame = mFrame;
    if (frame % length != length / 2) {
        return;
    }
    if (frame + length > mWait) {
        gSoundManager.StartSeqArc(1, 0x21, 4);
    } else {
        gSoundManager.StartSeqArc(1, 0x21, 3);
    }
}

enum FavoriteGiftCueKind {
    FAVORITE_GIFT_PLAY_ANIMATION,
    FAVORITE_GIFT_START_SLIDE,
    FAVORITE_GIFT_STOP_SLIDE,
    FAVORITE_GIFT_START_SPIN,
    FAVORITE_GIFT_SET_FACE,
    FAVORITE_GIFT_RESET_HEAD,
    FAVORITE_GIFT_STOP_HEAD,
    FAVORITE_GIFT_TURN_HEAD_TO_CAMERA,
    FAVORITE_GIFT_SNAP_HEAD_TO_CAMERA,
    FAVORITE_GIFT_DRAW_CHARACTER,
    FAVORITE_GIFT_SET_CAMERA,
    FAVORITE_GIFT_SET_CAMERA_AT_NECK,
    FAVORITE_GIFT_START_CAMERA_MOVE,
    FAVORITE_GIFT_STOP_CAMERA_MOVE,
    FAVORITE_GIFT_FINISH,
};

struct FavoriteGiftCue {
    int mFrame;
    FavoriteGiftCueKind mKind;
    int mArgs[6];
};

static const FavoriteGiftCue sFavoriteGiftReactionCues[] = {
    {0, FAVORITE_GIFT_PLAY_ANIMATION, {1, 1, 2, 24, -1, 100}},
    {0, FAVORITE_GIFT_SET_FACE, {7, 0, 0, 0, 0, 0}},
    {0, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {12, 70, -800, 12, 70, 0}},
    {50, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {13, 70, -500, 13, 70, 0}},
    {95, FAVORITE_GIFT_SET_FACE, {5, 0, 0, 0, 0, 0}},
    {95, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {16, 65, -200, 16, 65, 0}},
    {149, FAVORITE_GIFT_SET_FACE, {1, 0, 0, 0, 0, 0}},
    {149, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {0, -10, -850, 0, 50, 0}},
    {149, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 1, 45, 200}},
    {172, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 1, 45, 200}},
    {195, FAVORITE_GIFT_SET_CAMERA, {-500, 500, -1000, 0, 150, 0}},
    {195, FAVORITE_GIFT_START_CAMERA_MOVE, {5, 0, 0, 0, 0, 0}},
    {195, FAVORITE_GIFT_PLAY_ANIMATION, {2, 1, 0, 1, 77, 150}},
    {255, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 1, 45, 200}},
    {283, FAVORITE_GIFT_PLAY_ANIMATION, {4, 1, 0, 9, 50, 150}},
    {300, FAVORITE_GIFT_SET_CAMERA, {200, 170, -850, 0, 170, 0}},
    {300, FAVORITE_GIFT_START_CAMERA_MOVE, {-5, 2, 0, 0, 0, 0}},
    {300, FAVORITE_GIFT_PLAY_ANIMATION, {2, 1, 1, 77, 1, 150}},
    {355, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 1, 45, 200}},
    {379, FAVORITE_GIFT_PLAY_ANIMATION, {4, 1, 0, 7, -1, 150}},
    {380, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {200, 400, -1200, 0, 50, 0}},
    {380, FAVORITE_GIFT_START_CAMERA_MOVE, {3, 1, 0, 0, 0, 0}},
    {380, FAVORITE_GIFT_PLAY_ANIMATION, {5, 1, 0, 1, -2, 200}},
    {380, FAVORITE_GIFT_START_SPIN, {1, 2, 0, 0, 0, 0}},
    {383, FAVORITE_GIFT_TURN_HEAD_TO_CAMERA, {0, 0, 0, 0, 0, 0}},
    {388, FAVORITE_GIFT_START_SLIDE, {0x8000, 0, 0, 0, 0, 0}},
    {465, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {0, -20, -1000, 0, 0, 0}},
    {465, FAVORITE_GIFT_START_CAMERA_MOVE, {0, 0, -1, 0, 0, 0}},
    {465, FAVORITE_GIFT_RESET_HEAD, {0, 0, 0, 0, 0, 0}},
    {465, FAVORITE_GIFT_STOP_SLIDE, {0, 0, 0, 0, 0, 0}},
    {465, FAVORITE_GIFT_PLAY_ANIMATION, {6, 1, 0, 1, 1, 50}},
    {465, FAVORITE_GIFT_START_SPIN, {0, 10, 0, 0, 0, 0}},
    {475, FAVORITE_GIFT_PLAY_ANIMATION, {6, 0, 0, 30, 30, 50}},
    {475, FAVORITE_GIFT_STOP_HEAD, {0, 0, 0, 0, 0, 0}},
    {478, FAVORITE_GIFT_SET_FACE, {2, 0, 0, 0, 0, 0}},
    {495, FAVORITE_GIFT_STOP_CAMERA_MOVE, {0, 0, 0, 0, 0, 0}},
    {516, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {-200, 400, -1000, 0, 0, 0}},
    {516, FAVORITE_GIFT_START_CAMERA_MOVE, {-3, 1, 0, 0, 0, 0}},
    {516, FAVORITE_GIFT_PLAY_ANIMATION, {5, 1, 0, 1, -2, 200}},
    {516, FAVORITE_GIFT_START_SPIN, {0, 2, 0, 0, 0, 0}},
    {518, FAVORITE_GIFT_SNAP_HEAD_TO_CAMERA, {0, 0, 0, 0, 0, 0}},
    {529, FAVORITE_GIFT_START_SLIDE, {0x8000, 0, 0, 0, 0, 0}},
    {529, FAVORITE_GIFT_SET_FACE, {1, 0, 0, 0, 0, 0}},
    {560, FAVORITE_GIFT_STOP_SLIDE, {0, 0, 0, 0, 0, 0}},
    {560, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 11, -1, 200}},
    {560, FAVORITE_GIFT_START_SPIN, {1, 2, 0, 0, 0, 0}},
    {560, FAVORITE_GIFT_RESET_HEAD, {0, 0, 0, 0, 0, 0}},
    {565, FAVORITE_GIFT_STOP_HEAD, {0, 0, 0, 0, 0, 0}},
    {565, FAVORITE_GIFT_SET_CAMERA, {500, 100, -700, 100, 150, 0}},
    {565, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 1, 20, 11, 100}},
    {577, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 11, 20, 100}},
    {580, FAVORITE_GIFT_SET_CAMERA, {-150, 200, -900, 100, 150, 0}},
    {580, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 1, 20, 11, 100}},
    {590, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 0, 11, 20, 100}},
    {600, FAVORITE_GIFT_SET_CAMERA, {400, 800, -400, 100, 150, 0}},
    {600, FAVORITE_GIFT_PLAY_ANIMATION, {3, 1, 1, 20, 11, 100}},
    {610, FAVORITE_GIFT_SET_FACE, {2, 0, 0, 0, 0, 0}},
    {612, FAVORITE_GIFT_PLAY_ANIMATION, {7, 1, 0, 10, 60, 100}},
    {612, FAVORITE_GIFT_SET_CAMERA_AT_NECK, {0, 50, -350, 0, 50, 0}},
    {612, FAVORITE_GIFT_START_CAMERA_MOVE, {0, 0, -12, 0, 0, 0}},
    {650, FAVORITE_GIFT_STOP_CAMERA_MOVE, {0, 0, 0, 0, 0, 0}},
    {706, FAVORITE_GIFT_FINISH, {0, 0, 0, 0, 0, 0}},
};

static char sFavoriteGiftAnimations[][12] = {
    "idle00",
    "land00",
    "c_react00",
    "c_react01",
    "happy00",
    "i_walk00",
    "i_hoist00",
    "levelup00",
};

BOOL InteractionCharacter::AdvanceFavoriteGiftReaction(int frame, BOOL *finished) {
    *finished = FALSE;
    const FavoriteGiftCue *cue = &sFavoriteGiftReactionCues[mFavoriteGiftCueIndex];
    if (cue->mFrame > frame) {
        return FALSE;
    }

    BOOL advanced = TRUE;
    switch (cue->mKind) {
    case FAVORITE_GIFT_PLAY_ANIMATION: {
        const char *animation = sFavoriteGiftAnimations[cue->mArgs[0]];
        if (cue->mArgs[1] == 0) {
            SetNamedAnimation(animation);
        } else {
            BlendToNamedAnimation(animation);
        }
        BOOL once;
        if (cue->mArgs[4] == -2) {
            once = FALSE;
            mAnimStopping = FALSE;
        } else {
            if (cue->mArgs[4] == -1) {
                once = TRUE;
                mAnimStopping = FALSE;
            } else {
                once = TRUE;
                mAnimStopFrame = cue->mArgs[4] * FX32_ONE;
                mAnimStopping = TRUE;
            }
        }
        mAnimStopKind = cue->mArgs[2];
        fx32 startFrame = cue->mArgs[3] * FX32_ONE;
        switch (mAnimStopKind) {
        case 0:
            SetAnimSpeed(cue->mArgs[5] * FX32_ONE / 100);
            SetAnimFlagsAndFrame(once, startFrame, FALSE);
            break;
        case 1:
            SetAnimSpeed(-cue->mArgs[5] * FX32_ONE / 100);
            SetAnimFlagsAndFrame(once, startFrame, FALSE);
            break;
        case 2:
            GetAnimation()->mFinished = TRUE;
            SetAnimFlagsAndFrame(once, startFrame, TRUE);
            break;
        }
        break;
    }
    case FAVORITE_GIFT_START_SLIDE:
        mMoveAngle = cue->mArgs[0] + mMoveAngle;
        mSliding = TRUE;
        break;
    case FAVORITE_GIFT_STOP_SLIDE:
        mMoveAngle = mAngle;
        mSliding = FALSE;
        break;
    case FAVORITE_GIFT_START_SPIN:
        mSpinning = TRUE;
        mSpinDirection = cue->mArgs[0];
        mSpinFrame = 0;
        mSpinFrames = cue->mArgs[1];
        break;
    case FAVORITE_GIFT_SET_FACE:
        SetFace(cue->mArgs[0]);
        UpdateFace();
        break;
    case FAVORITE_GIFT_RESET_HEAD:
        ResetHeadTurn();
        break;
    case FAVORITE_GIFT_STOP_HEAD:
        ResetHeadTurn();
        StopHeadTurn();
        break;
    case FAVORITE_GIFT_TURN_HEAD_TO_CAMERA:
        TurnHeadToCamera();
        break;
    case FAVORITE_GIFT_SNAP_HEAD_TO_CAMERA:
        SnapHeadToCamera();
        break;
    case FAVORITE_GIFT_DRAW_CHARACTER:
        CharacterModel::Draw();
        break;
    case FAVORITE_GIFT_SET_CAMERA: {
        VecFx32 position = {
            cue->mArgs[0] * FX32_ONE / 100, cue->mArgs[1] * FX32_ONE / 100, cue->mArgs[2] * FX32_ONE / 100,
        };
        VecFx32 target = {
            cue->mArgs[3] * FX32_ONE / 100, cue->mArgs[4] * FX32_ONE / 100, cue->mArgs[5] * FX32_ONE / 100,
        };
        mContext->mCamera->SetPosition(position);
        mContext->mCamera->SetTarget(target);
        Camera_UpdateEye(mContext->mCamera->mCamera);
        mContext->mLights->Update();
        break;
    }
    case FAVORITE_GIFT_SET_CAMERA_AT_NECK: {
        VecFx32 position = {
            cue->mArgs[0] * FX32_ONE / 100, cue->mArgs[1] * FX32_ONE / 100, cue->mArgs[2] * FX32_ONE / 100,
        };
        VecFx32 target = {
            cue->mArgs[3] * FX32_ONE / 100, cue->mArgs[4] * FX32_ONE / 100, cue->mArgs[5] * FX32_ONE / 100,
        };
        VecFx32 neck;
        const VecFx32 &joint = GetJointPosition(JOINT_NECK);
        CopyVec(&neck, &joint);
        neck.x = mPos.x;
        neck.z = mPos.z;
        VEC_Add(&position, &neck, &position);
        VEC_Add(&target, &neck, &target);
        mContext->mCamera->SetPosition(position);
        mContext->mCamera->SetTarget(target);
        Camera_UpdateEye(mContext->mCamera->mCamera);
        mContext->mLights->Update();
        break;
    }
    case FAVORITE_GIFT_START_CAMERA_MOVE:
        mCameraMoving = TRUE;
        mCameraPositionStep.x = cue->mArgs[0] * FX32_ONE / 100;
        mCameraPositionStep.y = cue->mArgs[1] * FX32_ONE / 100;
        mCameraPositionStep.z = cue->mArgs[2] * FX32_ONE / 100;
        mCameraTargetStep.x = cue->mArgs[3] * FX32_ONE / 100;
        mCameraTargetStep.y = cue->mArgs[4] * FX32_ONE / 100;
        mCameraTargetStep.z = cue->mArgs[5] * FX32_ONE / 100;
        break;
    case FAVORITE_GIFT_STOP_CAMERA_MOVE:
        mCameraMoving = FALSE;
        break;
    case FAVORITE_GIFT_FINISH:
        *finished = TRUE;
        advanced = FALSE;
        break;
    }
    mFavoriteGiftCueIndex++;
    return advanced;
}

// Ends the body animation (marks it finished) once it reaches mAnimStopFrame
void InteractionCharacter::StopAnimationAtFrame() {
    if (!mAnimStopping) {
        return;
    }
    ModelAnimation *anim = AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId);
    fx32 frame = FX_Div(anim->mAnmObj->frame, anim->mUnknown10);
    switch (mAnimStopKind) {
    case 0:
    case 1:
        if (mAnimStopFrame <= frame) {
            anim->mFinished = TRUE;
            mAnimStopping = FALSE;
        }
        break;
    case 2:
        break;
    }
}

// Turns the character a step each frame for mSpinFrames frames, and slides it along mMoveAngle
void InteractionCharacter::UpdateSpinAndSlide() {
    if (mSpinning) {
        switch (mSpinDirection) {
        case 0:
            Turn(0x2000);
            if (++mSpinFrame >= mSpinFrames) {
                mSpinning = FALSE;
            }
            break;
        case 1:
            Turn(0xE000);
            if (++mSpinFrame >= mSpinFrames) {
                mSpinning = FALSE;
            }
            break;
        }
    }
    if (mSliding) {
        u16 angle = mMoveAngle;
        fx32 dx = FX_Mul(FX_CosIdx(angle), 0x49);
        fx32 dz = FX_Mul(FX_SinIdx(angle), 0x49);
        mPos.x += dx;
        mPos.z += dz;
    }
}

// Moves the scene's camera and its target by a step each frame
void InteractionCharacter::MoveCamera() {
    if (!mCameraMoving) {
        return;
    }
    VecFx32 position = mContext->mCamera->mPosition;
    VecFx32 target = mContext->mCamera->mTarget;
    VEC_Add(&position, &mCameraPositionStep, &position);
    VEC_Add(&target, &mCameraTargetStep, &target);
    mContext->mCamera->SetPosition(position);
    mContext->mCamera->SetTarget(target);
    Camera_UpdateEye(mContext->mCamera->mCamera);
}

// --- The character: what it was taught, its head and its speech --------------------------------------------------

extern "C" {
wchar_t *wcsncpy(wchar_t *dst, const wchar_t *src, size_t n);
}

void InteractionCharacter::SetTaughtWord(const wchar_t *word) {
    MI_CpuClear16(mTaughtWord, sizeof(mTaughtWord));
    wcsncpy(mTaughtWord, word, 16);
}

void InteractionCharacter::SetTaughtText(const wchar_t *text) {
    MI_CpuClear16(mTaughtPronunciation, sizeof(mTaughtPronunciation));
    wcsncpy(mTaughtPronunciation, text, 64);
}

// Outside the middle of the room (+-1 each way) it walks back to the middle, turned to the camera
#pragma push
#pragma opt_propagation off
BOOL InteractionCharacter::WalkToMiddleIfAway() {
    BOOL away = FALSE;
    const Camera *camera = &gCamera;
    fx32 eyeX = camera->mEye.x;
    fx32 eyeZ = camera->mEye.z;
    fx32 x = mPos.x;
    fx32 z = mPos.z;
    if (x < -FX32_ONE || x > FX32_ONE || z < -FX32_ONE || z > FX32_ONE) {
        mApproachTarget.x = 0;
        mApproachTarget.z = 0;
        mCameraWalkTarget.x = eyeX;
        mCameraWalkTarget.z = eyeZ;
        SetTargetFloorPos(mApproachTarget);
        away = TRUE;
    }
    return away;
}
#pragma pop

// Not turned to the camera: it walks towards it
BOOL InteractionCharacter::WalkToCameraIfNotFacing() {
    BOOL turning = FALSE;
    fx32 eyeX = gCamera.mEye.x;
    fx32 eyeZ = gCamera.mEye.z;
    if (!IsFacingCamera()) {
        mCameraWalkTarget.x = eyeX;
        mCameraWalkTarget.z = eyeZ;
        SetTargetFloorPos(mCameraWalkTarget);
        turning = TRUE;
    }
    return turning;
}

// Takes the visible item the player holds out (the last of them), if any
BOOL InteractionCharacter::TakeOfferedItem() {
    InteractionItemModel *items[10];
    int count;
    int index;
    BOOL found = FALSE;
    mContext->mPhysics->GetItems(items, &count, TRUE);
    for (int i = 0; i < count; i++) {
        if (items[i]->mMotion.mOffered) {
            index = i;
            found = TRUE;
        }
    }
    if (found) {
        mHeldItem = items[index];
    }
    return found;
}

// The head stops turning and looks ahead
void InteractionCharacter::StopHeadTurn() {
    mHeadTurn = 0;
    mHeadPitchNow = 0;
    mHeadYawNow = 0;
    mHeadRollNow = 0;
}

void InteractionCharacter::ResetHeadTurn() {
    mHeadTurn = 1;
    mHeadPitch = 0;
    mHeadYaw = 0;
    mHeadRoll = 0;
}

static inline u16 AngleTo(Character *character, FloorPos target) {
    FloorPos delta = target - character->GetFloorPos();
    return FX_Atan2Idx(delta.z, delta.x);
}

void InteractionCharacter::FaceCamera() {
    FloorPos camera;
    camera.x = gCamera.mEye.x;
    camera.z = gCamera.mEye.z;
    Character::SetAngle(AngleTo(this, camera));
}

// Turns the head towards a point, as far as the limits allow
void InteractionCharacter::TurnHeadTo(VecFx32 *target, int pitchLimit, int yawLimit) {
    u16 pitch = GetHeadPitchTo(target);
    u16 yaw = GetHeadYawTo(target);
    mHeadTurn = TRUE;
    CharacterBase::ClampHeadAngle(&pitch, pitchLimit);
    CharacterBase::ClampHeadAngle(&yaw, yawLimit);
    mHeadPitch = pitch;
    mHeadYaw = yaw;
    mHeadRoll = 0;
}

void InteractionCharacter::TurnHeadToCamera() {
    TurnHeadTo(&gCamera.mEye, 0x2000, 0x3F00);
}

void InteractionCharacter::TurnHeadToHeldItem(int pitchLimit, int yawLimit) {
    if (mHeldItem == NULL) {
        return;
    }
    VecFx32 point = mHeldItem->GetLookPoint();
    TurnHeadTo(&point, pitchLimit, yawLimit);
}

// The same, at once
void InteractionCharacter::SnapHeadTo(VecFx32 *target, int pitchLimit, int yawLimit) {
    u16 pitch = GetHeadPitchTo(target);
    u16 yaw = GetHeadYawTo(target);
    mHeadTurn = TRUE;
    CharacterBase::ClampHeadAngle(&pitch, pitchLimit);
    CharacterBase::ClampHeadAngle(&yaw, yawLimit);
    mHeadPitch = pitch;
    mHeadYaw = yaw;
    mHeadRoll = 0;
    mHeadPitchNow = pitch;
    mHeadYawNow = yaw;
    mHeadRollNow = 0;
}

void InteractionCharacter::SnapHeadToCamera() {
    SnapHeadTo(&gCamera.mEye, 0x2000, 0x3F00);
}

u16 InteractionCharacter::GetHeadPitchTo(VecFx32 *target) {
    MtxFx43 matrix;
    MtxFx33 rotation;
    GetJointMatrices(0, &matrix, &rotation);
    fx32 dz = target->z - mPos.z;
    fx32 dx = target->x - mPos.x;
    fx32 eyes = matrix._31 + 0xCCC;
    return -FX_Atan2Idx(target->y - eyes, SqrtXZ(dx, dz));
}

enum ResidentSpeechFile {
    SPEECH_TROUBLE,
    SPEECH_TALK,
    SPEECH_INTERACTION,
};

enum TroubleSpeechArgument {
    TROUBLE_ARG_RESIDENT_NAME = 1,
    TROUBLE_ARG_FIRST_RESIDENT_NAME,
    TROUBLE_ARG_RESIDENT_PRONOUN,
    TROUBLE_ARG_ITEM_NAME,
    TROUBLE_ARG_CLOTHES_NAME,
    TROUBLE_ARG_TAUGHT_WORD,
    TROUBLE_ARG_TAUGHT_WORD_WITH_PRONUNCIATION,
    TROUBLE_ARG_MOTTO,
};

enum TalkSpeechArgument {
    TALK_ARG_ITEM_NAME = 13,
    TALK_ARG_FIRST_RESIDENT_NAME,
    TALK_ARG_RESIDENT_PRONOUN,
};

static const wchar_t sTroubleBoyPronoun[] = L"ぼく";
static const wchar_t sTroubleBoyPronunciation[] = L"ボク";
static const wchar_t sTroubleDefaultPronoun[] = L"わたし";
static const wchar_t sTroubleDefaultPronunciation[] = L"ワタシ";
static const wchar_t sSpeechNameSeparator[] = L" ";
static const wchar_t sTalkBoyPronoun[] = L"ぼく";
static const wchar_t sTalkBoyPronunciation[] = L"ボク";
static const wchar_t sTalkDefaultPronoun[] = L"わたし";
static const wchar_t sTalkDefaultPronunciation[] = L"ワタシ";

void InteractionCharacter::Speak(int file, u32 message, int count, int *types, int *values, int mode) {
    SavedCharacter character;
    wchar_t speech[258];
    wchar_t display[2][65];
    wchar_t pronunciation[2][65];
    MessageFile *messages;
    switch (file) {
    case SPEECH_TROUBLE:
        messages = mContext->mTroubleMessages;
        break;
    case SPEECH_TALK:
        messages = mContext->mTalkMessages;
        break;
    case SPEECH_INTERACTION:
        messages = mContext->mMiiTouchMessages;
        break;
    }
    mSpeechWindow->mMessageFile = messages;
    mSpeechWindow->mText[0].mHAlign = 0;
    mContext->mText->mMessageFile = messages;
    mContext->mText->mMessage = message + 1;

    switch (file) {
    case SPEECH_TROUBLE:
    case SPEECH_INTERACTION:
        for (int i = 0; i < count; i++) {
            int type = types[i];
            if (type == TROUBLE_ARG_FIRST_RESIDENT_NAME && mIndex == 0) {
                type = TROUBLE_ARG_RESIDENT_PRONOUN;
            }
            switch (type) {
            case TROUBLE_ARG_RESIDENT_NAME:
                GameData_ReadCharacter(&gGameData, values[i], &character);
                MiiData_GetName(&character, display[i]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case TROUBLE_ARG_FIRST_RESIDENT_NAME:
                GameData_ReadCharacter(&gGameData, 0, &character);
                MiiData_GetName(&character, display[i]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case TROUBLE_ARG_RESIDENT_PRONOUN: {
                GameData_ReadCharacter(&gGameData, values[i], &character);
                int age = GetAge(&character, &mContext->mClock->mDate);
                if (age >= 0 && age <= 12 && MiiData_GetSex(&character) == 0) {
                    wcscpy(display[i], sTroubleBoyPronoun);
                    wcscpy(pronunciation[i], sTroubleBoyPronunciation);
                } else {
                    wcscpy(display[i], sTroubleDefaultPronoun);
                    wcscpy(pronunciation[i], sTroubleDefaultPronunciation);
                }
                break;
            }
            case TROUBLE_ARG_ITEM_NAME:
                wcscpy(display[i], mContext->mItemMessages->GetText(values[i]));
                wcscpy(pronunciation[i], mContext->mItemMessages->GetText(values[i] + 255));
                break;
            case TROUBLE_ARG_CLOTHES_NAME:
                wcscpy(display[i], mContext->mCostumeMessages->GetText(values[i]));
                wcscpy(pronunciation[i], mContext->mCostumeMessages->GetText(values[i] + 300));
                break;
            case TROUBLE_ARG_TAUGHT_WORD:
                wcscpy(display[i], mTaughtWord);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case TROUBLE_ARG_TAUGHT_WORD_WITH_PRONUNCIATION:
                wcscpy(display[i], mTaughtWord);
                wcscpy(pronunciation[i], mTaughtPronunciation);
                break;
            case TROUBLE_ARG_MOTTO:
                wcscpy(display[i], mMotto);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 9:
                wcscpy(display[i], mMottos[0]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 10:
                wcscpy(display[i], mMottos[1]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 11:
                wcscpy(display[i], mMottos[2]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 12:
                wcscpy(display[i], mMottos[3]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            }
            mSpeechWindow->SetStringArg(display[i], i);
            mContext->mText->SetStringArg(pronunciation[i], i);
        }
        break;
    case SPEECH_TALK:
        for (int i = 0; i < count; i++) {
            int type = types[i];
            if (type == TALK_ARG_FIRST_RESIDENT_NAME && mIndex == 0) {
                type = TALK_ARG_RESIDENT_PRONOUN;
            }
            switch (type) {
            case 1:
            case 2:
            case 3:
            case 16:
            case 17:
            case 18:
            case 19:
                GameData_ReadCharacter(&gGameData, values[i], &character);
                MiiData_GetName(&character, display[i]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 4:
            case 5:
            case 6:
                GameData_ReadCharacter(&gGameData, values[i], &character);
                wcscpy(display[i], character.mFamilyName);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 7:
            case 8:
            case 9:
                GameData_ReadCharacter(&gGameData, values[i], &character);
                wcscpy(display[i], character.mName);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case 10:
            case 11:
            case 12:
                GameData_ReadCharacter(&gGameData, values[i], &character);
                wcscpy(display[i], character.mFamilyName);
                wcscat(display[i], sSpeechNameSeparator);
                wcscat(display[i], character.mName);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case TALK_ARG_ITEM_NAME:
                wcscpy(display[i], mContext->mItemMessages->GetText(values[i]));
                wcscpy(pronunciation[i], mContext->mItemMessages->GetText(values[i] + 255));
                break;
            case TALK_ARG_FIRST_RESIDENT_NAME:
                GameData_ReadCharacter(&gGameData, 0, &character);
                MiiData_GetName(&character, display[i]);
                MakeSpeechText(pronunciation[i], display[i], sizeof(display[i]));
                break;
            case TALK_ARG_RESIDENT_PRONOUN: {
                GameData_ReadCharacter(&gGameData, values[i], &character);
                int age = GetAge(&character, &mContext->mClock->mDate);
                if (age >= 0 && age <= 12 && MiiData_GetSex(&character) == 0) {
                    wcscpy(display[i], sTalkBoyPronoun);
                    wcscpy(pronunciation[i], sTalkBoyPronunciation);
                } else {
                    wcscpy(display[i], sTalkDefaultPronoun);
                    wcscpy(pronunciation[i], sTalkDefaultPronunciation);
                }
                break;
            }
            }
            mSpeechWindow->SetStringArg(display[i], i);
            mContext->mText->SetStringArg(pronunciation[i], i);
        }
        break;
    }
    mSpeechWindow->Show(message, mode, 120);
    mSpeechWindow->mMessageFile = mContext->mTroubleMessages;
    mContext->mText->ExpandMessage();
    wcscpy(speech, mContext->mText->mText);
    mTtsPlayer->Speak(reinterpret_cast<const u16 *>(speech), 0);
}

void InteractionCharacter::Speak(int file, u32 message, int type, int value, int mode) {
    Speak(file, message, 1, &type, &value, mode);
}

void InteractionCharacter::Speak(int file, u32 message, int mode) {
    Speak(file, message, 0, 0, mode);
}

// How old a character is on a date: -1 without a birth year
int InteractionCharacter::GetAge(SavedCharacter *character, RTCDate *date) {
    int year = date->year + 2000;
    int month = date->month;
    int day = date->day;
    int birthYear = character->mBirthYear;
    int birthMonth = character->GetParameter(PARAM_BIRTH_MONTH);
    int birthDay = character->GetParameter(PARAM_BIRTH_DAY);
    if (birthYear == 0xFFF) {
        return -1;
    }
    if (day < birthDay) {
        month--;
    }
    if (month < birthMonth) {
        year--;
    }
    int age = year - birthYear;
    if (age < 0) {
        age = -1;
    }
    return age;
}

// --- The file's static initialiser ------------------------------------------------------------------------------

// The compiler writes it for sTroubleMeterPosition, the file's one object initialised at run time.
