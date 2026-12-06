#include "AffinityScene.h"
#include "MainProgram.h"

extern "C" {
extern const u8 sBirthCycleAffinityGroups[60];
extern const u8 sFriendAffinityScores[12][12];
extern const u8 sCoupleAffinityScores[12][12];
}

static const char *sAffinitySkinPaletteFiles[] = {
    "C00:/skin_c0.ntfp", "C01:/skin_c1.ntfp", "C02:/skin_c2.ntfp",
    "C03:/skin_c3.ntfp", "C04:/skin_c4.ntfp", "C05:/skin_c5.ntfp",
};

static const u32 sAffinityTextMessages[5] = {0x8B, 0x8B, 0x96, 0x98, 0xB3};
static const int sAffinityTextPlanes[5] = {0x10, 0x10, 0x10, 0x10, 0x1000};
static const int sAffinityTextFonts[5] = {0, 0, 0, 2, 0};
static const WindowPoint sAffinityTextPositions[5] = {{66, 140}, {190, 140}, {128, 19}, {128, 167}, {128, 56}};
static const u16 sAffinitySpriteSequences[5] = {1, 1, 0, 0, 3};
static const WindowPoint sAffinitySpritePositions[5] = {{66, 96}, {190, 96}, {66, 96}, {190, 96}, {128, 96}};
static const VecFx32 sAffinityCameraTarget = {0, 0, 0};
static const VecFx32 sAffinityKeyLightDirection = {0, 2500, -10000};
static const VecFx32 sAffinityFillLightDirection = {0, -3000, -10000};

// --- The scene's data ---

// The touch screen's four buttons: sort, back, decide, choose again
static const u8 sAffinityButtonSequences[4] = {0x7B, 0x00, 0x76, 0x76};
static const u8 sAffinityButtonPressedSequences[4] = {0x7C, 0x01, 0x77, 0x77};
static const WindowPoint sAffinityButtonPositions[4] = {{0xD5, 0x13}, {0xF2, 0x0D}, {0x80, 0xAD}, {0xC2, 0xAD}};
static const WindowPoint sAffinityButtonSizes[4] = {{0x1A, 0x22}, {0x18, 0x16}, {0x74, 0x1E}, {0x74, 0x1E}};
static const ButtonSounds sAffinityButtonSounds[4] = {{10, -1, 0, -1}, {13, 1, 0, -1}, {10, -1, 0, -1}, {12, -1, 0, -1}};
static const int sAffinityButtonMessages[4] = {-1, -1, 0x8C, 0x95};
static const int sAffinityButtonFonts[4] = {-1, -1, 2, 2};
// Where the decide and choose-again buttons go once the first Mii is chosen
static const WindowPoint sAffinitySecondButtonPositions[2] = {{0xC2, 0xAD}, {0x3E, 0xAD}};

// The result screen's two buttons: back and again
static const u16 sAffinityResultButtonSequences[2] = {0, 4};
static const WindowPoint sAffinityResultButtonPositions[2] = {{0xF2, 0x0D}, {0x80, 0xAD}};
static const WindowPoint sAffinityResultButtonSizes[2] = {{0x18, 0x16}, {0x9E, 0x1E}};
static const ButtonSounds sAffinityResultButtonSounds[2] = {{12, 1, 0, -1}, {10, -1, 0, -1}};
static const int sAffinityResultButtonMessages[2] = {-1, 0xB0};
static const int sAffinityResultButtonFonts[2] = {-1, 2};

// The list's panel
static const WindowPoint sPanelButtonPosition = {0x77, 0x2F};
static const WindowPoint sPanelButtonSize = {0xE4, 0x12};
static const WindowPoint sPanelTextPosition = {0x0D, 0x29};
static const WindowPoint sPanelUpPosition = {0xF4, 0x2C};
static const WindowPoint sPanelUpSize = {0x0E, 0x0C};
static const WindowPoint sPanelDownPosition = {0xF4, 0x96};
static const WindowPoint sPanelDownSize = {0x0E, 0x0C};
static const WindowPoint sPanelScrollBarPosition = {0xF4, 0x61};
static const ScreenRect sAffinityPanelScrollBarRect = {-8, -8, 0x10, 0x10};

// The sort menu: a button for each of the seven orders
static const ScreenRect sAffinitySortMenuRect = {0x14, 0x0C, 0xD8, 0xA8};
static const u8 sAffinitySortButtonSequences[7] = {0x6A, 0x6A, 0x6A, 0x6A, 0x6A, 0x6A, 0x6A};
static const u8 sAffinitySortButtonPressedSequences[7] = {0x6B, 0x6B, 0x6B, 0x6B, 0x6B, 0x6B, 0x6B};
static const WindowPoint sAffinitySortButtonPositions[7] = {{0x80, 0x1E}, {0x80, 0x34}, {0x80, 0x4A}, {0x80, 0x60},
                                                    {0x80, 0x76}, {0x80, 0x8C}, {0x80, 0xA2}};
static const WindowPoint sAffinitySortButtonSizes[7] = {{0x80, 0x14}, {0x80, 0x14}, {0x80, 0x14}, {0x80, 0x14},
                                                {0x80, 0x14}, {0x80, 0x14}, {0x80, 0x14}};
static const WindowPoint sAffinitySortTextOffsets[7] = {{8, 2}, {8, 2}, {8, 2}, {8, 2}, {8, 2}, {8, 2}, {8, 2}};
static const int sAffinitySortMessages[7] = {0x7F, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85};
// Not constants: the static initialiser computes them from the buttons' positions
static const WindowPoint sAffinitySortTextPositions[7] = {
    {sAffinitySortButtonPositions[0].x - 0x20, sAffinitySortButtonPositions[0].y - 6},
    {sAffinitySortButtonPositions[1].x - 0x20, sAffinitySortButtonPositions[1].y - 6},
    {sAffinitySortButtonPositions[2].x - 0x20, sAffinitySortButtonPositions[2].y - 6},
    {sAffinitySortButtonPositions[3].x - 0x20, sAffinitySortButtonPositions[3].y - 6},
    {sAffinitySortButtonPositions[4].x - 0x20, sAffinitySortButtonPositions[4].y - 6},
    {sAffinitySortButtonPositions[5].x - 0x20, sAffinitySortButtonPositions[5].y - 6},
    {sAffinitySortButtonPositions[6].x - 0x20, sAffinitySortButtonPositions[6].y - 6},
};

// The message window and the question window
static const ScreenRect sAffinityMessageRect = {0x14, 0x14, 0xD8, 0x98};
static const WindowPoint sMessageButtonPosition = {0x80, 0x91};
static const WindowPoint sMessageButtonSize = {0x5E, 0x1E};
static const WindowPoint sMessageTextPosition = {0x26, 0x21};
static const ScreenRect sAffinityQuestionRect = {0x14, 0x14, 0xD8, 0x98};
static const WindowPoint sQuestionYesPosition = {0xB5, 0x95};
static const WindowPoint sQuestionYesSize = {0x5E, 0x1E};
static const WindowPoint sQuestionNoPosition = {0x4B, 0x95};
static const WindowPoint sQuestionNoSize = {0x5E, 0x1E};
static const WindowPoint sQuestionTextPosition = {0x26, 0x21};

// --- The scene ---

void AffinityScene::StartLoading() {
    mPart.MountArchives();
    ArchiveManager_MountCompressed(&gArchiveManager, "SFL", "Scn/Scene/SceneAffinity_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "LST", "Scn/List/List_RightJobList_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TME", "Msg/TmdEtcMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TMJ", "Msg/TmdContentsMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TMC", "Msg/TmdcommonMsgJP_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "CAP", "Scn/Scene/NgCaption_LZ.bin", 0);
    gSoundManager.LoadGroup(0x51);
    gSoundManager.LoadGroup(0x2F);
    if (gSceneManager.mPreviousSceneId == 0x80) {
        gSoundManager.StartSeqIfNotPlaying(0, 0x40);
    }
}

void AffinityScene::Init() {
    gSoundManager.StartSeqIfNotPlaying(0, 0x40);
    mCharOffset = 0x226;
    mUpperCharOffset = 0x190;
    mScroll = 0;
    VramTransferQueue_LoadFile(&gVramTransferQueue, "LST:/BG_list.ncg", 0x700, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "LST:/BG_list.ncl", 0x700, -1, -1, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "LST:/BG_list.nsc", 0x100, 0, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 0x100, 3);
    ScreenLoader_LoadFile(&gScreenLoader, "LST:/BG_RightJob_frame.nsc", 0x200, 0, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 0x200, 2);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "CAP:/caption.ncg", 2, 0, 0, 0, -1);
    ScreenLoader_LoadFile(&gScreenLoader, "CAP:/caption.nsc", 2, 0, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 0);
    ObjResourceManager_LoadCell(&gObjResourceManager, "LST:/Obj_Mii_list.nce", 0x1000, 0);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "LST:/Obj_list.ncg", 0x1000, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "LST:/Obj_list.ncl", 0x1000, -1, -1, -1);
    ObjResourceManager_LoadCell(&gObjResourceManager, "SFL:/Obj_up.nce", 0x10, 1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "SFL:/Obj_up.ncg", 0x10, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "SFL:/Obj_up.ncl", 0x10, -1, -1, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 0x10, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 4, 2);
    ScreenLoader_SetPriority(&gScreenLoader, 8, 3);
    gScreenControl.Set(0x171D);
    ScreenControl_SetBlendAlpha(&gScreenControl, 2, 0x1D, 8, 8);
    mMessageFiles[0].Open("TME:tmd_etc_msg_JP.bmg");
    mMessageFiles[1].Open("TMJ:tmd_contents_msg_JP.bmg");
    mMessageFiles[2].Open("TMC:tmd_common_msg_JP.bmg");

    mPanel.Init(6);
    mPanel.SetBackground(0x100, 0x26);
    PaletteLoader_SetBackdrop(&gPaletteLoader, 0x5FDF, 0x100);
    mPanel.InitButtons(0, 0x68, 0x69, sPanelButtonPosition, sPanelButtonSize);
    mPanel.InitTexts(0x1000, sPanelTextPosition, &mCharOffset);
    mPanel.InitUpButton(0, 2, 3, sPanelUpPosition, sPanelUpSize);
    mPanel.InitDownButton(0, 4, 5, sPanelDownPosition, sPanelDownSize);
    mPanel.InitScrollBar(0, 6, 7, 0x61, 0x4A, 1, sPanelScrollBarPosition, sAffinityPanelScrollBarRect);
    mPanel.SetUpScrollBar(2, 6, 7);
    mTabs.Init(0, 8);
    mList.Init(&mPanel, &mTabs);
    mList.Load();
    mSortKey = gGameData.mMiiListSortKey;
    mList.mSelectInGroup = FALSE;
    if (gSceneManager.mPreviousSceneId == 0x20) {
        if (!mList.SelectIndex(gSceneMemory.mCharacters[0])) {
            mList.SelectIndex(0);
        }
        mList.Sort(mSortKey, FALSE);
    } else {
        mList.Sort(mSortKey, TRUE);
    }

    for (int i = 0; i < 4; i++) {
        Sprite_Init(&mButtons[i], 0, sAffinityButtonSequences[i], 0x80, 0x60, TRUE);
        SpriteButton_SetKind(&mButtons[i], 4);
        SpriteButton_SetSequences(&mButtons[i], sAffinityButtonSequences[i], sAffinityButtonPressedSequences[i]);
        mButtons[i].SetPosition(FxVec2(sAffinityButtonPositions[i].x << FX32_SHIFT, sAffinityButtonPositions[i].y << FX32_SHIFT));
        SpriteButton_SetTouchRect(&mButtons[i], sAffinityButtonSizes[i].x, sAffinityButtonSizes[i].y);
        SpriteButton_Reset(&mButtons[i]);
        mButtons[i].mUnknown5E = 1;
        SpriteButton_SetSounds(&mButtons[i], &sAffinityButtonSounds[i]);
        if (sAffinityButtonMessages[i] == -1) {
            mButtons[i].mText.mSprite.mVisible = FALSE;
        } else {
            mCharOffset += TextButton_SetMessage(&mButtons[i], &mMessageFiles[1], sAffinityButtonMessages[i],
                                                 &gFonts[sAffinityButtonFonts[i]].mFont, 0x1000, mCharOffset);
        }
    }
    SpriteButton_SetDisabled(&mButtons[2], TRUE);
    mButtons[3].mVisible = FALSE;
    int i;
    for (i = 0; i < 2; i++) {
        Sprite_Init(&mResultButtons[i], 0, 0, 0x80, 0x60, TRUE);
        mResultButtons[i].mVisible = FALSE;
    }
    for (i = 0; i < 2; i++) {
        mResultSprites[i].mVisible = FALSE;
    }

    mUpperCharOffset += mSpeechWindow.Init(mUpperCharOffset, &mMessageFiles[1], 2, 0x10, NULL, FALSE);
    mPart.Init(&mUpperCharOffset, &mCharOffset);
    if (mList.mCount != 0 && mList.mSelectedIndex != 0xFFFF && mList.mSelected != -1) {
        ShowSelection();
    }

    int charOffset = mCharOffset;
    ScreenRect sortRect = sAffinitySortMenuRect;
    MessageWindow_Init(&mWindows[0], sortRect);
    MessageWindow_SetScreen(&mWindows[0], "LST:/Window_down.nsc", 0x400);
    func_020331bc(&mWindows[0], 0x3F00, sortRect);
    for (int i = 0; i < 7; i++) {
        func_020331f8(&mWindows[0], i, 0, sAffinitySortButtonSequences[i], sAffinitySortButtonPressedSequences[i],
                      sAffinitySortButtonPositions[i], sAffinitySortButtonSizes[i], 10, -1, 0, -1, 1);
    }
    for (int i = 0; i < 7; i++) {
        MessageWindow_AddTextInArea(&mWindows[0], &mMessageFiles[0], sAffinitySortMessages[i], &gFonts[0].mFont, 0x1000,
                                    sAffinitySortTextOffsets[i], sAffinitySortTextPositions[i], &mCharOffset);
    }
    MessageWindow_SetTextsHAlign(&mWindows[0], 1);

    mCharOffset = charOffset;
    ScreenRect messageRect = sAffinityMessageRect;
    MessageWindow_Init(&mWindows[1], messageRect);
    MessageWindow_SetScreen(&mWindows[1], "LST:/Window_common.nsc", 0x400);
    func_020331bc(&mWindows[1], 0x3F00, messageRect);
    func_020334ac(&mWindows[1], 0, 0, 0x74, 0x75, sMessageButtonPosition, sMessageButtonSize, &mMessageFiles[2], 4,
                  &gFonts[1].mFont, 0x1000, &mCharOffset, 10, -1, 0, -1, 1);
    MessageWindow_AddText(&mWindows[1], &mMessageFiles[1], 0x8D, &gFonts[0].mFont, 0x1000, sMessageTextPosition,
                          &mCharOffset);
    MessageWindow_SetTextsHAlign(&mWindows[1], 1);
    MessageWindow_SetTextsVAlign(&mWindows[1], 1);

    mCharOffset = charOffset;
    ScreenRect questionRect = sAffinityQuestionRect;
    MessageWindow_Init(&mWindows[2], questionRect);
    MessageWindow_SetScreen(&mWindows[2], "LST:/Window_common.nsc", 0x400);
    func_020331bc(&mWindows[2], 0x3F00, questionRect);
    func_020334ac(&mWindows[2], 0, 0, 0x74, 0x75, sQuestionYesPosition, sQuestionYesSize, &mMessageFiles[1], 0x94,
                  &gFonts[1].mFont, 0x1000, &mCharOffset, 10, -1, 0, -1, 1);
    func_020334ac(&mWindows[2], 1, 0, 0x74, 0x75, sQuestionNoPosition, sQuestionNoSize, &mMessageFiles[1], 0x95,
                  &gFonts[1].mFont, 0x1000, &mCharOffset, 12, -1, 0, -1, 1);
    MessageWindow_AddText(&mWindows[2], &mMessageFiles[1], 0x93, &gFonts[0].mFont, 0x1000, sQuestionTextPosition,
                          &mCharOffset);
    MessageWindow_SetTextsHAlign(&mWindows[2], 1);
    MessageWindow_SetTextsVAlign(&mWindows[2], 1);

    mTtsPlayer.InitEngine();
    mState = STATE_INTRO;
    MessageWindow_Open(&mWindows[1], 0x12, 1);
}

void AffinityScene::Update() {
    mTtsPlayer.Update();
    switch (mState) {
    case STATE_CHOOSE_FIRST:
    case STATE_CHOOSE_SECOND:
        UpdateChoosing();
        break;
    case STATE_SORT_FIRST:
    case STATE_SORT_SECOND:
        UpdateSortMenu();
        break;
    case STATE_INTRO:
    case STATE_FIRST_CHOSEN:
        UpdateMessage();
        break;
    case STATE_QUESTION:
        UpdateQuestion();
        break;
    case STATE_FADE_OUT:
        if (ScreenControl_BlendFadeOut(&gScreenControl, 0x3F00, 1)) {
            ScreenLoader_LoadFile(&gScreenLoader, "SFL:/BG_down.nsc", 0x200, 0, 0, 0, 0, -1);
            VramTransferQueue_LoadFile(&gVramTransferQueue, "SFL:/BG_down.ncg", 0x100, 0, 0, 0, -1);
            PaletteLoader_LoadFile(&gPaletteLoader, "SFL:/BG_down.ncl", 0x100, -1, -1, -1);
            for (int i = 0; i < 4; i++) {
                mButtons[i].mVisible = FALSE;
            }
            ObjResourceManager_LoadCell(&gObjResourceManager, "SFL:/Obj_down.nsc", 0x1000, 0);
            VramTransferQueue_LoadFile(&gVramTransferQueue, "SFL:/Obj_down.ncg", 0x1000, 0, 0, 0, -1);
            PaletteLoader_LoadFile(&gPaletteLoader, "SFL:/Obj_down.ncl", 0x1000, -1, -1, -1);
            for (int i = 0; i < 2; i++) {
                u16 sequence = sAffinityResultButtonSequences[i];
                Sprite_Init(&mResultButtons[i], 0, sequence, 0x80, 0x60, TRUE);
                SpriteButton_SetKind(&mResultButtons[i], 4);
                SpriteButton_SetSequences(&mResultButtons[i], sequence, (u16)(sequence + 1));
                mResultButtons[i].SetPosition(
                    FxVec2(sAffinityResultButtonPositions[i].x << FX32_SHIFT, sAffinityResultButtonPositions[i].y << FX32_SHIFT));
                SpriteButton_SetTouchRect(&mResultButtons[i], sAffinityResultButtonSizes[i].x, sAffinityResultButtonSizes[i].y);
                SpriteButton_Reset(&mResultButtons[i]);
                mResultButtons[i].mUnknown5E = 1;
                SpriteButton_SetSounds(&mResultButtons[i], &sAffinityResultButtonSounds[i]);
                if (sAffinityResultButtonMessages[i] == -1) {
                    mResultButtons[i].mText.mSprite.mVisible = FALSE;
                } else {
                    mCharOffset += TextButton_SetMessage(&mResultButtons[i], &mMessageFiles[1],
                                                         sAffinityResultButtonMessages[i],
                                                         &gFonts[sAffinityResultButtonFonts[i]].mFont, 0x1000, mCharOffset);
                }
            }
            mResultButtons[0].mVisible = FALSE;
            mResultButtons[1].mVisible = FALSE;
            for (int i = 0; i < 2; i++) {
                Sprite_Init(&mResultSprites[i], 0, (u16)(i + 6), 0x80, 0x60, TRUE);
                mResultSprites[i].mVisible = FALSE;
            }
            mResultSprites[0].mVisible = TRUE;
            mState = STATE_FADE_IN;
            mFrame = 0;
        }
        break;
    case STATE_FADE_IN:
        ScreenControl_BlendFadeIn(&gScreenControl, 0x3F00, -1);
        if (mFrame++ > 120) {
            mResultButtons[0].mVisible = TRUE;
            mResultButtons[1].mVisible = TRUE;
            mResultSprites[0].mVisible = FALSE;
            mPart.ShowResult();
            mState = STATE_RESULT;
            mFrame = 0;
        }
        break;
    case STATE_RESULT:
    case STATE_RESULT_SHOWN:
        if (mState == STATE_RESULT) {
            if (mFrame == 60) {
                mState = STATE_RESULT_SHOWN;
                mResultSprites[1].mVisible = TRUE;
                gSoundManager.StartSeqArc(2, 0xD, 3);
                mFrame++;
            } else if (mFrame < 60) {
                mFrame++;
            }
        }
        for (int i = 0; i < 2; i++) {
            if (SpriteButton_Update(&mResultButtons[i])) {
                switch (i) {
                case 0:
                    gSceneManager.RequestScene(0x5F);
                    break;
                case 1:
                    gSceneManager.RequestScene(mSceneId);
                    break;
                }
            }
        }
        break;
    case STATE_STEPS:
        UpdateSteps();
        break;
    }
    mPart.Update();
    mSpeechWindow.Update();
    mScroll += 0x4CC;
    ScreenLoader_SetScrollX(&gScreenLoader, 4, mScroll >> FX32_SHIFT);
}

void AffinityScene::UpdateChoosing() {
    int pressed = -1;
    for (int i = 0; i < 4; i++) {
        if (SpriteButton_Update(&mButtons[i])) {
            pressed = i;
        }
    }
    switch (pressed) {
    case 0:
        switch (mState) {
        case STATE_CHOOSE_FIRST:
            mState = STATE_SORT_FIRST;
            break;
        case STATE_CHOOSE_SECOND:
            mState = STATE_SORT_SECOND;
            break;
        }
        MessageWindow_Open(&mWindows[0], 0x12, 1);
        break;
    case 1:
        gSceneManager.RequestScene(0x5F);
        break;
    case 2:
        switch (mState) {
        case STATE_CHOOSE_FIRST: {
            wchar_t name[11];
            MI_CpuClear16(name, sizeof(name));
            if (mPart.mMode == AffinityPart::MODE_FIRST_MAN) {
                FaceCast *cast = &mPart.mCast;
                MiiData_GetName(&cast->mFaces[0], name);
            } else {
                FaceCast *cast = &mPart.mCast;
                MiiData_GetName(&cast->mFaces[1], name);
            }
            mWindows[1].mTexts[0].SetStringArg(name, 0);
            mWindows[1].mTexts[0].ExpandMessage();
            MessageWindow_SetTextMessage(&mWindows[1], 0, 0x8E);
            mState = STATE_FIRST_CHOSEN;
            MessageWindow_Open(&mWindows[1], 0x12, 1);
            break;
        }
        case STATE_CHOOSE_SECOND:
            mState = STATE_QUESTION;
            MessageWindow_Open(&mWindows[2], 0x12, 1);
            break;
        }
        break;
    case 3:
        gSceneManager.RequestScene(mSceneId);
        break;
    }
    mList.Update();
    if (mList.mChanged && mList.mSelectedIndex != 0xFFFF && mList.mSelected != -1) {
        ShowSelection();
        mList.mSelectInGroup = TRUE;
    }
}

// Shows the Mii selected in the list on the top screen, and whether it can be chosen: one without a birthday
// cannot, and neither can the first one again
void AffinityScene::ShowSelection() {
    u32 month;
    SavedCharacter *selected = &mList.mResidents[mList.mSelected];
    u32 year = selected->mBirthYear;
    month = selected->GetParameter(PARAM_BIRTH_MONTH);
    u32 day = mList.mResidents[mList.mSelected].GetParameter(PARAM_BIRTH_DAY);
    if (mState == STATE_CHOOSE_SECOND) {
        SavedCharacter *selected = &mList.mResidents[mList.mSelected];
        if (selected->mIndex == mPart.mFirst) {
            switch (mState) {
            case STATE_CHOOSE_FIRST:
                mPart.SetFirst(selected, TRUE);
                break;
            case STATE_CHOOSE_SECOND:
                mPart.SetSecond(selected, TRUE);
                break;
            }
            SpriteButton_SetDisabled(&mButtons[2], TRUE);
            mSpeechWindow.Show(0x92, SpeechWindow::MODE_MANUAL, 120);
            return;
        }
    }
    if (year >= 1900 && year <= 2099 && month >= 1 && month <= 12 && day >= 1 && day <= 31) {
        switch (mState) {
        case STATE_CHOOSE_FIRST:
            mPart.SetFirst(&mList.mResidents[mList.mSelected], FALSE);
            break;
        case STATE_CHOOSE_SECOND:
            mPart.SetSecond(&mList.mResidents[mList.mSelected], FALSE);
            break;
        }
        SpriteButton_SetDisabled(&mButtons[2], FALSE);
        mSpeechWindow.Hide();
        return;
    }
    switch (mState) {
    case STATE_CHOOSE_FIRST:
        mPart.SetFirst(&mList.mResidents[mList.mSelected], TRUE);
        break;
    case STATE_CHOOSE_SECOND:
        mPart.SetSecond(&mList.mResidents[mList.mSelected], TRUE);
        break;
    }
    SpriteButton_SetDisabled(&mButtons[2], TRUE);
    mSpeechWindow.Show(0x91, SpeechWindow::MODE_MANUAL, 120);
}

void AffinityScene::UpdateSortMenu() {
    MessageWindow_Update(&mWindows[0]);
    switch (mWindows[0].mResult) {
    case 0:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 0) {
            mList.Sort(0, FALSE);
        }
        break;
    case 1:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 1) {
            mList.Sort(1, FALSE);
        }
        break;
    case 2:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 2) {
            mList.Sort(2, FALSE);
        }
        break;
    case 3:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 3) {
            mList.Sort(3, FALSE);
        }
        break;
    case 4:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 4) {
            mList.Sort(4, FALSE);
        }
        break;
    case 5:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 5) {
            mList.Sort(5, FALSE);
        }
        break;
    case 6:
        mWindows[0].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[0], 0x24);
        if (mList.mSortKey != 6) {
            mList.Sort(6, FALSE);
        }
        break;
    }
    if (mWindows[0].mTransitionDone) {
        switch (mState) {
        case STATE_SORT_FIRST:
            mState = STATE_CHOOSE_FIRST;
            break;
        case STATE_SORT_SECOND:
            mState = STATE_CHOOSE_SECOND;
            break;
        }
    }
}

void AffinityScene::UpdateMessage() {
    MessageWindow_Update(&mWindows[1]);
    if (mWindows[1].mResult != -1) {
        mWindows[1].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[1], 0x24);
    }
    if (!mWindows[1].mTransitionDone) {
        return;
    }
    switch (mState) {
    case STATE_INTRO:
        mState = STATE_CHOOSE_FIRST;
        break;
    case STATE_FIRST_CHOSEN:
        mButtons[3].mVisible = TRUE;
        SpriteButton_SetDisabled(&mButtons[2], TRUE);
        for (int i = 2; i <= 3; i++) {
            mButtons[i].SetPosition(FxVec2(sAffinitySecondButtonPositions[i - 2].x << FX32_SHIFT,
                                           sAffinitySecondButtonPositions[i - 2].y << FX32_SHIFT));
        }
        mList.ClearSelection();
        mState = STATE_CHOOSE_SECOND;
        break;
    case STATE_QUESTION:
        mPart.StartThinking();
        mFrame = 0;
        mState = STATE_FADE_OUT;
        break;
    }
}

void AffinityScene::UpdateQuestion() {
    MessageWindow_Update(&mWindows[2]);
    int result = mWindows[2].mResult;
    if (result != -1) {
        mWindows[2].mUnknownSetBeforeClose = 15;
        MessageWindow_Close(&mWindows[2], 0x24);
        mAnswer = result;
    }
    if (!mWindows[2].mTransitionDone) {
        return;
    }
    switch (mAnswer) {
    case 0:
        gSoundManager.StartSeqIfNotPlaying(0, 0x41);
        mPart.StartThinking();
        mFrame = 0;
        mState = STATE_FADE_OUT;
        break;
    case 1:
        gSceneManager.RequestScene(mSceneId);
        break;
    }
}

void AffinityScene::UpdateSteps() {
    switch (mStep) {
    case 0:
        if (mStepFrame >= 10) {
            NextStep();
        }
        mStepFrame++;
        break;
    case 1:
    case 2:
        if (mTtsPlayer.IsEngineIdle() == TRUE) {
            NextStep();
        }
        break;
    case 3:
        if (mStepFrame >= 60) {
            NextStep();
        }
        mStepFrame++;
        break;
    case 4:
        NextStep();
        break;
    case 5:
        if (mStepFrame >= 10) {
            gSceneMemory.mCharacters[0] = mList.mResidents[mList.mSelected].mIndex;
            gSceneManager.RequestScene(0x20);
        }
        mStepFrame++;
        break;
    }
}

void AffinityScene::SetStep(int step) {
    switch (step) {
    case 0:
    case 3:
    case 5:
        mStepFrame = 0;
        mSpeechWindow.Hide();
        break;
    case 1:
    case 2:
    case 4:
        break;
    }
    mStep = step;
}

void AffinityScene::NextStep() {
    SetStep(mStep + 1);
}

void AffinityScene::Draw() {
    for (int i = 0; i < 4; i++) {
        TextButton_Draw(&mButtons[i]);
    }
    for (int i = 0; i < 2; i++) {
        TextButton_Draw(&mResultButtons[i]);
    }
    for (int i = 0; i < 2; i++) {
        Sprite_Draw(&mResultSprites[i]);
    }
    mPart.Draw();
    MessageWindow_Draw(&mWindows[0]);
    MessageWindow_Draw(&mWindows[1]);
    MessageWindow_Draw(&mWindows[2]);
    switch (mState) {
    case STATE_FADE_IN:
    case STATE_RESULT:
    case STATE_RESULT_SHOWN:
        break;
    default:
        mList.Draw();
        break;
    }
    mSpeechWindow.Draw();
}

void AffinityScene::Exit() {
    ScreenLoader_SetScrollX(&gScreenLoader, 4, 0);
    if (mSortKey != mList.mSortKey) {
        gGameData.mMiiListSortKey = mList.mSortKey;
    }
    MessageWindow_Release(&mWindows[0]);
    MessageWindow_Release(&mWindows[1]);
    MessageWindow_Release(&mWindows[2]);
    ArchiveManager_Unmount(&gArchiveManager, "SFL");
    ArchiveManager_Unmount(&gArchiveManager, "LST");
    ArchiveManager_Unmount(&gArchiveManager, "TME");
    ArchiveManager_Unmount(&gArchiveManager, "TMJ");
    ArchiveManager_Unmount(&gArchiveManager, "TMC");
    ArchiveManager_Unmount(&gArchiveManager, "CAP");
    ScreenControl_SetWindows(&gScreenControl, 0x3F00, 0);
    ScreenControl_SetBlendBrightness(&gScreenControl, 0x3F00, 0);
    ScreenControl_ClearBlend(&gScreenControl, 0x3F00);
    mPart.Exit();
}

// --- The top screen ---

void AffinityPart::MountArchives() {
    ArchiveManager_MountCompressed(&gArchiveManager, "C00", "Scn/Affn/affinity_skin_c0_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "C01", "Scn/Affn/affinity_skin_c1_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "C02", "Scn/Affn/affinity_skin_c2_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "C03", "Scn/Affn/affinity_skin_c3_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "C04", "Scn/Affn/affinity_skin_c4_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "C05", "Scn/Affn/affinity_skin_c5_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "M00", "Scn/Affn/affinity_frame_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "M01", "Scn/Affn/affinity_number_3D_LZ.bin", 0);
    ArchiveManager_MountCompressed(&gArchiveManager, "TMT", "Msg/TmdcontentsMsgJP_LZ.bin", 0);
}

void AffinityPart::Init(int *upperCharOffset, int *lowerCharOffset) {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown48 = 1;
    gScreenControl.mUnknown48Changed = TRUE;
    ModelResources_Reset(gModelResources);
    G3X_SetClearColor(GX_RGB(15, 15, 15), 0, 0x7FFF, 63, FALSE);

    for (int i = 0; i < 2; i++) {
        mModels[i].mVisible = FALSE;
    }
    mModel1C0.mVisible = FALSE;
    mModel2A0.mVisible = FALSE;
    for (int i = 0; i < 3; i++) {
        mDigitModels[i].mVisible = FALSE;
    }
    mModel620.mVisible = FALSE;
    ModelResources_BindArchive(gModelResources, 1, "M01", 0);
    mMessageFiles[0].Open("TMT:tmd_contents_msg_JP.bmg");

    for (int i = 0; i < 5; i++) {
        int plane = sAffinityTextPlanes[i];
        if (plane == 0x10) {
            mTexts[i].InitObjForMessage(&mMessageFiles[0], sAffinityTextMessages[i], &gFonts[sAffinityTextFonts[i]].mFont,
                                        0x10, *upperCharOffset, 0, 1, 0, 0, 15, NULL);
        } else {
            mTexts[i].InitObjForMessage(&mMessageFiles[0], sAffinityTextMessages[i], &gFonts[sAffinityTextFonts[i]].mFont,
                                        0x1000, *lowerCharOffset, 0, 1, 0, 0, 15, NULL);
        }
        WindowPoint position = sAffinityTextPositions[i];
        mTexts[i].ObjTextCanvas::SetPositionFromVec(position.x << FX32_SHIFT, position.y << FX32_SHIFT);
        NNSG2dFVec2 offset = Sprite::MakeVec((-mTexts[i].mCanvas.areaWidth * 4) << FX32_SHIFT,
                                            (-mTexts[i].mCanvas.areaHeight * 4) << FX32_SHIFT);
        mTexts[i].mSprite.mPosition.x += offset.x;
        mTexts[i].mSprite.mPosition.y += offset.y;
        mTexts[i].mSprite.mOverwritePalette = 0;
        mTexts[i].mHAlign = 1;
        mTexts[i].mVAlign = 1;
        if ((u32)i <= 3) {
            mTexts[i].mShadowDirections = 0xAA;
            mTexts[i].mShadowColor = 1;
        }
        mTexts[i].DrawAll();
        mTexts[i].mSprite.mVisible = FALSE;
        if (plane == 0x10) {
            *upperCharOffset += mTexts[i].GetCharCount();
        } else {
            *lowerCharOffset += mTexts[i].GetCharCount();
        }
    }

    for (int i = 0; i < 5; i++) {
        Sprite_Init(&mSprites[i], 1, sAffinitySpriteSequences[i], 0x80, 0x60, TRUE);
        mSprites[i].SetPositionFromVec(sAffinitySpritePositions[i].x << FX32_SHIFT,
                                       sAffinitySpritePositions[i].y << FX32_SHIFT);
    }
    mSprites[0].mUnknown5E = 1;
    mSprites[1].mUnknown5E = 1;
    mSprites[2].mUnknown5E = 0;
    mSprites[3].mUnknown5E = 0;
    mSprites[4].mUnknown5E = 0;
    SetMode(MODE_START);

    mCamera = &gCamera;
    mCamera->mUnknown00 = 0x281;
    mCamera->mUnknown04 = 0xFCE;
    VecFx32 &position = mCamera->mPosition;
    position.x = 0;
    position.y = 0;
    position.z = FX32_CONST(16);
    mCamera->mTarget = sAffinityCameraTarget;
    mCamera->mAngleX = 0;
    mCamera->mAngleY = 0;
    mCamera->mAngleZ = 0;

    Light *light = &gLights[0];
    Light_Reset(light);
    Light_SetDirectionByCamera(light, mCamera, sAffinityKeyLightDirection);
    light = &gLight1;
    Light_Reset(light);
    Light_SetDirectionByCamera(light, mCamera, sAffinityFillLightDirection);
}

void AffinityPart::Update() {
    switch (mMode) {
    case MODE_THINK_MEN:
    case MODE_THINK_WOMEN:
    case MODE_THINK_COUPLE:
        if (++mFrame % 3 == 0) {
            for (int i = 1; i < 3; i++) {
                Model_BindResource(&mDigitModels[i], RESOURCE_BMD0, 1, MATH_Rand16(&gRandom, 10));
            }
        }
        break;
    case MODE_RESULT_MEN_GOOD:
    case MODE_RESULT_MEN_NORMAL:
    case MODE_RESULT_MEN_BAD:
    case MODE_RESULT_WOMEN_GOOD:
    case MODE_RESULT_WOMEN_NORMAL:
    case MODE_RESULT_WOMEN_BAD:
    case MODE_RESULT_COUPLE_GOOD:
    case MODE_RESULT_COUPLE_NORMAL:
    case MODE_RESULT_COUPLE_BAD:
        if (mFrame++ > 60) {
            SetMode(MODE_RESULT_SHOWN);
        }
        break;
    }
    mCast.UpdateFaces(TRUE);
}

void AffinityPart::Draw() {
    for (int i = 0; i < 2; i++) {
        Model *model = &mModels[i];
        model->Draw();
    }
    Model *model = &mModel1C0;
    model->Draw();
    model = &mModel2A0;
    model->Draw();
    for (int i = 0; i < 3; i++) {
        Model *digit = &mDigitModels[i];
        digit->Draw();
    }
    model = &mModel620;
    model->Draw();
    mCast.DrawFaces();
    for (int i = 0; i < 5; i++) {
        mTexts[i].ObjTextCanvas::Draw();
    }
    for (int i = 0; i < 5; i++) {
        Sprite_Draw(&mSprites[i]);
    }
}

void AffinityPart::Exit() {
    for (int i = 0; i < 4; i++) {
        ModelResources_ReleaseModel(gModelResources, i);
    }
    mCast.ResetCamera();
    ArchiveManager_Unmount(&gArchiveManager, "C00");
    ArchiveManager_Unmount(&gArchiveManager, "C01");
    ArchiveManager_Unmount(&gArchiveManager, "C02");
    ArchiveManager_Unmount(&gArchiveManager, "C03");
    ArchiveManager_Unmount(&gArchiveManager, "C04");
    ArchiveManager_Unmount(&gArchiveManager, "C05");
    ArchiveManager_Unmount(&gArchiveManager, "M00");
    ArchiveManager_Unmount(&gArchiveManager, "M01");
    ArchiveManager_Unmount(&gArchiveManager, "BG0");
    ArchiveManager_Unmount(&gArchiveManager, "B00");
    ArchiveManager_Unmount(&gArchiveManager, "B01");
    ArchiveManager_Unmount(&gArchiveManager, "B02");
    ArchiveManager_Unmount(&gArchiveManager, "B03");
    ArchiveManager_Unmount(&gArchiveManager, "TMT");
}

void AffinityPart::QueueSkinPalette(Model *model, int skin, int offset) {
    const void *palette = ArchiveManager_GetFileByName(&gArchiveManager, sAffinitySkinPaletteFiles[skin]);
    Model_QueuePalette(model, palette, offset, 32);
}

void AffinityPart::SetFirst(SavedCharacter *character, BOOL invalid) {
    mFirst = character->mIndex;
    mFirstSex = MiiData_GetSex(character);
    if (mFirstSex == 0) {
        mCast.mChosen[0] = mFirst;
        mCast.ReadCharacters();
        if (invalid) {
            mCast.mFaces[0].SetFace(4);
        } else {
            mCast.mFaces[0].SetFace(1);
        }
        SetMode(MODE_FIRST_MAN);
    } else {
        mCast.mChosen[1] = mFirst;
        mCast.ReadCharacters();
        if (invalid) {
            FaceCast *cast = &mCast;
            cast->mFaces[1].SetFace(4);
        } else {
            FaceCast *cast = &mCast;
            cast->mFaces[1].SetFace(1);
        }
        SetMode(MODE_FIRST_WOMAN);
    }
}

void AffinityPart::SetSecond(SavedCharacter *character, BOOL invalid) {
    mSecond = character->mIndex;
    mSecondSex = MiiData_GetSex(character);
    if (mFirstSex == 1) {
        mCast.mChosen[0] = mSecond;
        mCast.ReadCharacters();
        if (invalid) {
            mCast.mFaces[0].SetFace(4);
        } else {
            mCast.mFaces[0].SetFace(1);
        }
        if (MiiData_GetSex(character) == 0) {
            SetMode(MODE_COUPLE);
        } else {
            SetMode(MODE_WOMEN);
        }
    } else {
        mCast.mChosen[1] = mSecond;
        mCast.ReadCharacters();
        if (invalid) {
            FaceCast *cast = &mCast;
            cast->mFaces[1].SetFace(4);
        } else {
            FaceCast *cast = &mCast;
            cast->mFaces[1].SetFace(1);
        }
        if (MiiData_GetSex(character) == 0) {
            SetMode(MODE_MEN);
        } else {
            SetMode(MODE_COUPLE);
        }
    }
}

void AffinityPart::StartThinking() {
    switch (mMode) {
    case MODE_MEN:
        SetMode(MODE_THINK_MEN);
        break;
    case MODE_WOMEN:
        SetMode(MODE_THINK_WOMEN);
        break;
    case MODE_COUPLE:
        SetMode(MODE_THINK_COUPLE);
        break;
    }
}

void AffinityPart::ShowResult() {
    if (mMode == MODE_THINK_MEN || mMode == MODE_THINK_WOMEN) {
        int firstCycle = mCast.mFaces[0].GetBirthDayCycle() / 2;
        u32 firstYear = mCast.mFaces[0].mBirthYear;
        int firstGroup = sBirthCycleAffinityGroups[firstCycle];
        int firstMonth = mCast.mFaces[0].GetParameter(PARAM_BIRTH_MONTH);
        int firstDay = mCast.mFaces[0].GetParameter(PARAM_BIRTH_DAY);
        FaceCast *cast = &mCast;
        SavedCharacter *second = &cast->mFaces[1];
        int secondCycle = second->GetBirthDayCycle() / 2;
        int secondGroup = sBirthCycleAffinityGroups[secondCycle];
        u32 secondYear = second->mBirthYear;
        int secondMonth = second->GetParameter(PARAM_BIRTH_MONTH);
        int secondDay = second->GetParameter(PARAM_BIRTH_DAY);
        int adjustment = (firstCycle + secondCycle + 2) % 9 - 4;

        int order;
        if (adjustment > 0) {
            order = 0;
        } else if (firstYear < secondYear) {
            order = 1;
        } else if (firstMonth > secondMonth) {
            order = 0;
        } else if (firstMonth < secondMonth) {
            order = 1;
        } else if (firstDay > secondDay) {
            order = 0;
        } else if (firstDay < secondDay) {
            order = 1;
        } else {
            order = 2;
        }

        switch (order) {
        case 0: {
            int firstScore = sFriendAffinityScores[firstGroup][secondGroup];
            int score = adjustment + firstScore;
            if (score > 100) {
                score = 100;
            } else if (score < 0) {
                score = 0;
            }
            int secondScore = sFriendAffinityScores[secondGroup][firstGroup];
            mAffinity = score;
            mSwapResultNames = (u32)firstScore > (u32)secondScore;
            int difference = firstScore - secondScore;
            mScoreDifferenceGroup = (difference < 0 ? -difference : difference) / 20;
            break;
        }
        case 1: {
            int secondScore = sFriendAffinityScores[secondGroup][firstGroup];
            int score = adjustment + secondScore;
            if (score > 100) {
                score = 100;
            } else if (score < 0) {
                score = 0;
            }
            int firstScore = sFriendAffinityScores[firstGroup][secondGroup];
            mAffinity = score;
            mSwapResultNames = (u32)firstScore >= (u32)secondScore;
            int difference = firstScore - secondScore;
            mScoreDifferenceGroup = (difference < 0 ? -difference : difference) / 20;
            break;
        }
        case 2: {
            int score = adjustment + (sFriendAffinityScores[firstGroup][secondGroup] +
                                      sFriendAffinityScores[secondGroup][firstGroup]) / 2;
            if (score > 100) {
                score = 100;
            } else if (score < 0) {
                score = 0;
            }
            mAffinity = score;
            mSwapResultNames = FALSE;
            mScoreDifferenceGroup = 0;
            break;
        }
        }

        switch (mMode) {
        case MODE_THINK_MEN:
            if (mAffinity >= 66) {
                SetMode(MODE_RESULT_MEN_GOOD);
            } else if (mAffinity >= 33) {
                SetMode(MODE_RESULT_MEN_NORMAL);
            } else {
                SetMode(MODE_RESULT_MEN_BAD);
            }
            break;
        case MODE_THINK_WOMEN:
            if (mAffinity >= 66) {
                SetMode(MODE_RESULT_WOMEN_GOOD);
            } else if (mAffinity >= 33) {
                SetMode(MODE_RESULT_WOMEN_NORMAL);
            } else {
                SetMode(MODE_RESULT_WOMEN_BAD);
            }
            break;
        }
        RecordPair();
    } else if (mMode == MODE_THINK_COUPLE) {
        int firstCycle = mCast.mFaces[0].GetBirthDayCycle() / 2;
        int firstGroup = sBirthCycleAffinityGroups[firstCycle];
        FaceCast *cast = &mCast;
        int secondCycle = cast->mFaces[1].GetBirthDayCycle() / 2;
        int secondGroup = sBirthCycleAffinityGroups[secondCycle];
        int adjustment = (firstCycle + secondCycle + 2) % 9 - 4;
        int secondScore = sCoupleAffinityScores[secondGroup][firstGroup];
        int score = adjustment + secondScore;
        if (score > 100) {
            score = 100;
        } else if (score < 0) {
            score = 0;
        }
        int firstScore = sCoupleAffinityScores[firstGroup][secondGroup];
        mAffinity = score;
        mSwapResultNames = (u32)firstScore >= (u32)secondScore;
        int difference = firstScore - secondScore;
        mScoreDifferenceGroup = (difference < 0 ? -difference : difference) / 20;

        if (mAffinity >= 66) {
            SetMode(MODE_RESULT_COUPLE_GOOD);
        } else if (mAffinity >= 33) {
            SetMode(MODE_RESULT_COUPLE_NORMAL);
        } else {
            SetMode(MODE_RESULT_COUPLE_BAD);
        }
        RecordCouple();
    }
}

template <bool couple>
static inline AffinityPair ReadAffinity(int index) {
    if (couple) {
        return reinterpret_cast<GameDataPairs *>(&gGameData)->mCouplePairs[index];
    }
    return reinterpret_cast<GameDataPairs *>(&gGameData)->mFriendPairs[index];
}

template <bool couple>
static inline void WriteAffinity(int index, AffinityPair pair) {
    if (couple) {
        reinterpret_cast<GameDataPairs *>(&gGameData)->mCouplePairs[index] = pair;
    } else {
        reinterpret_cast<GameDataPairs *>(&gGameData)->mFriendPairs[index] = pair;
    }
}

void AffinityPart::RecordPair() {
    AffinityPair pairs[100];
    for (int i = 0; i < 100; i++) {
        pairs[i] = ReadAffinity<false>(i);
    }

    AffinityPair result;
    result.mCharacters[0] = mFirst;
    result.mCharacters[1] = mSecond;
    result.mScore = mAffinity;
    int previous = -1;
    for (int i = 0; i < 100; i++) {
        if ((pairs[i].mCharacters[0] == result.mCharacters[0] && pairs[i].mCharacters[1] == result.mCharacters[1]) ||
            (pairs[i].mCharacters[0] == result.mCharacters[1] && pairs[i].mCharacters[1] == result.mCharacters[0])) {
            previous = i;
            break;
        }
    }
    if (previous != -1) {
        for (int i = previous; i < 99; i++) {
            pairs[i] = pairs[i + 1];
        }
        pairs[99].mScore = -1;
        pairs[99].mCharacters[0] = 0;
        pairs[99].mCharacters[1] = 0;
    }

    BOOL inserted = FALSE;
    int next = 0;
    for (int i = 0; i < 100; i++) {
        if (!inserted && pairs[next].mScore < result.mScore) {
            WriteAffinity<false>(i, result);
            inserted = TRUE;
        } else {
            WriteAffinity<false>(i, pairs[next]);
            next++;
        }
    }
}

void AffinityPart::RecordCouple() {
    AffinityPair pairs[100];
    for (int i = 0; i < 100; i++) {
        pairs[i] = ReadAffinity<true>(i);
    }

    AffinityPair result;
    result.mCharacters[0] = mFirst;
    result.mCharacters[1] = mSecond;
    result.mScore = mAffinity;
    int previous = -1;
    for (int i = 0; i < 100; i++) {
        if ((pairs[i].mCharacters[0] == result.mCharacters[0] && pairs[i].mCharacters[1] == result.mCharacters[1]) ||
            (pairs[i].mCharacters[0] == result.mCharacters[1] && pairs[i].mCharacters[1] == result.mCharacters[0])) {
            previous = i;
            break;
        }
    }
    if (previous != -1) {
        for (int i = previous; i < 99; i++) {
            pairs[i] = pairs[i + 1];
        }
        pairs[99].mScore = -1;
        pairs[99].mCharacters[0] = 0;
        pairs[99].mCharacters[1] = 0;
    }

    BOOL inserted = FALSE;
    int next = 0;
    for (int i = 0; i < 100; i++) {
        if (!inserted && pairs[next].mScore < result.mScore) {
            WriteAffinity<true>(i, result);
            inserted = TRUE;
        } else {
            WriteAffinity<true>(i, pairs[next]);
            next++;
        }
    }
}
