#ifndef OV075_INTERACTIONTOUCHPAGE_H
#define OV075_INTERACTIONTOUCHPAGE_H

// Included from InteractionPages.h.

class InteractionMenuBar;

// What the stylus does to the character (the pages' +0x2C, scene+0x30B7C): which of its parts it touched as it came
// down, as it moves and in all, and the way a stroke went (0x0214FCC8 to 0x021504E8). The touch itself comes from the
// scene's touch tracker (scene+0x69D2C).
class InteractionCharacterTouch {
public:
    // What a touch hit (a set of these, mPartAtPress and the others)
    enum Part {
        PART_FACE = 1 << 0, // CharacterBase::HitTestFace
        PART_HEAD = 1 << 1, // The body's joint 3
        PART_BODY = 1 << 2, // 0x02173F04
        PART_NONE = 1 << 3, // None of them
    };

    // Where the stylus is in the room, at three depths: on the plane through the character, then between the
    // camera's eye and target at 4:3 and at 1:2 of the way from the target
    struct Depth {
        /* 0x00 */ VecFx32 mOrigin;  // The plane's point (the character's position, for the first)
        /* 0x0C */ VecFx32 mPress;   // Where the stylus came down
        /* 0x18 */ VecFx32 mHold;    // Where it is
        /* 0x24 */ VecFx32 mRelease; // Where it went up
        /* 0x30 */ VecFx32 mFlick;   // Which way it was flicked, and how fast
    }; // 0x3C

    void Init(InteractionTouch *tracker, InteractionCharacter *character);
    void Update();
    void Clear();
    int HitTest(const ScreenPoint *point);

    /* 0x00 */ InteractionTouch *mTracker; // The scene's (scene+0x69D2C)
    /* 0x04 */ InteractionCharacter *mCharacter;
    /* 0x08 */ Depth mDepths[3];
    /* 0xBC */ int mPartAtPress;  // What the stylus came down on
    /* 0xC0 */ int mPart;         // What it is on
    /* 0xC4 */ int mPartsTouched; // All it has been on since it came down
    /* 0xC8 */ int mStroke;       // The way it moved, 1 to 8 by eighths of a turn, or 0
    /* 0xCC */ u8 mUnknownCC[0x4];
}; // 0xD0

// The page the scene starts on (page 0, the pages' +0xFC, scene+0x30C4C): the character in its room, touched and
// talked to, with the menu (0x02150930 to 0x02153508).
class InteractionTouchPage {
public:
    enum State {
        STATE_START = 1,          // By mEntry (UpdateStart)
        STATE_IDLE = 2,           // The menu, and the stylus on the character
        STATE_DRAGGED = 3,        // The character hangs from the stylus by its head
        STATE_PRESSED_DOWN = 4,   // The character pressed down to the floor under the stylus
        STATE_RUBBED = 5,         // The face rubbed: the head wobbles with the stylus
        STATE_WAIT_IDLE = 6,      // Waits for the character's state 0, then the menu again
        STATE_IDLE_RIGHT_MENU = 7, // The idle state with only the menu's right buttons (5 and 6) and the balloon
        STATE_PROPOSE = 8,        // The balloon tapped in state 7: after 45 frames the character proposes an activity
        STATE_WAIT_FOR_GIFT_POSE = 9,
        STATE_RECEIVE_GIFT = 10,
        STATE_RESUME_RESIDENT_MUSIC = 11,
        STATE_NEW_MENU_BUTTON = 12,
        STATE_TROUBLE_RECOVERY = 13,
        STATE_CHECK_FACILITY_UNLOCK = 14,
        STATE_WAIT_MESSAGES = 15, // Waits for the scene's message chain, then its return state
        STATE_MESSAGES_0 = 16,    // Message chain 0 once the character is idle, then the idle state
        STATE_MESSAGES_4 = 17,    // The same with chain 4, after choosing the menu's first button
        STATE_DONE = 18,          // mResult is ready
    };

    void Init(InteractionContext *context, InteractionCharacterTouch *touch, InteractionMenuBar *menu);
    void Update();
    void StartCall();
    void SetMenuDisabled(BOOL disabled);
    void HideMenu(BOOL hide);
    void RefreshMenu();
    void UpdateMenu();
    void UpdateStart();
    void UpdateIdle();
    void UpdateMenuChoice();
    void UpdatePress();
    void UpdateHold();
    void UpdateRelease();
    void Unused02151ab0();
    void UpdateDragged();
    void UpdatePressedDown();
    void UpdateRubbed();
    void UpdateWaitIdle();
    void UpdateIdleRightMenu();
    void UpdatePropose();
    void UpdateWaitForGiftPose();
    void UpdateReceiveGift();
    void UpdateResumeResidentMusic();
    void UpdateNewMenuButton();
    void UpdateTroubleRecovery();
    void UpdateFacilityUnlock();
    void UpdateWaitMessages();
    void UpdateMessages0();
    void UpdateMessages4();
    void SetState(int state);
    void PlaceGift();
    BOOL IsCharacterMood0Or1();
    BOOL IsCharacterNotIn2Or24Or25();
    void PlayGame();
    void OpenStomachView();
    void PlayGame87();
    int FindPresentScene(int sceneId);
    void Draw();

    /* 0x00 */ int mLastState; // mState as Update began: the controller reads it (STATE_DONE: mResult is ready)
    /* 0x04 */ int mState;
    /* 0x08 */ int mStep;     // SetState clears these three
    /* 0x0C */ int mFrames;   // Frames in the state
    /* 0x10 */ int mWaitFrames; // How long a state waits (mFrames counts up to it)
    /* 0x14 */ int mResult;   // What the controller does next (UpdateTouchPage)
    /* 0x18 */ int mEntry;    // How the page starts (STATE_START): what the controller sets
    /* 0x1C */ BOOL mActive; // The pages' SetActive sets it
    /* 0x20 */ BOOL mTouching; // The stylus came down on the page (not on the menu) and has not gone up
    /* 0x24 */ BOOL mMenuHidden;
    /* 0x28 */ InteractionGift mGift; // What the character is given after a scene (PlaceGift)
    /* 0x60 */ BOOL mHasSceneGift;
    /* 0x64 */ BOOL mRubSoundX; // The rub's sound played for a move across, until the stylus slows down
    /* 0x68 */ BOOL mRubSoundY; // The same for a move up or down
    /* 0x6C */ int mNewMenuButton;
    /* 0x70 */ InteractionMenuBar *mMenu;
    /* 0x74 */ InteractionTouch *mTracker;
    /* 0x78 */ InteractionCharacterTouch *mTouch;
    /* 0x7C */ InteractionContext *mContext;
    /* 0x80 */ InteractionCharacter *mCharacter;
}; // 0x84

#endif // OV075_INTERACTIONTOUCHPAGE_H
