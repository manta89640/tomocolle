#ifndef OV075_INTERACTIONOPTIONPAGE_H
#define OV075_INTERACTIONOPTIONPAGE_H

#include <nitro.h>

#include "SpriteButton.h"
#include "text/MessageText.h"
#include "InteractionCharacter.h"
#include "InteractionContext.h"

// Page 9 of the pages (pages+0x214B0): three panels under a title (messages 137, 142, 156 of the scene's own file),
// four, six and eight buttons, each with a text and a sprite that marks what is done (UpdateDone): the second panel
// is the six bits of the character's 0x299, the third the eight goods 236 to 243 it has had (its 0x1C8 bits), the
// first whether all of the second, all of the third, all the interiors of kind 13 are done, and whether it has a
// motto. Choosing in the second panel makes a gift of kind 3 (its index), in the third one of kind 0 (the goods);
// another state goes to scene 0x38 with the character's interior marked owned.
//
// The name is descriptive: no name of this class survives in the ROM.
class InteractionOptionPage {
public:
    enum State {
        STATE_NONE,
        STATE_OPEN,
        STATE_OVERVIEW,
        STATE_CHOOSE_ACTIVITIES,
        STATE_CHOOSE_GOODS,
        STATE_CHANGE_ROOM,
        STATE_CLOSE_FROM_OVERVIEW,
        STATE_FADE_OUT,
        STATE_FADE_IN,
        STATE_WAIT_MESSAGES,
        STATE_CLOSE,
        STATE_DONE,
    };

    void Init(InteractionContext *context, int *charOffset); // 0x0215AF4C
    void Update();                                       // 0x0215B984
    void Draw();                                         // 0x0215BAC8
    void UpdateOpen();
    void UpdateOverview();
    void UpdateChooseActivity();                                // 0x0215C184
    void UpdateChooseGoods();                                // 0x0215C220
    void UpdateChangeRoom();
    void CloseFromOverview();                             // 0x0215C36C
    void UpdateWaitMessages();                           // 0x0215C388
    void ShowPanel(int panel);                           // 0x0215C3B0
    void UpdateDone();                                   // 0x0215C6B4
    BOOL IsAllDone();                                    // 0x0215C7F0: all four of the first panel

    /* 0x0000 */ int mState;
    /* 0x0004 */ int mNextState;
    /* 0x0008 */ int mFrames;
    /* 0x000C */ BOOL mResetCharacterOnOpen;
    /* 0x0010 */ int mResult;   // For the controller: what was chosen (0, 1, 3)
    /* 0x0014 */ InteractionContext *mContext;
    /* 0x0018 */ InteractionGift mGift;
    /* 0x0050 */ int mNextPanel;
    /* 0x0054 */ BOOL mActive;
    /* 0x0058 */ MessageText mTitle;
    /* 0x0648 */ SpriteButton mBackButton;
    /* 0x073C */ InteractionButton mButtonsA[4];
    /* 0x0B1C */ MessageText mTextsA[4];
    /* 0x22DC */ InteractionButton mButtonsB[6];
    /* 0x28AC */ MessageText mTextsB[6];
    /* 0x4C4C */ InteractionButton mButtonsC[8];
    /* 0x540C */ MessageText mTextsC[8];
    /* 0x838C */ Sprite mSpritesA[4];
    /* 0x863C */ Sprite mSpritesB[6];
    /* 0x8A44 */ Sprite mSpritesC[8];
    /* 0x8FA4 */ BOOL mDoneA[4];
    /* 0x8FB4 */ BOOL mDoneB[6];
    /* 0x8FCC */ BOOL mDoneC[8];
}; // 0x8FEC

#endif // OV075_INTERACTIONOPTIONPAGE_H
