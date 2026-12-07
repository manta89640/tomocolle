#include "FaceMusicScene.h"

#include "SceneManager.h"
#include "sound/SoundManager.h"

#include "../../scene/SceneHelpers.h"

extern "C" void ObjResourceManager_Load(CellLoader *loader, const char *cellPath, const char *charPath, int plane, int resource, int slot);

struct TouchOffset {
    int radius;
    ScreenPoint point;
};

static const FaceTransform sRightFace = {0, {0x1440, 0x1A0}, 0x15C0, 0x100, 0x580, 0x80};
static const ScreenPoint sFaceHitPoints[3] = {{64, 93}, {114, 93}, {168, 93}};
static const FaceTransform sLeftFace = {0, {-0x2040, 0x1A0}, 0x15C0, 0x100, 0x580, 0x80};
static const FaceTransform sMiddleFace = {0, {-0x740, 0x1A0}, 0x15C0, 0x100, 0x580, 0x80};
static const int sTapSounds[3] = {3, 4, 5};
static const int sMusicTracks[3] = {0, 1, 2};
static const TouchOffset sTouchOffset = {4, {-48, -16}};
static const ScreenCircle sTouchCircle = {0, 0, 4};
static const int sMusicPlayers[3] = {2, 3, 4};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void FaceMusicScene::StartLoading() {
    mCast.StartLoading();
    mCast.Init(11);
    mCast.mCount = 3;
    if (!mCast.Choose()) {
        gSceneManager.RequestScene(0x5F);
        return;
    }
    mCast.ReadCharacters();
    ArchiveManager_MountCompressed(&gArchiveManager, "M00", "Scn/Scene/SceneTestNg50_LZ.bin", 0);
    GetReturnButton(mButtons)->MountArchive();
    gSoundManager.LoadGroup(0x17);
    gSoundManager.LoadGroup(0x61);
    gSoundManager.StartSeqIfNotPlaying(0, 0x22);
}

void FaceMusicScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown48 = 1;
    gScreenControl.mUnknown48Changed = TRUE;
    gScreenControl.mUnknown44 = 0;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 0, 0x7FFF, 63, FALSE);
    mCast.SetTransform(0, sLeftFace);
    mCast.SetTransform(1, sMiddleFace);
    mCast.SetTransform(2, sRightFace);
    for (int i = 0; i < 3; i++) {
        mCast.mFaces[i].SetFace(0x14);
        mReactionFrames[i] = 0;
        mReacting[i] = FALSE;
    }

    mCast.SetupCamera();
    ObjResourceManager_Load(&gObjResourceManager, "M00:/Obj_down.nce", "M00:/Obj_down.ncg", 0x10, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "M00:/Obj_down.ncl", 0x10, -1, -1, -1);
    mMarker.Init(0, 1, 2);
    mMarker.SetPosition(176, 112);
    ScreenLoader_LoadFile(&gScreenLoader, "M00:/BG_down.nsc", 2, 0, 0, 0, 0, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, "M00:/BG_down.ncg", 2, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, "M00:/BG_down.ncl", 2, -1, -1, -1);
    mTtsPlayer.InitEngine();
    ScreenLoader_SetPriority(&gScreenLoader, 0x10, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 3, 2);
    gScreenControl.Set(0x13);
    GetReturnButton(mButtons)->Init(0x40, 0x10, 1);
    mUnknown309F8 = 0;
    for (int i = 0; i < 3; i++) {
        gSoundManager.StartSeqArc(sMusicPlayers[i], 0x2A, sMusicTracks[i]);
    }
}

static inline ScreenCircle PlaceCircle(ScreenCircle circle, const ScreenPoint &point) {
    circle.x = point.x;
    circle.y = point.y;
    return circle;
}

void FaceMusicScene::Update() {
    mTtsPlayer.Update();
    GetReturnButton(mButtons)->Update();
    if (!GetReturnButton(mButtons)->mHeld && gTouchInput.mTp.touch) {
        ScreenPoint point = *(gTouchInput.mUnknown4C ? &gTouchInput.mLastPoint : &gTouchInput.mPoint);
        mMarker.SetPosition(point);
        ScreenPoint offset = sTouchOffset.point;
        point.x += offset.x;
        point.y += offset.y;
        ScreenCircle hitArea = PlaceCircle(sTouchCircle, point);
        for (int i = 0; i < 3; i++) {
            if (ScreenCircle_Contains(&hitArea, &sFaceHitPoints[i])) {
                mCast.mFaces[i].SetFace(2);
                gSoundManager.StopSeqArc(sMusicPlayers[i], 0);
                gSoundManager.StartSeqArcIfNotPlaying(1, 0x2A, sTapSounds[i]);
                mReacting[i] = TRUE;
            }
        }
    }

    for (int i = 0; i < 3; i++) {
        if (mReacting[i] && ++mReactionFrames[i] >= 180) {
            mCast.mFaces[i].SetFace(0x14);
            gSoundManager.StartSeqArc(sMusicPlayers[i], 0x2A, sMusicTracks[i]);
            mReactionFrames[i] = 0;
            mReacting[i] = FALSE;
        }
    }
    mCast.UpdateFaces(TRUE);
}

void FaceMusicScene::Draw() {
    GetReturnButton(mButtons)->Draw();
    mCast.DrawFaces();
    mMarker.Draw();
}

void FaceMusicScene::Exit() {
    mCast.ResetCamera();
    ArchiveManager_Unmount(&gArchiveManager, "M00");
    GetReturnButton(mButtons)->UnmountArchive();
}

void TouchMarker::Init(int resource, int firstSequence, int secondSequence) {
    Sprite_Init(&mSprites[0], resource, firstSequence, 128, 96, TRUE);
    Sprite_Init(&mSprites[1], resource, secondSequence, 128, 96, TRUE);
}

void TouchMarker::Draw() {
    Sprite_Draw(&mSprites[0]);
    Sprite_Draw(&mSprites[1]);
}

void TouchMarker::SetPosition(int x, int y) {
    mSprites[0].SetPositionFromVec(x << FX32_SHIFT, y << FX32_SHIFT);
    mSprites[1].SetPositionFromVec((x + 216) << FX32_SHIFT, y << FX32_SHIFT);
}

void TouchMarker::SetPosition(ScreenPoint position) {
    SetPosition(position.x, position.y);
}
