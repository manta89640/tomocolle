#ifndef OV075_INTERACTIONPAGES_H
#define OV075_INTERACTIONPAGES_H

// Included from ResidentInteractionScene.h, after the classes it holds.

#include "InteractionGiftPage.h"
#include "InteractionKeyboardPage.h"
#include "InteractionOptionPage.h"
#include "InteractionPresentPage.h"
#include "InteractionTalkPage.h"
#include "InteractionTouchPage.h"

// The scene's lower screen (scene+0x30B50 to scene+0x69D2C): ten pages, one shown at a time, and what they share.
// Init (0x0214CA84) initialises every page from the scene's context, Update (0x0214CC34) runs the current page,
// Draw (0x0214FC00) draws it. The scene switches the lower screen's graphics when a page asks for another layout
// (mRequestedLayout). Offsets are the object's, then the scene's in brackets. See scratchpad's ov075-design.md.
#include "InteractionListPage.h"

class InteractionPages {
public:
    // The pages (mPage), by their objects
    enum Page {
        PAGE_TOUCH = 0,               // mTouchPage
        PAGE_TALK = 1,                // mTalkPage
        PAGE_GIFT = 2,                // mGiftPage: the character's reaction to a gift
        PAGE_PRESENT = 3,             // mPresentPage: a present for the player
        PAGE_LIST_GIVE = 4,           // mListPage, in the mode of the page less 4
        PAGE_LIST_GIVE_FROM_SHOP = 5,
        PAGE_LIST_DRESS = 6,
        PAGE_CONFESSION_OUTFIT = 7,
        PAGE_KEYBOARD = 8,            // mKeyboardPage
        PAGE_OPTIONS = 9,             // mOptionPage
    };

    void Init(int *mainCharOffset, int *subCharOffset, InteractionContext *context);
    void Update();
    void UpdateTouchPage();
    void UpdateTalkPage();
    void UpdateGiftPage();
    void UpdatePresentPage();
    void UpdateListGivePage();
    void UpdateListGiveFromShopPage();
    void UpdateListDressPage();
    void UpdateConfessionOutfitPage();
    void UpdateKeyboardPage();
    void UpdateOptionPage();
    void Start(int entry);
    void SetActive(BOOL active);
    void HideMenu(BOOL hide);
    BOOL IsWishedGoods(SavedCharacter *character, InteractionGift *gift);
    BOOL IsWishedClothes(SavedCharacter *character, InteractionGift *gift);
    void GetGiftReaction(InteractionGift *gift, int *reaction, int *value);
    BOOL TakeGameResult();
    void Draw();

    /* 0x00000 [0x30B50] */ BOOL mWaitingForLayout; // The scene clears it when it has shown the layout asked for
    /* 0x00004 [0x30B54] */ BOOL mActive;           // Cleared while the scene changes the upper screen
    /* 0x00008 [0x30B58] */ int mRequestedLayout;   // 1 to 4 (ResidentInteractionScene::LoadLayout), or 0
    /* 0x0000C [0x30B5C] */ int mListFrame;         // Which frame the list's layout shows
    /* 0x00010 [0x30B60] */ int mKeyboardLayout;    // Which of five keyboards that layout shows
    /* 0x00014 [0x30B64] */ int mPage;
    /* 0x00018 [0x30B68] */ int mNextPage;
    /* 0x0001C [0x30B6C] */ InteractionContext *mContext;
    /* 0x00020 [0x30B70] */ InteractionTouch *mTracker;
    /* 0x00024 [0x30B74] */ InteractionCharacter *mCharacter;
    /* 0x00028 [0x30B78] */ InteractionSpeechWindow *mSpeechWindow;
    /* 0x0002C [0x30B7C] */ InteractionCharacterTouch mTouch;
    /* 0x000FC [0x30C4C] */ InteractionTouchPage mTouchPage;
    /* 0x00180 [0x30CD0] */ InteractionTalkPage mTalkPage;
    /* 0x01D94 [0x328E4] */ InteractionGiftPage mGiftPage;
    /* 0x01E1C [0x3296C] */ InteractionPresentPage mPresentPage;
    /* 0x01F44 [0x32A94] */ InteractionListPage mListPage;
    /* 0x1AAB8 [0x4B608] */ InteractionKeyboardPage mKeyboardPage;
    /* 0x214B0 [0x52000] */ InteractionOptionPage mOptionPage;
    /* 0x2A49C [0x5AFEC] */ InteractionProfilePage mProfilePage;
    /* 0x386B0 [0x69200] */ InteractionCounterDisplay mCounter;
    /* 0x3892C [0x6947C] */ InteractionMenuBar mMenuBar;
}; // 0x391DC

#endif // OV075_INTERACTIONPAGES_H
