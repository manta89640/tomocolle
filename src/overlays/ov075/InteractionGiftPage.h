#ifndef OV075_INTERACTIONGIFTPAGE_H
#define OV075_INTERACTIONGIFTPAGE_H

#include <nitro.h>

#include "InteractionCharacter.h"
#include "InteractionContext.h"

class InteractionCharacterTouch;
class InteractionCounterDisplay;
class InteractionItemModel;
class InteractionProfilePage;

// The gift page (pages+0x1D94, the controller's page 2): the character's reaction to what it was given or shown
// (mReaction, which the controller sets: the main state, 0x02154BE0, switches over its 30 kinds), with the item on
// one of the scene's item models, the character's satisfaction and trouble, the counter and the profile's meters.
//
// The name is descriptive: no name of this class survives in the ROM.
class InteractionGiftPage {
public:
    enum State {
        STATE_NONE = 0,
        STATE_REACT = 1,         // 0x02154BE0
        STATE_HOLD_ITEM = 2,
        STATE_3 = 3,             // 0x02155788
        STATE_WAIT_FOR_GIFT_RESPONSE = 4,
        STATE_APPLY_REACTION = 5,
        STATE_FINISH_REACTION = 6,
        STATE_WAIT_TROUBLE_METER = 7,
        STATE_RECEIVE_REWARD = 8,
        STATE_9 = 9,
        STATE_WAIT_MESSAGES = 10, // Holds the item while the message chain runs (chain 12)
        STATE_LEAVE_A = 11,       // Message chain 2, the character's state 0xD0, then scene 0x69
        STATE_HOLD_THEN_B = 12,   // Message chain 5, then state 2
        STATE_LEAVE_B = 13,       // Message chain 6, then scene 0x69
        STATE_RESET = 14,
    };

    void Init(InteractionContext *context, InteractionCharacterTouch *touch, InteractionProfilePage *profile,
              InteractionCounterDisplay *counter);
    void Update();
    void UpdateReact();
    void UpdateHoldItem();
    void Update3();
    void UpdateGiftResponse();
    void UpdateApplyReaction();
    void UpdateFinishReaction();
    void UpdateAfterTroubleMeter();
    void UpdateReceiveReward();
    void UpdateWaitMessages();
    void UpdateLeaveA();
    void UpdateHoldThenB();
    void UpdateLeaveB();
    void Draw();
    void SetLucky(BOOL lucky);
    void SetLucky(BOOL lucky, int chance);
    void SetValue(int value);
    void SetItem(int item, int value);
    BOOL SolveTrouble(InteractionGift *gift, int count);
    void StartCharacterReaction();
    void PlayReactionMusic();
    void PlaceItemModel();

    /* 0x00 */ int mState;
    /* 0x04 */ int mNextState;
    /* 0x08 */ int mFrames;
    /* 0x0C */ int mWaitFrames;
    /* 0x10 */ int mStep;
    /* 0x14 */ int mReaction; // What the character reacts to, as the controller sets it
    /* 0x18 */ BOOL mActive;
    /* 0x1C */ InteractionItemModel *mItemModel;
    /* 0x20 */ InteractionGift mGift;
    /* 0x58 */ int mItem;   // -1 for none
    /* 0x5C */ int mValue;
    /* 0x60 */ BOOL mLucky; // Set by SetLucky with a chance in a thousand
    /* 0x64 */ BOOL mGotTarget; // The gift was the very item the trouble was about (its target)
    /* 0x68 */ int mExcludedRewardItemId;
    /* 0x6C */ BOOL mSatisfactionMeterFilled;
    /* 0x70 */ BOOL mResumeReactionAfterReward;
    /* 0x74 */ InteractionCharacterTouch *mTouch;
    /* 0x78 */ InteractionProfilePage *mProfilePage;
    /* 0x7C */ InteractionCounterDisplay *mCounter;
    /* 0x80 */ InteractionContext *mContext;
    /* 0x84 */ InteractionCharacter *mCharacter;
}; // 0x88

#endif // OV075_INTERACTIONGIFTPAGE_H
