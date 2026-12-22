#include "WriteSongScene.h"
#include "../../scene/SceneHelpers.h"
#include "MainHeap.h"
#include "MainProgram.h"

#include <wchar.h>

#include "text/TextUtil.h"

extern "C" {
extern const char gStr_WLS_ov092[];
extern const char gStr_Msg_TmdSongMsgJP_LZ_bin_ov092[];
extern const char gStr_WLI_ov092[];
extern const char gStr_Msg_TmdItemMsgJP_LZ_bin_ov092[];
extern const char gStr_WLS_ov092_2[];
extern const char gStr_WLI_ov092_2[];
extern const char gStr_WLS_tmd_song_msg_JP_bmg_ov092[];
extern const char gStr_WLI_tmd_item_msg_JP_bmg_ov092[];
extern const char gStr_MLT_ov092[];
extern const char gStr_Scn_List_List_WriteSongList_LZ_bin[];
extern const char gStr_MLT_ov092_2[];
}

// --- The words ---

void LyricWord::Clear() {
    mSyllables = 0;
    mKind = 0;
    mId = 0;
    MI_CpuClear16(mText, sizeof(mText));
    MI_CpuClear16(mReading, sizeof(mReading));
}

// A word from a text, read as the speech engine reads it; FALSE when it is empty or longer than nine characters, or
// its reading is, or it has fewer than two or more than six syllables
BOOL LyricWord::SetFromText(u16 id, u8 kind, u16 source, const wchar_t *text) {
    wchar_t reading[128];
    MI_CpuClear16(reading, sizeof(reading));
    wcsncpy(reading, text, 9);
    MakeSpeechTextInPlace(reading, sizeof(reading));
    RemoveSpeechSymbols(reading);
    u32 length = wcslen(text);
    u32 readingLength = wcslen(reading);
    int syllables = (u8)CountSyllables(reading);
    if (length != 0 && length <= 9 && readingLength != 0 && readingLength <= 9 && syllables >= 2 && syllables <= 6) {
        mId = id;
        mKind = kind;
        mSource = source;
        wcsncpy(mText, text, 9);
        wcsncpy(mReading, reading, 9);
        mSyllables = syllables;
        UpdateShown();
        return TRUE;
    }
    return FALSE;
}

// The same with the reading given
BOOL LyricWord::SetFromTexts(u16 id, u8 kind, u16 source, const wchar_t *text, wchar_t *reading) {
    RemoveSpeechSymbols(reading);
    u32 length = wcslen(text);
    u32 readingLength = wcslen(reading);
    int syllables = (u8)CountSyllables(reading);
    if (length != 0 && length <= 9 && readingLength != 0 && readingLength <= 9 && syllables >= 2 && syllables <= 6) {
        mId = id;
        mKind = kind;
        mSource = source;
        wcsncpy(mText, text, 9);
        wcsncpy(mReading, reading, 9);
        mSyllables = syllables;
        UpdateShown();
        return TRUE;
    }
    return FALSE;
}

void LyricWord::UpdateShown() {
    mShowReading = FALSE;
    if (mKind != LYRIC_WORD_ITEM) {
        return;
    }
    mShowReading = TRUE;
    if (mSource == 0xEC || mSource == 0xEE || mSource == 0xF1) {
        mShowReading = FALSE;
    }
}

const wchar_t *LyricWord::GetShownText() {
    switch (mShowReading) {
    case 0:
        return mText;
    case 1:
        return mReading;
    }
    return NULL;
}

LyricWord &LyricWord::operator=(const LyricWord &other) {
    mId = other.mId;
    mSyllables = other.mSyllables;
    mKind = other.mKind;
    mSource = other.mSource;
    mShowReading = other.mShowReading;
    MI_CpuClear16(mText, sizeof(mText));
    MI_CpuClear16(mReading, sizeof(mReading));
    wcsncpy(mText, other.mText, 9);
    wcsncpy(mReading, other.mReading, 9);
    return *this;
}

// --- The list ---

void LyricWordList::MountArchives() {
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_WLS_ov092, gStr_Msg_TmdSongMsgJP_LZ_bin_ov092, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_WLI_ov092, gStr_Msg_TmdItemMsgJP_LZ_bin_ov092, 0);
}

void LyricWordList::Init(LyricWordPanel *panel, LyricWordTabs *tabs) {
    mPanel = panel;
    mTabs = tabs;
    for (int i = 0; i < LYRIC_LIST_SIZE; i++) {
        mEntries[i].Clear();
    }
}

void LyricWordList::Update() {
    mChanged = FALSE;
    if (mTabs->Update()) {
        int group = mTabs->mSelected;
        mGroup = group;
        mPanel->SetEntries(&mShown[mGroupStarts[group]], mGroupCounts[group]);
        mChanged = TRUE;
        mSelected = -1;
    }
    mPanel->Update();
    if (mPanel->mTouched && mPanel->mSelected != -1) {
        mChanged = TRUE;
        int start = mGroupStarts[mGroup];
        mSelected = start + mPanel->mSelected;
    }
}

void LyricWordList::Draw() {
    mPanel->Draw();
    mTabs->Draw();
}

void LyricWordList::UnmountArchives() {
    ArchiveManager_Unmount(&gArchiveManager, gStr_WLS_ov092_2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_WLI_ov092_2);
}

#define SORT_BUFFER_SIZE 200

void LyricWordList::Load() {
    u32 buffer[SORT_BUFFER_SIZE];
    mCount = 0;
    AddSongWords();
    AddCharacterNames();
    AddItems();
    OS_GetVBlankCount();
    MATH_QSort(mEntries, mCount, sizeof(LyricWord), (MATHCompareFunc)Compare, buffer);
    OS_GetVBlankCount();
    // The words that start with no kana (group 10) sort before the kana: move them after
    int otherStart = -1;
    int otherCount = 0;
    int kanaStart = -1;
    int kanaCount = 0;
    for (int i = 0; i < mCount; i++) {
        int initial = CharacterSort::GetNameInitialGroup(mEntries[i].GetShownText());
        if (initial == 10) {
            if (otherStart == -1) {
                otherStart = i;
            }
            otherCount++;
        } else if (initial >= 0 && initial <= 9) {
            kanaCount++;
            if (kanaStart == -1) {
                kanaStart = i;
            }
        }
    }
    if (otherCount != 0 && kanaCount != 0) {
        SwapRuns(otherStart, otherCount, kanaStart, kanaCount);
    }
    OS_GetVBlankCount();
}

void LyricWordList::AddSongWords() {
    MessageFile file;
    file.Open(gStr_WLS_tmd_song_msg_JP_bmg_ov092);
    for (int i = 0; i < 0x40F; i++) {
        if (mCount >= LYRIC_LIST_SIZE) {
            break;
        }
        wchar_t text[10];
        wchar_t reading[10];
        MI_CpuClear16(text, sizeof(text));
        MI_CpuClear16(reading, sizeof(reading));
        int message = i + 0x58;
        wcsncpy(text, file.GetText(message), 9);
        wcsncpy(reading, file.GetText(i + 0x467), 9);
        if (mEntries[mCount].SetFromTexts(mCount, LYRIC_WORD_SONG, message, text, reading)) {
            mCount++;
        }
    }
}

void LyricWordList::AddCharacterNames() {
    for (u16 i = 0; i < 100; i++) {
        if (!GameData_CharacterExists(&gGameData, i)) {
            continue;
        }
        if (mCount >= LYRIC_LIST_SIZE - 3) {
            return;
        }
        SavedCharacter character;
        GameData_ReadCharacter(&gGameData, i, &character);
        character.mIndex = i;
        wchar_t name[11];
        MiiData_GetName(&character, name);
        if (mEntries[mCount].SetFromText(mCount, LYRIC_WORD_MII_NAME, i, name)) {
            mCount++;
        }
        if (mEntries[mCount].SetFromText(mCount, LYRIC_WORD_FAMILY_NAME, i, character.mFamilyName)) {
            mCount++;
        }
        if (mEntries[mCount].SetFromText(mCount, LYRIC_WORD_NAME, i, character.mName)) {
            mCount++;
        }
        if (mEntries[mCount].SetFromText(mCount, LYRIC_WORD_MOTTO, i, character.mMotto)) {
            mCount++;
        }
    }
}

void LyricWordList::AddItems() {
    Inventory inventory;
    Item *items[INVENTORY_SIZE];
    MessageFile file;
    int count;
    inventory.Load();
    inventory.GetListed(items, &count);
    file.Open(gStr_WLI_tmd_item_msg_JP_bmg_ov092);
    for (int i = 0; i < count; i++) {
        if (mCount >= LYRIC_LIST_SIZE) {
            break;
        }
        wchar_t text[10];
        wchar_t reading[10];
        MI_CpuClear16(text, sizeof(text));
        MI_CpuClear16(reading, sizeof(reading));
        wcsncpy(text, file.GetText(items[i]->mId), 9);
        wcsncpy(reading, file.GetText(items[i]->mId + 0xFF), 9);
        if (mEntries[mCount].SetFromTexts(mCount, LYRIC_WORD_ITEM, items[i]->mId, text, reading)) {
            mCount++;
        }
    }
}

// Exchanges two runs of the list, the first run followed by the second, by following each entry's cycle of moves
void LyricWordList::SwapRuns(int first, int firstCount, int second, int secondCount) {
    s16 target[LYRIC_LIST_SIZE];
    u8 moved[LYRIC_LIST_SIZE];
    for (int i = 0; i < LYRIC_LIST_SIZE; i++) {
        target[i] = -1;
        moved[i] = FALSE;
    }
    int firstEnd = first + firstCount;
    for (int i = first; i < firstEnd; i++) {
        target[i] = i + secondCount;
    }
    for (int i = second; i < second + secondCount; i++) {
        target[i] = first + (i - second);
    }
    LyricWord held[2];
    int h = 0;
    for (; first < firstEnd; first++) {
        int i = first;
        while (!moved[i]) {
            int to = target[i];
            held[h] = mEntries[to];
            mEntries[to] = mEntries[i];
            moved[i] = TRUE;
            i = to;
            h ^= 1;
            while (!moved[i]) {
                to = target[i];
                held[h] = mEntries[to];
                mEntries[to] = held[h ^ 1];
                moved[i] = TRUE;
                i = to;
                h ^= 1;
            }
        }
    }
}

// Keeps the words of a syllable count, and groups them by their initial
void LyricWordList::Filter(int syllables) {
    mShownCount = 0;
    for (int i = 0; i < mCount; i++) {
        if (syllables == mEntries[i].mSyllables) {
            mShown[mShownCount] = &mEntries[i];
            mShownCount++;
        }
    }
    for (int i = 0; i < LYRIC_LIST_GROUPS; i++) {
        mGroupCounts[i] = 0;
        mGroupStarts[i] = 0;
    }
    int group = 0;
    for (int i = 0; i < mShownCount; i++) {
        int key = CharacterSort::GetNameInitialGroup(mShown[i]->GetShownText());
        while (group < key) {
            group++;
            mGroupStarts[group] = i;
        }
        mGroupCounts[group]++;
    }
    mGroupCounts[10] += mGroupCounts[11];
    mGroupCounts[10] += mGroupCounts[12];
}

void LyricWordList::ShowFirstGroup() {
    int selected = mSelected;
    mGroup = 0;
    mPanel->SetEntries(&mShown[mGroupStarts[0]], mGroupCounts[0]);
    mTabs->Select(0);
    if (mGroupCounts[mGroup] != 0) {
        mSelected = mGroupStarts[mGroup];
        if (selected != mSelected) {
            mChanged = TRUE;
        }
    }
}

int LyricWordList::Compare(const LyricWord *a, const LyricWord *b) {
    wchar_t textA[10];
    wchar_t textB[10];
    MI_CpuClear16(textA, sizeof(textA));
    MI_CpuClear16(textB, sizeof(textB));
    wcscpy(textA, ((LyricWord *)a)->GetShownText());
    wcscpy(textB, ((LyricWord *)b)->GetShownText());
    return CharacterSort::CompareStrings(textA, textB);
}

// --- The panel ---

void LyricWordPanel::Init() {
    mScrolling = SCROLLING_NONE;
    mEntries = NULL;
    mEntryCount = 0;
    mTouched = FALSE;
    mSelectedButton = -1;
    mSelected = -1;
    mTouchable = FALSE;
    mScrollPosition = 0;
    mBgPlane = 0x100;
    mBgOffset = 0;
    mRect.x = 4;
    mRect.y = 0x26;
    mRect.width = 0xE5;
    mRect.height = 0x78;
}

void LyricWordPanel::SetBackground(int plane, int offset) {
    mBgPlane = plane;
    mBgOffset = offset;
}

void LyricWordPanel::InitButtons(int resource, u16 sequence, u16 pressedSequence, int *charOffset) {
    for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
        mTextDirty[i] = TRUE;
        mButtonEntries[i] = -1;
        Sprite_Init(&mButtons[i], resource, sequence, 0x80, 0x60, TRUE);
        SpriteButton_SetKind(&mButtons[i], 3);
        SpriteButton_SetSequences(&mButtons[i], sequence, pressedSequence);
        mButtons[i].SetPosition(FxVec2(0x77 << FX32_SHIFT, (i + 0x43) << FX32_SHIFT));
        SpriteButton_SetTouchRect(&mButtons[i], 0xE4, 0x12);
        SpriteButton_Reset(&mButtons[i]);
        mButtons[i].mOverwritePalette = 3;
        mButtons[i].mVisible = FALSE;
        mButtons[i].mSounds.mSounds[0] = 0;
        mTexts[i].Init(0x1000, 0x14, 2, *charOffset, 0, 1, 0, 0, mTextBuffers[i]);
        mTexts[i].SetPositionFromVec(0xD << FX32_SHIFT, (i * 20 + 0x29) << FX32_SHIFT);
        mTexts[i].mColor = 8;
        mTexts[i].mSprite.mOverwritePalette = 3;
        *charOffset += mTexts[i].GetCharCount();
    }
    TouchScrollArea_Init(&mTouchArea, mRect);
    mTouchArea.mUnknown44 = TRUE;
}

void LyricWordPanel::InitUpButton(int resource, u16 sequence, u16 pressedSequence) {
    Sprite_Init(&mUpButton, resource, sequence, 0x80, 0x60, TRUE);
    SpriteButton_SetKind(&mUpButton, 1);
    SpriteButton_SetSequences(&mUpButton, sequence, pressedSequence);
    mUpButton.SetPosition(FxVec2(0xF4 << FX32_SHIFT, 0x2C << FX32_SHIFT));
    SpriteButton_SetTouchRect(&mUpButton, 0xE, 0xC);
    SpriteButton_Reset(&mUpButton);
    mUpButton.mOverwritePalette = 2;
}

void LyricWordPanel::InitDownButton(int resource, u16 sequence, u16 pressedSequence) {
    Sprite_Init(&mDownButton, resource, sequence, 0x80, 0x60, TRUE);
    SpriteButton_SetKind(&mDownButton, 1);
    SpriteButton_SetSequences(&mDownButton, sequence, pressedSequence);
    mDownButton.SetPosition(FxVec2(0xF4 << FX32_SHIFT, 0x96 << FX32_SHIFT));
    SpriteButton_SetTouchRect(&mDownButton, 0xE, 0xC);
    SpriteButton_Reset(&mDownButton);
    mDownButton.mOverwritePalette = 2;
}

void LyricWordPanel::InitScrollBar(int resource, int sequence, int knobSequence) {
    Sprite_Init(&mScrollBar, resource, sequence, 0x80, 0x60, TRUE);
    ScrollBar_Init(&mScrollBar, 0x61, 0x4A, 2, -8, -8, 0x10, 0x10);
    mScrollBar.SetPosition(FxVec2(0xF4 << FX32_SHIFT, 0x61 << FX32_SHIFT));
    func_02032aa4(&mScrollBar, sequence, knobSequence);
    mScrollBar.mOverwritePalette = 2;
    mScrollBar.mUnknownE0 = TRUE;
    mScrollBar.mUnknown124 = TRUE;
    func_02032ac0(&mScrollBar, 4, 5);
}

void LyricWordPanel::SetUpScrollBar(int a, int b, int c) {
    func_02032acc(&mScrollBar, a, b, c);
    func_02032f60(&mTouchArea, a, c);
}

void LyricWordPanel::Update() {
    BOOL moved;
    BOOL changed;
    mTouched = changed = moved = FALSE;
    BOOL up = SpriteButton_Update(&mUpButton);
    BOOL down = SpriteButton_Update(&mDownButton);
    int max = (mEntryCount - LYRIC_LIST_PAGE) * 20;
    if (max < 0) {
        max = 0;
    }
    switch (mScrolling) {
    case SCROLLING_NONE:
        ScrollBar_Update(&mScrollBar);
        TouchScrollArea_Update(&mTouchArea, mScrollPosition, 0, max);
        if (mScrollBar.mDragging) {
            mScrollPosition = ScrollBar_GetPosition(&mScrollBar, 0, max);
            changed = TRUE;
        } else if (mScrollBar.mReleased) {
            int position = ScrollBar_GetPosition(&mScrollBar, 0, max);
            moved = TRUE;
            mScrollPosition = (position + 10) / 20 * 20;
            changed = moved;
        } else if (mTouchArea.mDragging) {
            moved = TRUE;
            changed = TRUE;
            mScrollPosition = mTouchArea.mScroll;
        } else if (mTouchArea.mReleased) {
            moved = TRUE;
            mScrollPosition = (mTouchArea.mScroll + 10) / 20 * 20;
            changed = moved;
        } else if (up && mEntryCount > LYRIC_LIST_PAGE && GetScroll() > 0) {
            mScrolling = SCROLLING_UP;
            gSoundManager.StartSeqArc(1, 1, 8);
        } else if (down && CanScrollDown()) {
            mScrolling = SCROLLING_DOWN;
            gSoundManager.StartSeqArc(1, 1, 9);
        } else if (gTouchInput.mTp.touch && ScreenRect_Contains(&mRect, &gTouchInput.mPoint) && mTouchable) {
            for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
                if (SpriteButton_Update(&mButtons[i])) {
                    if (mSelectedButton != -1 && mSelectedButton != i) {
                        SpriteButton_SetSelected(&mButtons[mSelectedButton], FALSE);
                    }
                    mSelectedButton = i;
                    mSelected = GetButtonEntry(i);
                    mTouched = TRUE;
                }
            }
        }
        break;
    case SCROLLING_UP:
        mScrollPosition -= 4;
        if (mScrollPosition % 20 == 0) {
            if (up && mEntryCount > LYRIC_LIST_PAGE && GetScroll() > 0) {
                gSoundManager.StartSeqArc(1, 1, 8);
            } else {
                mScrolling = SCROLLING_NONE;
            }
        }
        moved = TRUE;
        changed = TRUE;
        break;
    case SCROLLING_DOWN:
        mScrollPosition += 4;
        if (mScrollPosition % 20 == 0) {
            if (down && CanScrollDown()) {
                gSoundManager.StartSeqArc(1, 1, 9);
            } else {
                mScrolling = SCROLLING_NONE;
            }
        }
        moved = TRUE;
        changed = TRUE;
        break;
    }
    if (moved) {
        ScrollBar_SetPosition(&mScrollBar, 0, max, mScrollPosition);
    }
    if (changed) {
        SetScroll(mScrollPosition);
        ShowEntries();
        PlaceButtons();
    }
}

void LyricWordPanel::Draw() {
    SpriteButton_Draw(&mUpButton);
    SpriteButton_Draw(&mDownButton);
    Sprite_Draw(&mScrollBar);
    for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
        mTexts[i].Draw();
        SpriteButton_Draw(&mButtons[i]);
    }
}

// Puts each button and its text at its row
void LyricWordPanel::PlaceButtons() {
    for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
        int y = GetButtonEntry(i) * 20 - mScrollPosition;
        mButtons[i].SetPosition(FxVec2(0x77 << FX32_SHIFT, (y + 0x2F) << FX32_SHIFT));
        mTexts[i].SetPositionFromVec(0xD << FX32_SHIFT, (y + 0x29) << FX32_SHIFT);
    }
    ScreenLoader_SetScrollY(&gScreenLoader, mBgPlane, mScrollPosition % 20 - mBgOffset);
}

// Writes the texts of the buttons whose word changed
void LyricWordPanel::ShowEntries() {
    for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
        if (!mTextDirty[i]) {
            continue;
        }
        int entry = GetButtonEntry(i);
        if (mButtonEntries[i] != -1) {
            mButtons[i].mVisible = TRUE;
            if (entry == mSelected) {
                mSelectedButton = i;
                SpriteButton_SetSelected(&mButtons[i], TRUE);
            } else {
                SpriteButton_SetSelected(&mButtons[i], FALSE);
            }
            wchar_t text[10];
            MI_CpuClear16(text, sizeof(text));
            wcsncpy(text, mEntries[entry]->mText, 9);
            NNS_G2dCharCanvasClear(&mTexts[i].mCanvas, 0);
            mTexts[i].SetText((const NNSG2dChar *)text);
            mTexts[i].Redraw();
            mTexts[i].Transfer();
        } else {
            NNS_G2dCharCanvasClear(&mTexts[i].mCanvas, 0);
            mTexts[i].Transfer();
            mButtons[i].mVisible = FALSE;
        }
        mTextDirty[i] = FALSE;
    }
}

// Marks every button's text to be written again
void LyricWordPanel::RefreshEntries() {
    for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
        mTextDirty[i] = TRUE;
        int entry = GetButtonEntry(i);
        if (entry >= 0 && entry < mEntryCount) {
            mButtonEntries[i] = mEntries[entry]->mId;
        } else {
            mButtonEntries[i] = -1;
        }
    }
}

// Scrolls to a position and marks the buttons whose word changes
void LyricWordPanel::SetScroll(int position) {
    mScrollPosition = position;
    for (int i = 0; i < LYRIC_LIST_BUTTONS; i++) {
        int entry = GetButtonEntry(i);
        if (entry >= 0 && entry < mEntryCount) {
            if (mButtonEntries[i] != mEntries[entry]->mId) {
                mTextDirty[i] = TRUE;
                mButtonEntries[i] = mEntries[entry]->mId;
            }
        } else if (mButtonEntries[i] != -1) {
            mTextDirty[i] = TRUE;
            mButtonEntries[i] = -1;
        }
    }
}

void LyricWordPanel::SetEntries(LyricWord **entries, int count) {
    mScrolling = SCROLLING_NONE;
    mSelectedButton = -1;
    mSelected = -1;
    mTouched = FALSE;
    mScrollPosition = 0;
    if (count != 0) {
        mEntries = entries;
        mEntryCount = count;
    } else {
        mEntries = NULL;
        mEntryCount = 0;
    }
    if (mEntryCount <= LYRIC_LIST_PAGE) {
        mUpButton.mVisible = FALSE;
        mDownButton.mVisible = FALSE;
        mScrollBar.mVisible = FALSE;
    } else {
        mUpButton.mVisible = TRUE;
        mDownButton.mVisible = TRUE;
        mScrollBar.mVisible = TRUE;
        ScrollBar_SetPosition(&mScrollBar, 0, (mEntryCount - LYRIC_LIST_PAGE) * 20, 0);
    }
    RefreshEntries();
    ShowEntries();
    PlaceButtons();
}

// --- The tabs ---

void LyricWordTabs::Init(int unknown) {
    mUnknown000 = unknown;
    mButtonCount = 0;
    mUnknown008 = 0;
}

void LyricWordTabs::AddButton(int resource, u16 sequence, u16 pressedSequence, WindowPoint position, WindowPoint size) {
    Sprite_Init(&mButtons[mButtonCount], resource, sequence, 0x80, 0x60, TRUE);
    SpriteButton_SetKind(&mButtons[mButtonCount], 3);
    SpriteButton_SetSequences(&mButtons[mButtonCount], sequence, pressedSequence);
    mButtons[mButtonCount].SetPositionFromVec(position.x << FX32_SHIFT, position.y << FX32_SHIFT);
    SpriteButton_SetTouchRect(&mButtons[mButtonCount], size.x, size.y);
    SpriteButton_Reset(&mButtons[mButtonCount]);
    mButtons[mButtonCount].mUnknown5E = 2;
    mButtons[mButtonCount].mVisible = TRUE;
    mButtons[mButtonCount].mSounds.mSounds[0] = 3;
    mButtonCount++;
}

void LyricWordTabs::Reset() {
    mSelected = 0;
    SpriteButton_SetSelected(&mButtons[0], TRUE);
    mButtons[0].mUnknown5E = 1;
}

BOOL LyricWordTabs::Update() {
    for (int i = 0; i < mButtonCount; i++) {
        if (SpriteButton_Update(&mButtons[i])) {
            SpriteButton_SetSelected(&mButtons[mSelected], FALSE);
            mButtons[mSelected].mUnknown5E = 2;
            mSelected = i;
            SpriteButton_SetSelected(&mButtons[mSelected], TRUE);
            mButtons[mSelected].mUnknown5E = 1;
            return TRUE;
        }
    }
    return FALSE;
}

void LyricWordTabs::Draw() {
    for (int i = 0; i < mButtonCount; i++) {
        SpriteButton_Draw(&mButtons[i]);
    }
}

void LyricWordTabs::Select(int button) {
    if (button >= mButtonCount) {
        return;
    }
    SpriteButton_SetSelected(&mButtons[mSelected], FALSE);
    mButtons[mSelected].mUnknown5E = 2;
    mSelected = button;
    SpriteButton_SetSelected(&mButtons[mSelected], TRUE);
    mButtons[mSelected].mUnknown5E = 1;
}

// --- Song preview and word selection ---

extern "C" {
extern const char *sPreviewItemArchiveNames[];
extern const u16 sDefaultSongTitleMessages[];
extern const u16 sSongLightColors[][2];
extern const u32 sSongVoiceParam3[];
extern const SongSlotTable gSongSlotTables[];
extern const u16 gFallbackSongWordValues[];
extern const u8 gSongWordGroups[][8][0x1C];
extern Light gLight2;
extern MATHRandContext16 gRandom;
int GameData_CountUsedSongs(GameData *game);
u8 GameData_FindFreeSong(GameData *game);
}

void WriteSongModel::Draw() {
    mCharacters[0].Draw();
    mItemModels[0].Draw();
    AnimModel::Draw();
}

void LyricPicker::MountArchives() {
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_MLT_ov092, gStr_Scn_List_List_WriteSongList_LZ_bin, 0);
    mList.MountArchives();
}

void LyricPicker::Filter(int syllables) {
    mList.Filter(syllables);
    mList.ShowFirstGroup();
    mSelected = NULL;
}

void LyricPicker::Draw() {
    mList.Draw();
}

void LyricPicker::UnmountArchives() {
    ArchiveManager_Unmount(&gArchiveManager, gStr_MLT_ov092_2);
    mList.UnmountArchives();
}

void WriteSongModel::Update() {}
void WriteSongPart::StartLoading() {}
void WriteSongPart::Exit() {}

// --- Song editing ---

void WriteSongPart::Init(Character *character, SongPreview *preview, WriteSongModel *model, MessageFile *messages,
                         MessageFile *file) {
    mCharacter = character;
    mPreview = preview;
    mSongModel = model;
    mFile = file;
    mText0040.mMessageFile = messages;
    mText0630.mMessageFile = messages;
    mTtsPlayer.InitEngine();
}

void WriteSongPart::SelectSlot(int slot) {
    mSlot = slot;
    mVoiceParam3 = sSongVoiceParam3[mSlot];
    mPartCount = 8;
    mUnknown15770 = 0;
    mUnknown15774 = 0;
    mUnknown15778 = TRUE;
}

void WriteSongPart::SetDefaultWords(int slot) {
    for (int i = 0; i < 8; i++) {
        const SongPart &part = gSongSlotTables[slot].mParts[i];
        for (int j = 0; j < part.mLength; j++) {
            SetWord(i, j, part.mWords[j], 0);
        }
    }
    mText0040.mMessage = sDefaultSongTitleMessages[slot];
    mText0040.ExpandMessage();
    SetTitle(mText0040.mText);
    SetHasSong(FALSE);
}

void WriteSongPart::RandomizeLyrics() {
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < gSongSlotTables[mSlot].mParts[i].mLength; j++) {
            // Active notes use groups 0 through 5. Group 6 only pads unused slots.
            int word;
            switch (gSongSlotTables[mSlot].mParts[i].mWordGroups[j]) {
            case 0:
                word = 88 + MATH_Rand16(&gRandom, 17);
                break;
            case 1:
                word = 105 + MATH_Rand16(&gRandom, 176);
                break;
            case 2:
                word = 281 + MATH_Rand16(&gRandom, 297);
                break;
            case 3:
                word = 578 + MATH_Rand16(&gRandom, 322);
                break;
            case 4:
                word = 900 + MATH_Rand16(&gRandom, 145);
                break;
            case 5:
                word = 1045 + MATH_Rand16(&gRandom, 82);
                break;
            case 6:
                break;
            }
            SetWord(i, j, word, LYRIC_WORD_SONG);
        }
    }
}

void WriteSongPart::SetRandomWords(int slot, int chance) {
    for (int i = 0; i < 8; i++) {
        const SongPart &part = gSongSlotTables[slot].mParts[i];
        for (int j = 0; j < part.mLength; j++) {
            if (chance > MATH_Rand16(&gRandom, 100)) {
                SetNote(i, j, gFallbackSongWordValues[part.mWordGroups[j]], 0, TRUE);
            } else {
                SetWord(i, j, part.mWords[j], 0);
            }
        }
    }
    mText0040.mMessage = sDefaultSongTitleMessages[slot];
    mText0040.ExpandMessage();
    SetTitle(mText0040.mText);
    SetHasSong(FALSE);
}

void WriteSongPart::Load(int slot) {
    u8 song = mCharacter->GetSongSlot(slot);
    if (song == 0xFF) {
        SetDefaultWords(slot);
        mHasSong = FALSE;
    } else {
        mSong.mSong = song;
        mSong.Load(mSong.mSong);
        CheckWords(slot);
        mHasSong = TRUE;
    }
}

void WriteSongPart::Load(int slot, int chance) {
    u8 song = mCharacter->GetSongSlot(slot);
    if (song == 0xFF) {
        SetRandomWords(slot, chance);
        mHasSong = FALSE;
    } else {
        mSong.mSong = song;
        mSong.Load(mSong.mSong);
        CheckWords(slot);
        mHasSong = TRUE;
    }
}

void WriteSongPart::Save() {
    u8 song = mCharacter->GetSongSlot(mSlot);
    if (song == 0xFF) {
        GameData_CountUsedSongs(&gGameData);
        song = GameData_FindFreeSong(&gGameData);
        mCharacter->SetSongSlot(mSlot, song);
        int index = mCharacter->mIndex;
        SavedCharacter saved;
        GameData_ReadCharacter(&gGameData, index, &saved);
        s16 voice = saved.mVoice[5];
        mCharacter->SetVoice(3, saved.mVoice[3]);
        mCharacter->SetVoice(5, voice);
        GameData_WriteCharacter(&gGameData, index, mCharacter);
        mSong.mSong = song;
        mSong.Save(mSong.mSong);
    } else {
        mSong.mSong = song;
        mSong.Save(mSong.mSong);
    }
}

void WriteSongPart::ClearSlot() {
    if (mCharacter->GetSongSlot(mSlot) != 0xFF) {
        mCharacter->SetSongSlot(mSlot, 0xFF);
    }
}

int WriteSongPart::NoteIndex(int slot, int part, int offset) {
    int index = 0;
    for (int i = 0; i < part; i++) {
        index += gSongSlotTables[slot].mParts[i].mLength;
    }
    return index + offset;
}

void WriteSongPart::SetNote(int part, int offset, u16 value, u8 kind, BOOL hasSong) {
    SongNote &note = mSong.mNotes[NoteIndex(mSlot, part, offset)];
    note.mValue = value;
    note.mKind = kind;
    SetHasSong(hasSong);
}

void WriteSongPart::GetNote(int part, int offset, u16 *value, u8 *kind) {
    SongNote &note = mSong.mNotes[NoteIndex(mSlot, part, offset)];
    *value = note.mValue;
    *kind = note.mKind;
}

void WriteSongPart::SetWord(int part, int offset, u16 word, u8 kind) {
    SetNote(part, offset, WordValue(word, gSongWordGroups[mSlot][part][offset]), kind, TRUE);
}

void WriteSongPart::SetTitle(const wchar_t *title) {
    wcslen(title);
    wcscpy(mSong.mTitle, title);
    SetHasSong(TRUE);
}

void WriteSongPart::SetHasSong(BOOL hasSong) {
    mHasSong = hasSong;
}

u16 WriteSongPart::WordValue(u16 word, int group) {
    int result;
    switch (group) {
    case 0:
        result = word - 0x58;
        break;
    case 1:
        result = word - 0x69;
        break;
    case 2:
        result = word - 0x119;
        break;
    case 3:
        result = word - 0x242;
        break;
    case 4:
        result = word - 0x384;
        break;
    case 5:
        result = word - 0x415;
        break;
    case 6:
        break;
    }
    return result;
}

u16 WriteSongPart::WordId(u16 word, int group) {
    int result;
    switch (group) {
    case 0:
        result = word + 0x58;
        break;
    case 1:
        result = word + 0x69;
        break;
    case 2:
        result = word + 0x119;
        break;
    case 3:
        result = word + 0x242;
        break;
    case 4:
        result = word + 0x384;
        break;
    case 5:
        result = word + 0x415;
        break;
    case 6:
        break;
    }
    return result;
}

void WriteSongPart::SetLightColor(int frame) {
    gLight2.mColor = sSongLightColors[mSlot][frame % 2];
}

void WriteSongPart::SetVoiceParams() {
    mTtsPlayer.SetEngineParam(8, 3000);
    mTtsPlayer.SetEngineParam(9, 70);
}

extern "C" {
extern const VecFx32 sPreviewItemPosition;
extern const char *sPreviewItemModelPaths[];
void Model_SetEmission(Model *model, int color);
}

void WriteSongModel::SetCharacter(u16 index) {
    GameData_ReadCharacter(&gGameData, index, &mCharacters[0]);
    mCharacters[0].MakeFace();
    mCharacters[0].mFaceOffset.x = -0x2D70;
    mCharacters[0].mFaceOffset.y = 0x4800;
    mCharacters[0].mFaceOffset.z = 0;
    mCharacters[0].mFaceDrawParam.emission = 0x5294;
    mCharacters[0].mFaceVisible = FALSE;
}

void WriteSongModel::SetItem(u16 item) {
    ModelResources_ReleaseModel(gModelResources, 3);
    ArchiveManager_Unmount(&gArchiveManager, sPreviewItemArchiveNames[0]);
    mItem = item;
    mItemModels[0].SetItem(sPreviewItemArchiveNames[0], mItem);
    ArchiveManager_MountCompressed(&gArchiveManager, mItemModels[0].mArchiveName, mItemModels[0].mArchivePath, 1);
    ModelResources_SetModel(gModelResources, 3, sPreviewItemModelPaths[0]);
    mItemModels[0].LoadModel(3);
    Model_SetEmission(&mItemModels[0], 0x5294);
    mItemModels[0].SetScale(0x7800);
    VecFx32 position = sPreviewItemPosition;
    mItemModels[0].mPosition = position;
}

void WriteSongModel::MountItem() {
    mItem = 0;
    mItemModels[0].SetItem(sPreviewItemArchiveNames[0], mItem);
    ArchiveManager_MountCompressed(&gArchiveManager, mItemModels[0].mArchiveName, mItemModels[0].mArchivePath, 0);
}

void WriteSongModel::InitPreview() {
    mCharacters[0].InitFace(0);
    mCharacters[0].mFaceScale.x = mCharacters[0].mFaceScale.y = mCharacters[0].mFaceScale.z = 0x800;
    mCharacters[0].mHeadPitchNow = 0;
    mCharacters[0].mHeadYawNow = 0x71C;
    ModelResources_SetModel(gModelResources, 3, sPreviewItemModelPaths[0]);
    VecFx32 position = sPreviewItemPosition;
    mItemModels[0].Load(3, 0);
    mItemModels[0].mPosition = position;
    mItemModels[0].mVisible = FALSE;
    SetPreview(0);
}

void WriteSongModel::SetPreview(int preview) {
    switch (preview) {
    case 0:
        mVisible = FALSE;
        mCharacters[0].mFaceVisible = FALSE;
        mItemModels[0].mVisible = FALSE;
        break;
    case 1:
        mVisible = TRUE;
        SetAnimation(RESOURCE_BTP0, 0);
        SetCharacter(mSource);
        mCharacters[0].mFaceVisible = TRUE;
        mItemModels[0].mVisible = FALSE;
        break;
    case 2:
        mVisible = TRUE;
        SetAnimation(RESOURCE_BTP0, 0);
        SetItem(mSource);
        mCharacters[0].mFaceVisible = FALSE;
        mItemModels[0].mVisible = TRUE;
        break;
    }
    mPreview = preview;
}

void WriteSongModel::ReleaseItem() {
    ModelResources_ReleaseModel(gModelResources, 3);
    ArchiveManager_Unmount(&gArchiveManager, sPreviewItemArchiveNames[0]);
}

void LyricPicker::Update() {
    mList.Update();
    if (!mList.mChanged || mList.mSelected == -1) {
        return;
    }
    mSelected = mList.mShown[mList.mSelected];
    wchar_t text[9], reading[9];
    wcsncpy(text, mSelected->mText, 9);
    wcsncpy(reading, mSelected->mReading, 9);
    int source = mSelected->mSource;
    switch (mSelected->mKind) {
    case LYRIC_WORD_SONG:
        mModel->SetPreview(0);
        break;
    case LYRIC_WORD_FAMILY_NAME:
    case LYRIC_WORD_NAME:
    case LYRIC_WORD_MII_NAME:
    case LYRIC_WORD_MOTTO:
        mModel->mSource = source;
        mModel->SetPreview(1);
        break;
    case LYRIC_WORD_ITEM:
        mModel->mSource = source;
        mModel->SetPreview(2);
        break;
    }
}

void WriteSongPart::CheckWords(int slot) {
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < gSongSlotTables[slot].mParts[i].mLength; j++) {
            int length = gSongSlotTables[mSlot].mParts[i].mWordGroups[j];
            u16 value;
            u8 kind;
            GetNote(i, j, &value, &kind);
            wchar_t text[11];
            MI_CpuClear16(text, sizeof(text));
            switch (kind) {
            case LYRIC_WORD_SONG:
                break;
            case LYRIC_WORD_FAMILY_NAME:
            case LYRIC_WORD_NAME:
            case LYRIC_WORD_MII_NAME:
            case LYRIC_WORD_MOTTO: {
                SavedCharacter saved;
                GameData_ReadCharacter(&gGameData, value, &saved);
                switch (kind) {
                case LYRIC_WORD_SONG:
                    break;
                case LYRIC_WORD_FAMILY_NAME:
                    wcscpy(text, saved.mFamilyName);
                    break;
                case LYRIC_WORD_NAME:
                    wcscpy(text, saved.mName);
                    break;
                case LYRIC_WORD_MII_NAME:
                    MiiData_GetName(&saved, text);
                    break;
                case LYRIC_WORD_MOTTO:
                    wcscpy(text, saved.mMotto);
                    break;
                }
                MakeSpeechTextInPlace(text, sizeof(text));
                CharacterSort::ExpandLongVowelMarks(text);
                RemoveSpeechSymbols(text);
                if (SplitSyllables(text, mSyllables, 10) != length + 1) {
                    SetNote(i, j, gFallbackSongWordValues[length], 0, TRUE);
                }
                break;
            }
            }
        }
    }
}

extern "C" int sSongVoicePresets[];

void WriteSongScene::NearestVoicePreset(int voice, int *value, int *index) {
    int distance = MATH_ABS(voice - 0xFAC);
    int nearest = 0;
    for (int i = 0; i < 4; i++) {
        int delta = MATH_ABS(voice - sSongVoicePresets[i]);
        if (distance > delta) {
            nearest = i;
            distance = delta;
        }
    }
    *index = nearest;
    *value = sSongVoicePresets[nearest];
}

void SongPreview::SetModel(WriteSongModel *model) {
    mModel = model;
}

struct SongAnimationStep {
    u16 mAnimation;
    u16 mUnknown02;
};

extern "C" {
extern const SongAnimationStep *sSongAnimationSteps[];
void AnimModel_SetAnimationFrame(AnimModel *model, fx32 frame, u32 resType, int id);
}

static inline void ResetSongAnimation(CharacterModel &body) {
    AnimModel_SetAnimationFrame(&body.mAnim, 0, RESOURCE_BCA0, body.mAnimId);
}

static inline ModelAnimation *SongAnimation(CharacterModel &body) {
    return AnimModel_FindAnimation(&body.mAnim, RESOURCE_BCA0, body.mAnimId);
}

void WriteSongPart::PlayAnimation(int step) {
    int id = sSongAnimationSteps[mSlot][step].mAnimation;
    mCharacter->BlendToAnimation(RESOURCE_BCA0, id);
    ResetSongAnimation(*mCharacter);
    SongAnimation(*mCharacter)->mFinished = FALSE;
    // The original loop test checks animations 8 and 1 twice.
    if (id != 0 && id != 3 && id != 4 && id != 8 && id != 11 && id != 1 && id != 9 && id != 8 && id != 12 &&
        id != 1 && id != 5 && id != 6) {
        SongAnimation(*mCharacter)->mPlayOnce = TRUE;
    }
    mAnimation = id;
}

void WriteSongScene::SetTitle(const wchar_t *title) {
    MI_CpuClear16(mTitle, sizeof(mTitle));
    mTitleLength = 0;
    NNS_G2dCharCanvasClear(&mCharBox.mCanvas, 0);
    while (mTitleLength < TITLE_LENGTH) {
        u16 c = title[mTitleLength];
        if (c == 0) {
            return;
        }
        mTitle[mTitleLength] = c;
        int x = mTitleLength * 13 + 5;
        const NNSG2dFont *font = mCharBox.mFont;
        mCharBox.mCharX = x - (NNS_G2dFontGetCharWidths(font, c)->charWidth >> 1);
        mCharBox.SetChar(c);
        mCharBox.Redraw();
        mCharBox.Transfer();
        mTitleLength++;
    }
}

// --- Scene loading and cleanup ---

extern "C" {
extern const char gStr_SWS_ov092[];
extern const char gStr_Scn_Scene_SceneWriteSong_LZ_bin[];
extern const char gStr_TBS_ov092[];
extern const char gStr_Msg_TmdSongMsgJP_LZ_bin_ov092_2[];
extern const char gStr_TBI_ov092[];
extern const char gStr_Msg_TmdItemMsgJP_LZ_bin_ov092_2[];
extern const char gStr_TBC_ov092[];
extern const char gStr_Msg_TmdCommonMsgJP_LZ_bin_ov092[];
extern const char gStr_Mdl_Ica_ica_mii_song_enka_LZ_bin_ov092_3[];
extern const char gStr_BAL_ov092[];
extern const char gStr_Mdl_Misc_write_song_3D_LZ_bin[];
extern const char gStr_CO0_ov092[];
extern const char gStr_RM_ov092[];
extern const char gStr_KBD_ov092[];
extern const char gStr_Cmn_Kbd_SoftKeyboard_LZ_bin_ov092[];
extern const char gStr_M01_ov092[];
extern const char gStr_Mdl_Spl_SplNgEffect_LZ_bin_ov092[];
extern const char gStr_SWS_ov092_2[];
extern const char gStr_TBI_ov092_2[];
extern const char gStr_TBS_ov092_2[];
extern const char gStr_TBC_ov092_2[];
extern const char gStr_BAL_ov092_2[];
extern const char gStr_KBD_ov092_2[];
extern const char gStr_M01_ov092_2[];
extern const VecFx32 sSongLayoutCameraPosition;
extern const VecFx32 sSongLayoutCameraTarget;
extern const VecFx32 sSongLayoutModelPosition;
extern const VecFx32 sSongLayoutFaceOffset;
extern const VecFx32 sSongLayoutItemPosition;
extern const int sWriteSongConstants[];
extern const VecFx32 sSongPreviewCameraPosition;
extern const VecFx32 sSongPreviewCameraTarget;
}

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void WriteSongScene::StartLoading() {
    mPicker.MountArchives();
    mPart.StartLoading();
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_SWS_ov092, gStr_Scn_Scene_SceneWriteSong_LZ_bin, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_TBS_ov092, gStr_Msg_TmdSongMsgJP_LZ_bin_ov092_2, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_TBI_ov092, gStr_Msg_TmdItemMsgJP_LZ_bin_ov092_2, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_TBC_ov092, gStr_Msg_TmdCommonMsgJP_LZ_bin_ov092, 0);
    if (!mCast.Choose(1)) {
        return;
    }
    mCast.SetCharacters(mCharacters);
    if (mSceneId == 0xB0) {
        mCharacters[0].mClothesId = 0x91;
    }
    mCast.MountArchives(gStr_Mdl_Ica_ica_mii_song_enka_LZ_bin_ov092_3);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_BAL_ov092, gStr_Mdl_Misc_write_song_3D_LZ_bin, 0);
    mSongModel.MountItem();
    if (mSceneId == 0xB0) {
        mRoom.mId = 0x44;
    } else {
        mRoom.mId = mCharacters[0].mInterior;
    }
    mRoom.Mount(gStr_CO0_ov092, 0);
    mRoom.MountAll(gStr_RM_ov092, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_KBD_ov092, gStr_Cmn_Kbd_SoftKeyboard_LZ_bin_ov092, 0);
    if (mSceneId != 0xB0) {
        gSoundManager.StartSeqIfNotPlaying(0, 11);
        gSoundManager.SetSeqTrackMuteOnly(0, 0x1FC, TRUE);
        gSoundManager.SetSeqTrackModDepth(0, 0xFF, 0);
        gSoundManager.LoadGroup(0x5A);
    }
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_M01_ov092, gStr_Mdl_Spl_SplNgEffect_LZ_bin_ov092, 0);
    GetReturnButton(mButtons4)->MountArchive();
}

void WriteSongScene::Exit() {
    gModelResources[0x408 / 4] = 0;
    gModelResources[0x414 / 4] = 0;
    mRoom.ReleaseAll();
    mPicker.UnmountArchives();
    mPart.Exit();
    MessageWindow_Release(&mWindow);
    ArchiveManager_Unmount(&gArchiveManager, gStr_SWS_ov092_2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_TBI_ov092_2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_TBS_ov092_2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_TBC_ov092_2);
    mCast.Release();
    ModelResources_ReleaseModel(gModelResources, 2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_BAL_ov092_2);
    mSongModel.ReleaseItem();
    ArchiveManager_Unmount(&gArchiveManager, gStr_KBD_ov092_2);
    DestroyMainFrameHeap();
    ArchiveManager_Unmount(&gArchiveManager, gStr_M01_ov092_2);
    GetReturnButton(mButtons4)->UnmountArchive();
}

void SongPreview::ResetLayout() {
    VecFx32 modelPosition;
    VecFx32 itemPosition;
    VecFx32 position = sSongLayoutCameraPosition;
    VecFx32 target = sSongLayoutCameraTarget;
    volatile VecFx32 model = sSongLayoutModelPosition;
    struct {
        int pitch;
        int yaw;
    } volatile headAngles;
    headAngles.pitch = sWriteSongConstants[0xB8 / 4];
    modelPosition.x = model.x;
    modelPosition.y = model.y;
    modelPosition.z = model.z;
    VecFx32 faceOffset = sSongLayoutFaceOffset;
    headAngles.yaw = sWriteSongConstants[0xBC / 4];
    VecFx32 item = sSongLayoutItemPosition;
    itemPosition = item;

    Camera *const camera = &gCamera;
    Camera_Reset(camera);
    camera->mPosition = position;
    camera->mTarget = target;
    camera->mAngleX = 0;
    camera->mAngleY = 0;
    camera->mAngleZ = 0;

    mModel->SetPosition(modelPosition);
    mModel->mCharacters[0].mFaceOffset.x = faceOffset.x * 2;
    mModel->mCharacters[0].mFaceOffset.y = faceOffset.y * 2;
    mModel->mCharacters[0].mFaceOffset.z = faceOffset.z * 2;
    mModel->mCharacters[0].mHeadPitchNow = headAngles.pitch;
    mModel->mCharacters[0].mHeadYawNow = headAngles.yaw;
    mModel->mItemModels[0].SetPosition(itemPosition);
}

void SongPreview::ResetCamera() {
    VecFx32 position = sSongPreviewCameraPosition;
    VecFx32 target = sSongPreviewCameraTarget;
    Camera *const camera = &gCamera;
    Camera_Reset(camera);
    camera->mPosition = position;
    camera->mTarget = target;
    camera->mAngleX = 0;
    camera->mAngleY = 0;
    camera->mAngleZ = 0;
}

void WriteSongScene::UpdateTitleInput() {
    // Each edit uses a different slice of scratch space. The slices share a boundary
    // character so a full ten-character title still has room for its terminator.
    enum {
        SMALL_KANA = TITLE_LENGTH + 1,
        SEMI_VOICED = SMALL_KANA + TITLE_LENGTH,
        VOICED = SEMI_VOICED + TITLE_LENGTH,
        BACKSPACE = VOICED + TITLE_LENGTH
    };
    wchar_t scratch[BACKSPACE + TITLE_LENGTH + 1];
    mKeyboard.Update(0, gTouchInput.mTp);
    if (mKeyboard.mButtons[0].Update()) {
        mPart.SetTitle(mTitle);
        SetState(12);
        return;
    } else if (gTouchInput.mTouched) {
        int x;
        u16 c = KeyboardCore_GetChar();
        if (c != 0) {
            mUnknown80850 = 0;
            if (c >= 0x20) {
                if (mTitleLength < TITLE_LENGTH) {
                    mTitle[mTitleLength] = c;
                    x = mTitleLength * 13 + 5;
                    const NNSG2dFont *font = mCharBox.mFont;
                    mCharBox.mCharX = x - (NNS_G2dFontGetCharWidths(font, c)->charWidth >> 1);
                    mCharBox.SetChar(c);
                    mCharBox.Redraw();
                    mTitleLength++;
                    if (mTitleLength < TITLE_LENGTH) {
                        mKeyboard.mLayoutSprite.mPosition.x += 0xD000;
                    }
                }
            } else if (c == 8) {
                if (mTitleLength > 0) {
                    if (mTitleLength < TITLE_LENGTH) {
                        mKeyboard.mLayoutSprite.mPosition.x -= 0xD000;
                    }
                    mTitleLength--;
                    mTitle[mTitleLength] = 0;
                    wcscpy(scratch + BACKSPACE, mTitle);
                    SetTitle(scratch + BACKSPACE);
                }
            } else if (c == 7) {
                int last = mTitleLength - 1;
                if (last < 0) {
                    return;
                }
                u16 ch = mTitle[last];
                BOOL changed = FALSE;
                // ka ki ku ke ko, KA to KO, sa to so, SA to SO, ta chi tsu te to, TA to TO, ha to ho, HA to HO
                if (ch == 0x304B || ch == 0x304D || ch == 0x304F || ch == 0x3051 || ch == 0x3053 || ch == 0x30AB ||
                    ch == 0x30AD || ch == 0x30AF || ch == 0x30B1 || ch == 0x30B3 || ch == 0x3055 || ch == 0x3057 ||
                    ch == 0x3059 || ch == 0x305B || ch == 0x305D || ch == 0x30B5 || ch == 0x30B7 || ch == 0x30B9 ||
                    ch == 0x30BB || ch == 0x30BD || ch == 0x305F || ch == 0x3061 || ch == 0x3064 || ch == 0x3066 ||
                    ch == 0x3068 || ch == 0x30BF || ch == 0x30C1 || ch == 0x30C4 || ch == 0x30C6 || ch == 0x30C8 ||
                    ch == 0x306F || ch == 0x3072 || ch == 0x3075 || ch == 0x3078 || ch == 0x307B || ch == 0x30CF ||
                    ch == 0x30D2 || ch == 0x30D5 || ch == 0x30D8 || ch == 0x30DB) {
                    mTitle[last] = ch + 1;
                    changed = TRUE;
                } else if (ch == 0x304C || ch == 0x304E || ch == 0x3050 || ch == 0x3052 || ch == 0x3054 ||
                           ch == 0x30AC || ch == 0x30AE || ch == 0x30B0 || ch == 0x30B2 || ch == 0x30B4 ||
                           ch == 0x3056 || ch == 0x3058 || ch == 0x305A || ch == 0x305C || ch == 0x305E ||
                           ch == 0x30B6 || ch == 0x30B8 || ch == 0x30BA || ch == 0x30BC || ch == 0x30BE ||
                           ch == 0x3060 || ch == 0x3062 || ch == 0x3065 || ch == 0x3067 || ch == 0x3069 ||
                           ch == 0x30C0 || ch == 0x30C2 || ch == 0x30C5 || ch == 0x30C7 || ch == 0x30C9 ||
                           ch == 0x3070 || ch == 0x3073 || ch == 0x3076 || ch == 0x3079 || ch == 0x307C ||
                           ch == 0x30D0 || ch == 0x30D3 || ch == 0x30D6 || ch == 0x30D9 || ch == 0x30DC) {
                    mTitle[last] = ch - 1;
                    changed = TRUE;
                } else if (ch == 0x30A6) { // U, VU
                    mTitle[last] = 0x30F4;
                    changed = TRUE;
                } else if (ch == 0x30F4) {
                    mTitle[last] = 0x30A6;
                    changed = TRUE;
                }
                if (changed) {
                    wcscpy(scratch + VOICED, mTitle);
                    SetTitle(scratch + VOICED);
                }
            } else if (c == 9) {
                int last = mTitleLength - 1;
                if (last < 0) {
                    return;
                }
                u16 ch = mTitle[last];
                BOOL changed = FALSE;
                // ha hi fu he ho, HA to HO
                if (ch == 0x306F || ch == 0x3072 || ch == 0x3075 || ch == 0x3078 || ch == 0x307B || ch == 0x30CF ||
                    ch == 0x30D2 || ch == 0x30D5 || ch == 0x30D8 || ch == 0x30DB) {
                    mTitle[last] = ch + 2;
                    changed = TRUE;
                } else if (ch == 0x3071 || ch == 0x3074 || ch == 0x3077 || ch == 0x307A || ch == 0x307D ||
                           ch == 0x30D1 || ch == 0x30D4 || ch == 0x30D7 || ch == 0x30DA || ch == 0x30DD) {
                    mTitle[last] = ch - 2;
                    changed = TRUE;
                }
                if (changed) {
                    wcscpy(scratch + SEMI_VOICED, mTitle);
                    SetTitle(scratch + SEMI_VOICED);
                }
            } else if (c == 11) {
                int last = mTitleLength - 1;
                if (last < 0) {
                    return;
                }
                u16 ch = mTitle[last];
                BOOL changed = FALSE;
                // a i u e o, A to O, tsu, TSU, ya, YA, yu, YU, yo, YO, wa, WA
                if (ch == 0x3042 || ch == 0x3044 || ch == 0x3046 || ch == 0x3048 || ch == 0x304A || ch == 0x30A2 ||
                    ch == 0x30A4 || ch == 0x30A6 || ch == 0x30A8 || ch == 0x30AA || ch == 0x3064 || ch == 0x30C4 ||
                    ch == 0x3084 || ch == 0x30E4 || ch == 0x3086 || ch == 0x30E6 || ch == 0x3088 || ch == 0x30E8 ||
                    ch == 0x308F || ch == 0x30EF) {
                    mTitle[last] = ch - 1;
                    changed = TRUE;
                } else if (ch == 0x3041 || ch == 0x3043 || ch == 0x3045 || ch == 0x3047 || ch == 0x3049 ||
                           ch == 0x30A1 || ch == 0x30A3 || ch == 0x30A5 || ch == 0x30A7 || ch == 0x30A9 ||
                           ch == 0x3063 || ch == 0x30C3 || ch == 0x3083 || ch == 0x30E3 || ch == 0x3085 ||
                           ch == 0x30E5 || ch == 0x3087 || ch == 0x30E7 || ch == 0x308E || ch == 0x30EE) {
                    mTitle[last] = ch + 1;
                    changed = TRUE;
                } else if (ch == 0x30F5) { // Small KA, KA
                    mTitle[last] = 0x30AB;
                    changed = TRUE;
                } else if (ch == 0x30AB) {
                    mTitle[last] = 0x30F5;
                    changed = TRUE;
                } else if (ch == 0x30F6) { // Small KE, KE
                    mTitle[last] = 0x30B1;
                    changed = TRUE;
                } else if (ch == 0x30B1) {
                    mTitle[last] = 0x30F6;
                    changed = TRUE;
                }
                if (changed) {
                    wcscpy(scratch + SMALL_KANA, mTitle);
                    SetTitle(scratch + SMALL_KANA);
                }
            }
        }
    } else if (gTouchInput.mTp.touch != 0 || gTouchInput.mReleased != 0 || gPadInput.mActive == 0) {
        mKeyboard.TransferCharData();
    }
    if (gTouchInput.mTp.touch != 0) {
        // The OK button shows once the title has more than spaces
        wchar_t *title = scratch;
        wcsncpy(title, mTitle, TITLE_LENGTH + 1);
        CharacterSort::RemoveSpaces(title);
        if (wcslen(title) == 0) {
            mKeyboard.mButtons[0].SetVisible(FALSE);
        } else {
            mKeyboard.mButtons[0].SetVisible(TRUE);
        }
    }
}
