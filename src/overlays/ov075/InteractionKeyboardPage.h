#ifndef OV075_INTERACTIONKEYBOARDPAGE_H
#define OV075_INTERACTIONKEYBOARDPAGE_H

#include <nitro.h>

#include "SpriteButton.h"
#include "keyboard/SoftKeyboard.h"
#include "text/MessageText.h"
#include "text/TextCanvas.h"
#include "InteractionContext.h"

class InteractionKeyboardPage {
public:
    enum State {
        STATE_NONE,
        STATE_OPEN,
        STATE_TYPING,
        STATE_CLOSING,
        STATE_DONE,
    };

    enum Purpose {
        PURPOSE_EDIT_MOTTO = 0,
        PURPOSE_TEACH_MOTTO = 1,
        PURPOSE_EDIT_MOTTO_FROM_OPTIONS = 2,
        PURPOSE_TEACH_HAPPY_MOTTO = 4,
        PURPOSE_TEACH_ANGRY_MOTTO = 5,
        PURPOSE_TEACH_SAD_MOTTO = 6,
        PURPOSE_TEACH_WORRIED_MOTTO = 7,
    };

    void Init(InteractionContext *context, int *charOffset); // 0x02159C1C
    void Update(); // 0x02159E58
    void Open();   // 0x02159EC4
    void Type();   // 0x0215A368
    void ShowText(const wchar_t *text); // 0x0215ADD4
    void Draw();   // 0x0215AEF8

    /* 0x0000 */ int mState;
    /* 0x0004 */ int mNextState;
    /* 0x0008 */ int mPurpose;
    /* 0x000C */ BOOL mActive;
    /* 0x0010 */ int mResult;
    /* 0x0014 */ SoftKeyboard mKeyboard;
    /* 0x600C */ ObjCharBox mCharBox;
    /* 0x61C8 */ int mUnknown61C8;
    /* 0x61CC */ int mLength;
    /* 0x61D0 */ int mMaxLength;
    /* 0x61D4 */ wchar_t mText[17];
    /* 0x61F6 */ wchar_t mInitialText[17];
    /* 0x6218 */ int mObjCharOffset; // Where the keyboard's sprite characters start (the controller's Init sets it)
    /* 0x621C */ InteractionContext *mContext;
    /* 0x6220 */ MessageText mTitle;
    /* 0x6810 */ SpriteButton mSpeechPreviewButton;
    /* 0x6904 */ SpriteButton mCancelButton;
}; // 0x69F8

#endif // OV075_INTERACTIONKEYBOARDPAGE_H
