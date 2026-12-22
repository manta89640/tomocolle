#ifndef OV092_WRITESONGSCENE_H
#define OV092_WRITESONGSCENE_H

#include <nitro.h>

#include "../../scene/SceneCast.h"
#include "MessageWindow.h"
#include "Model.h"
#include "Scene.h"
#include "SpriteButton.h"
#include "character/Character.h"
#include "character/SceneCharacter.h"
#include "item/Item.h"
#include "keyboard/SoftKeyboard.h"
#include "room/Room.h"
#include "song/Song.h"
#include "text/MessageFile.h"
#include "text/MessageText.h"
#include "text/TextCanvas.h"
#include "voice/TtsPlayer.h"
#include "LyricList.h"

// Overlay 92, scenes 0x5B, 0x5C and 0xB0. The scene factory (CreateScene) loads overlay 92 and
// allocates 0x81224 bytes; the constructor is the main program's (0x02044C80, src/scene/SceneManager.cpp), which
// stores the overlay's virtual table (0x02154F54). The members are as the constructor constructs them, by their
// classes; what lies between is not known. The scene mounts "Scn/Scene/SceneWriteSong_LZ.bin",
// "Scn/List/List_WriteSongList_LZ.bin", "Mdl/Misc/write_song_3D_LZ.bin", the singing animations
// "Mdl/Ica/ica_mii_song_*_LZ.bin" and "Msg/TmdSongMsgJP_LZ.bin".
//
// The names are after the scene's archive, "Scn/Scene/SceneWriteSong_LZ.bin", which no other overlay mounts; they are
// not the original: no name of these classes survives in the ROM.

// A model of the scene with a character and an item of its own. Its table (0x02154E64) and D0 are the overlay's,
// which overrides Draw (0x0215021C); its constructor is inline, and its implicit D1 is the main program's
// (0x0204509C, after the scene's constructor), which the table refers to.
class WriteSongModel : public AnimModel {
public:
    virtual void Draw();

    void Update();
    void SetCharacter(u16 index);
    void SetItem(u16 item);
    void MountItem();
    void InitPreview();
    void SetPreview(int preview);
    void ReleaseItem();

    /* 0x00E0 */ int mUnknownE0;
    /* 0x00E4 */ int mPreview;
    /* 0x00E8 */ int mSource;
    /* 0x00EC */ CharacterBase mCharacters[1];
    /* 0x26D0 */ ItemModel mItemModels[1];
    /* 0x27FC */ int mItem;
}; // 0x2800

struct SongPreview {
    void RandomizeLayout();
    void ResetLayout();
    void ResetCamera();
    void SetModel(WriteSongModel *model);
    WriteSongModel *mModel;
};

// A part of the scene that the constructor builds from its own address: two texts, the speech player and a song
// player. Constructed inline; the name is descriptive, not the original.
struct WriteSongPart {
    void StartLoading();
    void Exit();
    void Init(Character *character, SongPreview *preview, WriteSongModel *model, MessageFile *messages,
              MessageFile *file);
    void SelectSlot(int slot);
    void SetDefaultWords(int slot);
    void RandomizeLyrics();
    void SetRandomWords(int slot, int chance);
    void Load(int slot);
    void Load(int slot, int chance);
    void Save();
    void ClearSlot();
    int NoteIndex(int slot, int part, int offset);
    void SetNote(int part, int offset, u16 value, u8 kind, BOOL hasSong);
    void GetNote(int part, int offset, u16 *value, u8 *kind);
    void SetWord(int part, int offset, u16 word, u8 kind);
    void SetTitle(const wchar_t *title);
    void SetHasSong(BOOL hasSong);
    u16 WordValue(u16 word, int group);
    u16 WordId(u16 word, int group);
    void UpdatePlayback();
    void SetPlaybackMode(int mode);
    void StartSequence();
    void SpeakSongPart(int part);
    void UpdatePreview(int step, int character, int item);
    void PlayAnimation(int step);
    void SetLightColor(int frame);
    void SetVoiceParams();
    void CheckWords(int slot);

    /* 0x0000 */ int mVoicePreset;
    /* 0x0004 */ SongPreview *mPreview;
    /* 0x0008 */ WriteSongModel *mSongModel;
    /* 0x000C */ int mPreviewCharacter;
    /* 0x0010 */ int mPreviewItem;
    /* 0x0014 */ int mSlot;
    /* 0x0018 */ int mAnimation;
    /* 0x001C */ int mPlaybackMode;
    /* 0x0020 */ int mUnknown20;
    /* 0x0024 */ int mNextPart;
    /* 0x0028 */ int mAnimationStep;
    /* 0x002C */ int mPreviewStep;
    /* 0x0030 */ int mLightStep;
    /* 0x0034 */ int mUnknown34;
    /* 0x0038 */ u32 mPlaybackTick;
    /* 0x003C */ MessageFile *mFile;
    /* 0x0040 */ MessageText mText0040;
    /* 0x0630 */ MessageText mText0630;
    /* 0x0C20 */ u8 mUnknown0C20[0x204];
    /* 0x0E24 */ TtsPlayer mTtsPlayer;
    /* 0x15768 */ u32 mVoiceParam3;
    /* 0x1576C */ int mSpeechLeadTicks;
    /* 0x15770 */ int mUnknown15770;
    /* 0x15774 */ int mUnknown15774;
    /* 0x15778 */ BOOL mPartStarted;
    /* 0x1577C */ int mUnknown1577C;
    /* 0x15780 */ wchar_t mSyllables[10][4];
    /* 0x157D0 */ Character *mCharacter;
    /* 0x157D4 */ SongEntry mSong;
    /* 0x15818 */ BOOL mHasSong;
}; // 0x1581C

struct LyricPicker {
    WriteSongModel *mModel;
    int mCharOffset;
    LyricWordList mList;
    LyricWordPanel mPanel;
    LyricWordTabs mTabs;
    LyricWord *mSelected;

    void MountArchives();
    void Init(WriteSongModel *model, BOOL loadWords);
    void Filter(int syllables);
    void Update();
    void Draw();
    void UnmountArchives();
};

class WriteSongScene : public Scene {
public:
    WriteSongScene(int sceneId);
    enum { TITLE_LENGTH = 10 };
    void SetState(int state);
    void UpdateTitleInput();
    void DrawNameMessages(BOOL show);
    void SetTitle(const wchar_t *title);
    void NearestVoicePreset(int voice, int *value, int *index);

    virtual void StartLoading();
    virtual void Init();
    virtual void Update();
    virtual void Draw();
    virtual void Exit();

    /* 0x00010 */ u8 mUnknown00010[0x140];
    /* 0x00150 */ SceneCharacter mCharacters[1];
    /* 0x02C68 */ SceneCast mCast;
    /* 0x04824 */ AnimModel mModel;
    /* 0x04904 */ AnimModel mModel2;
    /* 0x049E4 */ WriteSongModel mSongModel;
    /* 0x071E4 */ u8 mUnknown071E4[0xC];
    /* 0x071F0 */ Room mRoom;
    /* 0x07AF8 */ u8 mUnknown07AF8[8];
    /* 0x07B00 */ int mState;
    /* 0x07B04 */ int mStateFrame;
    /* 0x07B08 */ u8 mUnknown07B08[0x10];
    /* 0x07B18 */ SpriteButton mButtons[1];
    /* 0x07C0C */ TextButton mTextButtons[8];
    /* 0x0B38C */ TextButton mLyricButtons[32];
    /* 0x1918C */ u8 mUnknown1918C[0x8];
    /* 0x19194 */ MessageWindow mWindow;
    /* 0x24138 */ u8 mUnknown24138[0xC];
    /* 0x24144 */ MessageText mTexts[9];
    /* 0x276B4 */ u8 mUnknown276B4[0x5C];
    /* 0x27710 */ MessageText mLyricTexts[32];
    /* 0x33510 */ MessageFile mMessageFiles[3];
    /* 0x33558 */ LyricPicker mPicker;
    /* 0x65030 */ u8 mUnknown65030[8];
    /* 0x65038 */ SongPreview mPreview;
    /* 0x6503C */ WriteSongPart mPart;
    /* 0x7A858 */ SoftKeyboard mKeyboard;
    /* 0x80850 */ int mUnknown80850; // Cleared when the keyboard returns a character
    /* 0x80854 */ ObjCharBox mCharBox;
    /* 0x80A10 */ int mTitleLength;
    /* 0x80A14 */ wchar_t mTitle[TITLE_LENGTH + 1];
    /* 0x80A2C */ SpriteButton mButton80A2C;
    /* 0x80B20 */ MessageText mText;
    /* 0x81110 */ u8 mUnknown81110[0x14];
    /* 0x81124 */ SpriteButton mReturnButton[1];
    /* 0x81218 */ u8 mUnknown81218[0xC];
}; // 0x81224

#endif // OV092_WRITESONGSCENE_H
