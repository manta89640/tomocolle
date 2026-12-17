#ifndef OV075_INTERACTIONCHARACTER_H
#define OV075_INTERACTIONCHARACTER_H

#include <nitro.h>

#include "HeadIcon.h"
#include "Model.h"
#include "character/Character.h"
#include "item/Item.h"
#include "voice/TtsPlayer.h"

#include "InteractionBalloon.h"
#include "InteractionCover.h"
#include "InteractionItemModel.h"
#include "InteractionPhysics.h"
#include "InteractionTalk.h"

struct InteractionContext;
class InteractionSpeechWindow;

extern "C" {
int ResourceSet_FindIndexByName(void *resourceSet, u32 resType, const char *name);
}

// Overlay 75's character, the Mii the player visits and touches, and the two objects with a model it carries. The
// names are descriptive: no name of these classes survives in the ROM.

// The goods and clothes the scene shows, two bases: the constructor stores both of this class's tables (this
// file's data, 0x02110B4C with the second at +0x2C) after both base constructors.
class InteractionItems : public InventoryItem, public ClothesItem {}; // 0x2C

// A present the character receives (0x0215efc0 sets it). The item is a member: as a base, the class gets a table
// of its own and the scene's constructor no longer matches.
class InteractionGift {
public:
    void Set(int kind, int id);

    /* 0x00 */ InteractionItems mItem;
    /* 0x2C */ int mKind;     // 0 goods, 1 to 4 the other kinds of present
    /* 0x30 */ int mGiftKind; // What it is, as the character's states tell them apart: by the goods' category and id,
                              // or 1, 2, 3 and 5 for the kinds 1 to 4
    /* 0x34 */ int mMessage;  // The message of kinds 1 to 4 (0xF7, 0xF9, 0xF4, 0xF5)
}; // 0x38

// The Mii the player visits: a Character with the scene's speech and messages, two head icons, a balloon over its
// head and a cover (bed or curtain), and a present it may be given. Its behaviour is a state machine of 210 states
// (mState): UpdateState runs the group function of the state's range, each a switch over its states, as overlay 74's
// RoomCharacter does.
class InteractionCharacter : public Character {
public:
    // mHeadIconPlaces: where a head icon is shown
    enum HeadIconPlace {
        ICON_AT_HEAD,  // Over the neck joint, turned with the head
        ICON_AT_BODY,  // At the body joint
        ICON_AT_FEET,  // Where the character stands
        ICON_AT_HAND,  // At the right hand
    };

    enum GiftReactionState {
        GIFT_WAIT_BEFORE_REACTION = 0x2E,
        GIFT_WAIT_WITH_SURPRISED_FACE = 0x2F,
        GIFT_WAIT_IN_NEUTRAL_POSE = 0x30,
        GIFT_PLAY_REACTION_SCRIPT = 0x31,
        GIFT_SHOW_SCRIPT_MESSAGE = 0x32,
        INTERACTION_RETURN_TO_WAIT = 0x33,
        GIFT_SATISFIED_REACTION = 0x34,
        GIFT_SATISFIED_WITHOUT_MESSAGE = 0x35,
        GIFT_FAVORITE_FOOD_REACTION = 0x36,
        GIFT_LEAST_FAVORITE_FOOD_REACTION = 0x37,
        GIFT_LOVE_FOOD_REACTION = 0x38,
        GIFT_LIKE_FOOD_REACTION = 0x39,
        GIFT_NEUTRAL_FOOD_REACTION = 0x3A,
        GIFT_DISLIKE_FOOD_REACTION = 0x3B,
        GIFT_HATE_FOOD_REACTION = 0x3C,
        GIFT_LOVE_CLOTHES_REACTION = 0x3D,
        GIFT_LIKE_CLOTHES_REACTION = 0x3E,
        GIFT_NEUTRAL_CLOTHES_REACTION = 0x3F,
        GIFT_DISLIKE_CLOTHES_REACTION = 0x40,
        GIFT_HATE_CLOTHES_REACTION = 0x41,
        GIFT_SUCCESSFUL_REACTION = 0x42,
        GIFT_UNSUCCESSFUL_REACTION = 0x43,
    };

    enum OpeningTutorialState {
        STATE_TUTORIAL_INTRODUCTION = 0xC6,
        STATE_TUTORIAL_LONELY = 0xC7,
        STATE_TUTORIAL_TURN_FOR_LONELY = 0xC8,
        STATE_TUTORIAL_LONELY_DONE = 0xC9,
        STATE_TUTORIAL_NEW_NEIGHBOR = 0xCA,
        STATE_TUTORIAL_FIRST_HUNGER = 0xCB,
        STATE_TUTORIAL_TURN_FOR_FIRST_HUNGER = 0xCC,
        STATE_TUTORIAL_FIRST_HUNGER_DONE = 0xCD,
        STATE_TUTORIAL_HUNGER_REMINDER = 0xCE,
        STATE_TUTORIAL_TURN_FOR_HUNGER_REMINDER = 0xCF,
        STATE_TUTORIAL_VISIT_NEIGHBOR = 0xD0,
        STATE_TUTORIAL_VISIT_NEIGHBOR_DONE = 0xD1,
    };

    void Init(int resourceId, int unk, u32 defaultMii);
    void LoadHeadIcons(ParticleSystem *particles);
    void PlaceHeadIcons();
    void PlaceHeadIconAtHead(int icon);
    void PlaceHeadIconAtBody(int icon);
    void PlaceHeadIconAtFeet(int icon);
    void PlaceHeadIconAtHand(int icon);
    void ShowMoodHeadIcon();
    void InitBalloon(int resourceId, int unk, CharacterBase *face);
    void InitCover(int kind);
    void ShowBed(VecFx32 position, u16 angle, GXRgb color);
    void SetContext(InteractionContext *context);
    void Update(BOOL speaking);
    void Draw(); // The character, then its balloon and its cover
    void UpdateState();

    // The states, a switch over a range of states each
    void UpdateIdleSleepAndTouchStates();
    void UpdateTouchDialogueStates();
    void UpdateOfferedItemStates();
    void UpdateStates28To2D();
    void UpdateGiftReactionStates();
    BOOL AdvanceFavoriteGiftReaction(int frame, BOOL *finished);
    void UpdateStates44To47();
    void UpdateStates48To4E();
    void UpdateStates4FTo66();
    void UpdateStates67To85();
    void UpdateStates86ToB2();
    void UpdateGameAndPresentStates();
    void UpdateGiftFollowUpStates();
    void UpdateOpeningTutorialStates();

    void SetState(int state);
    void PlaceHeldItem();
    void PlaceHeldItemInHand();
    void StartLongActWithTool(int item);
    void Speak(int file, u32 message, int type, int value, int mode);
    void Speak(int file, u32 message, int mode);
    void ResetHeadTurn();
    void TurnHeadToCamera();

    // ov075-e's (0x021722c8 to 0x02179728)
    void ForceState(int state);
    void ShowBalloon(int state);
    BOOL IsBalloonTouched();
    void UpdateCameraAngle();
    BOOL IsFacingCameraLoosely();
    BOOL IsFacingCamera();
    BOOL IsFacingCameraClosely();
    void PlaceHeldItem(fx32 scale);
    void Speak(int file, u32 message, int count, int *types, int *values, int mode);
    void TurnHeadTo(VecFx32 *target, int pitchLimit, int yawLimit);
    u16 GetHeadPitchTo(VecFx32 *target);
    u16 GetHeadYawTo(VecFx32 *target);
    u16 GetAngleTo(VecFx32 *target);
    int GetGoodsSatisfaction(int item);
    int GetGoodsReaction(int item);
    int GetClothesSatisfaction(int clothes);
    int GetClothesReaction(int clothes);
    int GetInteriorReaction(int interior);
    int GetInteriorSatisfaction(int interior);
    BOOL RankLikedItem(int item);
    void SetUnknown23CFromFullness(s64 now);
    void AddUnknown1C4Once0();
    void AddUnknown1C4Once1();
    void AddUnknown1C4Once2();
    void AddUnknown1C4ByTrouble();
    void ClearMoodIfTroubleOfCategory4OrKind8();
    void ClearMoodIfTroubleOfKind8();
    BOOL HasSomethingToTell();
    BOOL IsDreaming();
    int ChooseActivity();
    void SetTaughtWord(const wchar_t *word);
    void SetTaughtText(const wchar_t *text);
    void StopHeadTurn();
    void FaceCamera();
    void TurnHeadToHeldItem(int pitchLimit, int yawLimit);
    void SnapHeadTo(VecFx32 *target, int pitchLimit, int yawLimit);
    void SnapHeadToCamera();
    int GetAge(SavedCharacter *character, RTCDate *date);
    void SetGift(InteractionGift *gift);
    BOOL WalkToMiddleIfAway();
    BOOL WalkToCameraIfNotFacing();
    BOOL TakeOfferedItem();
    void PlaceCoverAtHands();
    void UpdateMouthByAnimation();
    BOOL MatchesTalk(const InteractionTalkEntry *entry, RTCDate *date, InteractionTalkConditions *conditions);
    void GetTalkConditions(RTCDate *date, RTCTime *time, InteractionTalkConditions *conditions);
    void GetTalkArguments(const InteractionTalkEntry *entry, int *count, int *types, int *values);
    void ChooseTouchTalk(u32 *message, int *count, int *types, int *values);
    void ChooseNewsTalk(int kind, u32 *message, int *count, int *types, int *values);
    void TellNews();
    void ClearLongActOfPair();
    void ClearLongActOfPairFrom(s64 now);
    BOOL UpdatePatDate();
    void StartTroubleProgress();
    void GoToBeachChase();
    void GoToTogetherScene();
    void GoToScene3C();
    void GoToWedding();
    void ChooseAfterTouch();
    void SpeakAboutTrouble(); // The function reads no argument besides this
    int GetTroubleMessage();
    void SpeakTroubleProgress();
    void FindTargetRelation();
    void SpeakAboutTarget();
    void AskAboutTroubleTarget();
    void ReplyAboutTroubleTarget();
    int ChooseGame();
    void FindRelations();
    int ChooseMusic();
    void PlayEatSound(int item);
    void FinishTroubleIfFull(s64 now);
    int ChooseOutingPartner();
    void StopAnimationAtFrame();
    void UpdateSpinAndSlide();
    void MoveCamera();
    void PlayBiteSound();
    void ShrinkHeldItemByBite();

    // Starts the 'BCA0' animation of that name, blended from the one before (once: play it once)
    void PlayAnimation(const char *name, BOOL once) {
        Character::BlendToAnimation(RESOURCE_BCA0, ResourceSet_FindIndexByName((void *)mAnim.mUnknown04, RESOURCE_BCA0, name));
        AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId)->mPlayOnce = once;
    }
    void BlendToNamedAnimation(const char *name) {
        Character::BlendToAnimation(RESOURCE_BCA0, ResourceSet_FindIndexByName((void *)mAnim.mUnknown04, RESOURCE_BCA0, name));
    }
    void SetNamedAnimation(const char *name) {
        Character::SetAnimation(RESOURCE_BCA0, ResourceSet_FindIndexByName((void *)mAnim.mUnknown04, RESOURCE_BCA0, name));
    }
    ModelAnimation *GetAnimation() { return AnimModel_FindAnimation(&mAnim, RESOURCE_BCA0, mAnimId); }
    void SetTargetFloorPos(FloorPos pos) {
        mTarget.x = pos.x;
        mTarget.z = pos.z;
    }

    /* 0x2B18 */ InteractionMotion mMotion;
    /* 0x2B30 */ wchar_t mTaughtWord[17];
    /* 0x2B52 */ wchar_t mTaughtPronunciation[65];
    /* 0x2BD4 */ InteractionItemModel *mHeldItem;  // The item it holds out or receives
    /* 0x2BD8 */ TtsPlayer *mTtsPlayer; // The scene's, for the lip movement
    /* 0x2BDC */ InteractionSpeechWindow *mSpeechWindow;
    /* 0x2BE0 */ InteractionContext *mContext;
    /* 0x2BE4 */ InteractionBalloon mBalloon;
    /* 0x2CDC */ InteractionCover mCover; // 0xE8: its last word is 0x2DC0
    /* 0x2DC4 */ InteractionGift mGift;
    /* 0x2DFC */ HeadIcon mHeadIcons[2];
    /* 0x2E7C */ int mHeadIconPlaces[2];
    /* 0x2E84 */ int mState;     // The state UpdateState runs
    /* 0x2E88 */ int mPrevState;
    /* 0x2E8C */ int mNextState; // SetState sets it; mState takes it at the next update
    /* 0x2E90 */ int mStep;      // The step of the state
    /* 0x2E94 */ BOOL mEntered;  // The state has just been set
    /* 0x2E98 */ int mFrame;     // Frames in the state, or in the step
    /* 0x2E9C */ int mWait;      // Frames a step waits
    /* 0x2EA0 */ FloorPos mApproachTarget;
    /* 0x2EA8 */ FloorPos mCameraWalkTarget;
    /* 0x2EB0 */ u16 mFlickTurnStep;
    /* 0x2EB2 */ u16 mCameraAngle; // mAngle less the angle to the camera's eye (0x02173f18)
    /* 0x2EB4 */ int mGiftReaction;
    /* 0x2EB8 */ BOOL mGiftFirstAnimationFinished;
    /* 0x2EBC */ BOOL mGiftSpeechFinished;
    /* 0x2EC0 */ int mGiftSpeechFrames;
    /* 0x2EC4 */ BOOL mLipSync;    // Update moves the lips with the speech only while it is set
    /* 0x2EC8 */ int mGiftSpeechArguments[2];
    /* 0x2ED0 */ BOOL mSkipTroubleChoices;
    /* 0x2ED4 */ BOOL mUnknown2ED4;   // sound group 0x37 and sequence 0x62 then state 0x87 at frame 30,
    /* 0x2ED8 */ BOOL mUnknown2ED8;   // 0x0217680c,
    /* 0x2EDC */ BOOL mUnknown2EDC;   // 0x021768f0
    /* 0x2EE0 */ int mTroubleTargetRelationType;
    /* 0x2EE4 */ int mTroubleTargetMeterBand;
    /* 0x2EE8 */ int mTroubleTargetAnswer;
    /* 0x2EEC */ BOOL mHoldingGift;   // The gift page sets it while the character holds the item it received
    /* 0x2EF0 */ int mCharacterCount; // Saved characters that exist
    /* 0x2EF4 */ int mFriendCount;
    /* 0x2EF8 */ int mFriends[100];   // Their indices: rank 1 and a meter over 100
    /* 0x3088 */ int mBestFriend;     // Rank 9 and a meter over 50, -1 for none
    /* 0x308C */ int mLover;          // Rank 2, -1 for none
    /* 0x3090 */ int mSpouse;         // Rank 4, -1 for none
    /* 0x3094 */ BOOL mUnknown3094;
    /* 0x3098 */ int mUnknown3098;    // The eating state 0x72 clears it
    /* 0x309C */ int mUnknown309C;    // and sets it to the number of bites (3, or 80 / the animation's length + 1)
    /* 0x30A0 */ BOOL mPendingGiftTroubleCheck;
    /* 0x30A4 */ int mFavoriteGiftCueIndex;
    /* 0x30A8 */ int mAnimStopKind;       // 0 and 1: StopAnimationAtFrame ends the body animation at mAnimStopFrame
    /* 0x30AC */ fx32 mAnimStopFrame;
    /* 0x30B0 */ BOOL mAnimStopping;
    /* 0x30B4 */ BOOL mSliding;           // UpdateSpinAndSlide moves it along mMoveAngle
    /* 0x30B8 */ BOOL mSpinning;          // and turns it by 0x2000 a frame (mSpinDirection 0) or back (1)
    /* 0x30BC */ int mSpinFrame;
    /* 0x30C0 */ int mSpinFrames;
    /* 0x30C4 */ int mSpinDirection;
    /* 0x30C8 */ BOOL mCameraMoving;      // MoveCamera adds the two offsets to the camera every frame
    /* 0x30CC */ VecFx32 mCameraPositionStep;
    /* 0x30D8 */ VecFx32 mCameraTargetStep;
    /* 0x30E4 */ u16 mFavoriteGiftStartAngle;
    /* 0x30E8 */ int mRestSoundFrames;
    /* 0x30EC */ BOOL mUnknown1C4Added[3]; // Each of AddUnknown1C4(2), (5), (2) (0x0217507c, 0x021750ac, 0x021750dc) is made once a visit
}; // 0x30F8

#endif // OV075_INTERACTIONCHARACTER_H
